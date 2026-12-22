#include "audio_probe.h"
#include "pcm_probe.h"
#include "log.h"
#ifdef VINET_REPEAT_ADOPT_PROBE
#include "bgm_recovery_policy.h"
#endif
#ifdef VINET_RADIO_SERVICE
#include "radio_mp3.h"
#include <string.h>
#endif
#include <psp2/audioout.h>
#include <psp2/appmgr.h>
#include <psp2/kernel/cpu.h>
#include <psp2/kernel/processmgr.h>
#ifdef VINET_POWER_PROBE
#include <psp2/power.h>
#endif
#include <psp2/kernel/threadmgr.h>
#include <stdatomic.h>
#include <stdint.h>

_Static_assert(ATOMIC_INT_LOCK_FREE==2,"Audio coordination needs lock-free int atomics");
_Static_assert(VINET_PCM_FRAMES%SCE_AUDIO_MIN_LEN==0,"Bad AudioOut frame size");
_Static_assert((int)VINET_PCM_FRAMES<=(int)SCE_AUDIO_MAX_LEN,"AudioOut frame size exceeds limit");

typedef struct { const char *name; int rc; } AudioEvent;
enum { EVENT_CAPACITY=64 };
static AudioEvent events[EVENT_CAPACITY];
static atomic_uint produced,consumed,dropped;
static atomic_uint command,state,quitting,accepted;
static atomic_uint content_blocks;
static atomic_bool unusable;
#ifdef VINET_OWNER_EXIT_PROBE
static atomic_bool owner_terminated;
void vinet_audio_owner_terminated(void)
{
    atomic_store(&owner_terminated,true);
    atomic_store(&quitting,1);
}
#endif
/* Source is encoded in command bits 1-2; bit 0 is Play. */
static SceUID worker=-1;
static _Alignas(64) int16_t pcm[2][VINET_PCM_FRAMES*VINET_PCM_CHANNELS];

static void event(const char *name,int rc)
{
    /* SPSC: worker producer, GUI consumer. No file I/O or blocking lock in
       the audio thread. Each release publishes an entirely written event. */
    unsigned w=atomic_load_explicit(&produced,memory_order_relaxed);
    unsigned r=atomic_load_explicit(&consumed,memory_order_acquire);
    if (w-r>=EVENT_CAPACITY) {
        atomic_fetch_add_explicit(&dropped,1,memory_order_relaxed);
        return;
    }
    events[w%EVENT_CAPACITY]=(AudioEvent){name,rc};
    atomic_store_explicit(&produced,w+1,memory_order_release);
}

void vinet_audio_drain_log(void)
{
    unsigned r=atomic_load_explicit(&consumed,memory_order_relaxed);
    unsigned w=atomic_load_explicit(&produced,memory_order_acquire);
    while (r!=w) {
        AudioEvent e=events[r%EVENT_CAPACITY];
        vinet_log_event(e.name,e.rc);
        ++r;
    }
    atomic_store_explicit(&consumed,r,memory_order_release);
    unsigned n=atomic_exchange_explicit(&dropped,0,memory_order_relaxed);
    if (n) vinet_log_event("AUDIO_EVENTS_DROPPED",(int)n);
}
VinetAudioState vinet_audio_state(void)
{
    return (VinetAudioState)atomic_load(&state);
}
unsigned vinet_audio_source(void) { return (atomic_load(&command)>>1)&3u; }
bool vinet_audio_main_test(void) { return vinet_audio_source()==VINET_SOURCE_TONE; }
unsigned vinet_audio_blocks(void) { return atomic_load(&accepted); }
unsigned vinet_audio_content_blocks(void) { return atomic_load(&content_blocks); }
bool vinet_audio_retryable(void) { return worker>=0 && !atomic_load(&unusable); }
static void set_state(VinetAudioState s)
{
    atomic_store(&state,(unsigned)s);
    event("AUDIO_STATE",s);
}
static bool requested(unsigned session)
{
    return !atomic_load(&quitting) && atomic_load(&command)==session;
}

#ifdef VINET_BGM_RECOVERY_PROBE
/* AppMgr's state value is undocumented: record it, never infer meaning
   from a numeric state. Refuse recovery if another positive PID is
   reported or an unexpected error occurs. 0.4.12 distinguishes the
   observed NOEXEC permission denial from an actual competing owner.
   In that case only the already open, already acquired local profile
   can receive a limited restoration attempt. 0.4.13 rearms the local
   route after actual stable adoption, using a sliding rate limit. */
enum BgmOwnerPolicy { BGM_OWNER_BLOCKED, BGM_OWNER_ALLOWED, BGM_OWNER_LOCAL_ONLY };
static enum BgmOwnerPolicy bgm_owner_policy(void)
{
    ScePID pid=-1;
    SceUInt32 bgm_state=0;
    int rc=_sceAppMgrGetCurrentBgmState(&pid,&bgm_state);
    event("BGM_OWNER_QUERY",rc);
#ifdef VINET_LOCAL_ADOPT_PROBE
    if(rc==(int)SCE_APPMGR_ERROR_NOEXEC){
        event("BGM_OWNER_NOEXEC_LOCAL",rc);
        return BGM_OWNER_LOCAL_ONLY;
    }
#endif
    if(rc!=0)return BGM_OWNER_BLOCKED;
    event("BGM_OWNER_PID",pid);
    event("BGM_OWNER_STATE",(int)bgm_state);
    if(pid==0||pid==-1||pid==sceKernelGetProcessId())return BGM_OWNER_ALLOWED;
    SceUID client=-1;
    rc=sceAppMgrGetIdByName(&client,"VINET0004");
    event("BGM_OWNER_CLIENT_QUERY",rc);
    return rc==0&&client>0&&pid==client?BGM_OWNER_ALLOWED:BGM_OWNER_BLOCKED;
}
#endif

/* Only the worker owns the acquired BGM session and audio port. A command
   serial distinguishes each explicit Play/Stop; failed sessions are not
   automatically retried. AppMgr acquire before AudioOut open is experimental
   and each service's result is logged separately. */
static int audio_thread(SceSize argc,void *argv)
{
    (void)argc;(void)argv;
    unsigned seen=0;
    bool poisoned=false;
    event("AUDIO_WORKER_RUNNING",0);
    while (!atomic_load(&quitting)) {
        unsigned req=atomic_load(&command);
        if (req==seen) { sceKernelDelayThread(20000); continue; }
        seen=req;
        if (!(req&1u)) {
            set_state(poisoned ? VINET_AUDIO_ERROR : VINET_AUDIO_STOPPED);
            continue;
        }
        if (poisoned) { event("AUDIO_REOPEN_REFUSED",0); set_state(VINET_AUDIO_ERROR); continue; }
        set_state(VINET_AUDIO_STARTING);
        int port=-1, error=0;
        bool acquired=false, first=true, adopted_here=false, gain_changed=false;
        int original_gain=-1;
#ifdef VINET_POWER_PROBE
        bool power_locked=false,power_inhibited=false;
#endif
        #ifdef VINET_RADIO_SERVICE
        unsigned source=(req>>1)&3u;
        bool radio_mode=source!=VINET_SOURCE_TONE, radio_started=false, buffering=false;
        uint64_t refill_at=0;
        bool internet=source==VINET_SOURCE_RADIO;
        SceAudioOutPortType type=SCE_AUDIO_OUT_PORT_TYPE_BGM;
#else
        SceAudioOutPortType type=(req&2u)?SCE_AUDIO_OUT_PORT_TYPE_MAIN:SCE_AUDIO_OUT_PORT_TYPE_BGM;
#endif
        bool bgm=type==SCE_AUDIO_OUT_PORT_TYPE_BGM;
        event("AUDIO_PROFILE",type);
        VinetPcm osc={0};
        unsigned buffer=0;
        int rc=0;
#ifdef VINET_RADIO_SERVICE
        if(radio_mode){
            event("RADIO_BEGIN",0);
            if(!(source==VINET_SOURCE_LOCAL_MP3?vinet_radio_start_local():source==VINET_SOURCE_LOCAL_AAC?vinet_radio_start_local_aac():vinet_radio_start())){error=-1;event("RADIO_THREAD_START_ERROR",error);goto cleanup;}
            radio_started=true;
            uint64_t until=(uint64_t)sceKernelGetSystemTimeWide()+35000000ull;
            while(requested(req) && !vinet_radio_failed() && vinet_radio_buffered()<vinet_radio_prefill_frames()){
                bool retrying=internet&&vinet_radio_reconnecting();
#ifdef VINET_UI_0619_RELEASE
                if(internet&&!retrying&&vinet_radio_initial_buffering()&&vinet_audio_state()==VINET_AUDIO_STARTING){
                    set_state(VINET_AUDIO_BUFFERING);
                    until=(uint64_t)sceKernelGetSystemTimeWide()+12000000ull;
                }
#endif
                if(retrying&&vinet_audio_state()!=VINET_AUDIO_RECONNECTING)set_state(VINET_AUDIO_RECONNECTING);
                if(!retrying&&vinet_audio_state()!=VINET_AUDIO_RECONNECTING&&(uint64_t)sceKernelGetSystemTimeWide()>=until)break;
                vinet_radio_events(event);sceKernelDelayThread(20000);
            }
            vinet_radio_events(event);
            if(!requested(req))goto cleanup;
            if(vinet_radio_failed() || vinet_radio_buffered()<vinet_radio_prefill_frames()){
                error=-1;event("RADIO_PREFILL_ERROR",(int)vinet_radio_buffered());goto cleanup;
            }
            event("RADIO_PREFILL_READY",(int)vinet_radio_buffered());
        }
#endif
        if (bgm) {
            rc=sceAppMgrAcquireBgmPort();
            event("BGM_ACQUIRE",rc);
            if (rc<0) { error=rc; goto cleanup; }
            acquired=true;
        }
        if (!requested(req)) goto cleanup;
        port=sceAudioOutOpenPort(type,VINET_PCM_FRAMES,VINET_PCM_RATE,SCE_AUDIO_OUT_MODE_STEREO);
        event("AUDIO_PORT_OPEN",port);
        if (port<0) { error=port; goto cleanup; }
        int volume[2]={SCE_AUDIO_VOLUME_0DB,SCE_AUDIO_VOLUME_0DB};
        rc=sceAudioOutSetVolume(port,(SceAudioOutChannelFlag)
                               (SCE_AUDIO_VOLUME_FLAG_L_CH|SCE_AUDIO_VOLUME_FLAG_R_CH),volume);
        event("AUDIO_VOLUME_BOTH",rc);
        if (rc<0) { error=rc; goto cleanup; }
        /* The port-level Q15 volume does not establish profile adoption or
           private process gain. Query both; only set our own profile, once,
           for explicitly requested playback. Never touch master volume. */
        int adopt=sceAudioOutGetAdopt(type);
        event("AUDIO_ADOPT_INITIAL",adopt);
        original_gain=sceAudioOutGetPortVolume_forUser(type);
        event("AUDIO_GAIN_INITIAL",original_gain);
        if (bgm && adopt==0 && requested(req)) {
            rc=sceAudioOutSetAdopt_forUser(type,SCE_TRUE,100,SCE_FALSE);
            event("BGM_ADOPT_REQUEST",rc);
            adopted_here=rc>=0;
        }
        int adopt_after=sceAudioOutGetAdopt(type);
        event("AUDIO_ADOPT_AFTER_REQUEST",adopt_after);
        int gain=sceAudioOutGetPortVolume_forUser(type);
        event("AUDIO_GAIN_AFTER_ADOPT",gain);
        if (bgm && adopt_after==1 && original_gain>=0 && original_gain<=256 && gain==0 && requested(req)) {
            rc=sceAudioOutSetPortVolume_forUser(SCE_AUDIO_OUT_PORT_MASK_BGM,256,100);
            event("BGM_PRIVATE_GAIN_SET",rc);
            gain_changed=rc>=0;
        }
        event("AUDIO_ADOPT_CONFIGURED",sceAudioOutGetAdopt(type));
        event("AUDIO_GAIN_CONFIGURED",sceAudioOutGetPortVolume_forUser(type));
        event("AUDIO_CONFIG_FRAMES",sceAudioOutGetConfig(port,SCE_AUDIO_OUT_CONFIG_TYPE_LEN));
        event("AUDIO_CONFIG_RATE",sceAudioOutGetConfig(port,SCE_AUDIO_OUT_CONFIG_TYPE_FREQ));
        event("AUDIO_CONFIG_MODE",sceAudioOutGetConfig(port,SCE_AUDIO_OUT_CONFIG_TYPE_MODE));
        event("PCM_RATE",VINET_PCM_RATE);
        event("PCM_CHANNELS",VINET_PCM_CHANNELS);
        event("PCM_BLOCK_FRAMES",VINET_PCM_FRAMES);
        uint64_t tick_at=0,health_at=0;
#ifdef VINET_BGM_RECOVERY_PROBE
        int last_adopt=adopt_after;
        uint64_t adopt_poll_at=0,next_readopt_at=0;
        unsigned readopt_attempts=0;
        bool owner_sampled=false;
#ifdef VINET_REPEAT_ADOPT_PROBE
        VinetBgmRecovery local_recovery={.armed=true};
#else
        bool local_only_used=false;
#endif
#endif
#ifdef VINET_BG_SERVICE
        uint64_t output_max_us=0;
        unsigned long_outputs=0;
#endif
        while (requested(req)) {
#ifdef VINET_RADIO_SERVICE
            bool content=false;
            if(radio_mode){
                vinet_radio_events(event);
                uint64_t wall=(uint64_t)sceKernelGetSystemTimeWide();
                if(vinet_radio_failed()){error=-1;break;}
                if(buffering && vinet_radio_buffered()>=vinet_radio_prefill_frames()){
                    buffering=false;event("RADIO_BUFFER_RECOVERED",(int)vinet_radio_buffered());
#ifdef VINET_UI_0619_RELEASE
                    if(wall>=refill_at)event("RADIO_BUFFER_GAP_MS",(int)((wall-refill_at)/1000u>2147483647u?2147483647u:(wall-refill_at)/1000u));
#endif
                    if(internet&&vinet_audio_state()==VINET_AUDIO_RECONNECTING)set_state(VINET_AUDIO_PLAYING);
                }
                if(buffering || !vinet_radio_take(pcm[buffer],VINET_PCM_FRAMES)){
                    if(!buffering){buffering=true;refill_at=wall;event("RADIO_BUFFER_UNDERRUN",0);}
                    if(internet){
                        if((vinet_radio_reconnecting()||wall-refill_at>500000ull)&&vinet_audio_state()!=VINET_AUDIO_RECONNECTING)set_state(VINET_AUDIO_RECONNECTING);
                    }else if(wall-refill_at>5000000ull){error=-1;event("RADIO_BUFFER_TIMEOUT",error);break;}
                    memset(pcm[buffer],0,sizeof(pcm[buffer]));
                }else content=internet;
            }else
#endif
            vinet_pcm_generate(&osc,pcm[buffer],VINET_PCM_FRAMES);
            uint64_t before=sceKernelGetProcessTimeWide();
#ifdef VINET_BG_SERVICE
            uint64_t wall_before=(uint64_t)sceKernelGetSystemTimeWide();
#endif
            rc=sceAudioOutOutput(port,pcm[buffer]);
            uint64_t now=sceKernelGetProcessTimeWide();
#ifdef VINET_BG_SERVICE
            uint64_t elapsed=(uint64_t)sceKernelGetSystemTimeWide()-wall_before;
            if(elapsed>output_max_us)output_max_us=elapsed;
            if(elapsed>2ull*VINET_PCM_FRAMES*1000000ull/VINET_PCM_RATE)++long_outputs;
#endif
            if (rc<0) { event("AUDIO_OUTPUT_ERROR",rc); error=rc; break; }
            buffer^=1u;
            atomic_fetch_add_explicit(&accepted,1,memory_order_relaxed);
#ifdef VINET_RADIO_SERVICE
            if(content)atomic_fetch_add_explicit(&content_blocks,1,memory_order_relaxed);
#endif
            if (first) {
                first=false;
                event("AUDIO_FIRST_OUTPUT",rc);
                int peak=0;
                for (unsigned i=0;i<VINET_PCM_FRAMES*VINET_PCM_CHANNELS;i++) {
                    int v=pcm[buffer^1u][i]; if(v<0)v=-v; if(v>peak)peak=v;
                }
                event("PCM_FIRST_PEAK",peak);
#ifdef VINET_POWER_PROBE
                /* Own only the automatic-suspend timer, not the display or
                   a system-wide power setting. Pair every successful lock. */
                if(bgm && requested(req)){
                    power_inhibited=scePowerIsLowBattery()!=0;
                    if(power_inhibited)event("AUDIO_POWER_LOW_BATTERY",1);
                    else{
                        rc=sceKernelPowerLock(SCE_KERNEL_POWER_TICK_DISABLE_AUTO_SUSPEND);
                        event("AUDIO_POWER_LOCK",rc);
                        power_locked=rc==0;
                    }
                }
#endif
                set_state(VINET_AUDIO_PLAYING);
            }
            /* Prevent automatic deep suspension only while audio is active;
               do not cancel display-off or manual power-button behavior. */
            if (requested(req) && now>=tick_at) {
#ifdef VINET_POWER_PROBE
                if(bgm && !power_inhibited && scePowerIsLowBattery()!=0){
                    power_inhibited=true;
                    event("AUDIO_POWER_LOW_BATTERY",1);
                    if(power_locked){
                        rc=sceKernelPowerUnlock(SCE_KERNEL_POWER_TICK_DISABLE_AUTO_SUSPEND);
                        event("AUDIO_POWER_UNLOCK_LOW_BATTERY",rc);
                        power_locked=false;
                        if(rc!=0){error=-1;poisoned=true;break;}
                    }
                }
                if (bgm && !power_inhibited) {
#else
                if (bgm) {
#endif
                    rc=sceKernelPowerTick(SCE_KERNEL_POWER_TICK_DISABLE_AUTO_SUSPEND);
                    if(rc<0 || now>=health_at)event("AUDIO_POWER_TICK",rc);
                }
                tick_at=now+5000000ull;
            }
#ifdef VINET_BGM_RECOVERY_PROBE
            /* BGM output accepts PCM with a muted adoption. Poll only
               during our active port, avoid repeat calls for a sustained
               mute, and rate-limit independent transitions. */
            if(bgm && requested(req) && now>=adopt_poll_at){
#ifdef VINET_REPEAT_ADOPT_PROBE
                adopt_poll_at=now+VINET_BGM_POLL_US;
#else
                adopt_poll_at=now+500000ull;
#endif
                int current=sceAudioOutGetAdopt(type);
#ifdef VINET_REPEAT_ADOPT_PROBE
                if(vinet_bgm_observe(&local_recovery,current,now))
                    event("BGM_LOCAL_REARM",(int)local_recovery.total);
#endif
                if(!owner_sampled || current!=last_adopt){
                    event("BGM_ADOPT_OBSERVED",current);
                    event("BGM_ADOPT_WALL_MS",(int)((uint64_t)sceKernelGetSystemTimeWide()/1000ull));
                    event("BGM_ADOPT_BLOCKS",(int)atomic_load(&accepted));
                    int observed_gain=sceAudioOutGetPortVolume_forUser(type);
                    event("BGM_ADOPT_GAIN",observed_gain);
                    /* On first sample and on transitions, also record who
                       AppMgr sees as the BGM owner. */
                    enum BgmOwnerPolicy policy=bgm_owner_policy();
                    owner_sampled=true;
                    if(last_adopt==1 && current==0){
                        if(policy==BGM_OWNER_BLOCKED)event("BGM_READOPT_SKIPPED_OWNER",0);
                        else if(policy==BGM_OWNER_LOCAL_ONLY && (!acquired || port<0 || observed_gain<=0 || observed_gain>256))
                            event("BGM_READOPT_SKIPPED_LOCAL_STATE",observed_gain);
#ifndef VINET_REPEAT_ADOPT_PROBE
                        else if(policy==BGM_OWNER_LOCAL_ONLY && local_only_used)
                            event("BGM_READOPT_SKIPPED_LOCAL_LIMIT",0);
#endif
                        else if(power_inhibited || scePowerIsLowBattery()!=0)event("BGM_READOPT_SKIPPED_POWER",0);
                        else if(vinet_audio_state()!=VINET_AUDIO_PLAYING)event("BGM_READOPT_SKIPPED_STATE",0);
#ifdef VINET_REPEAT_ADOPT_PROBE
                        else if(policy==BGM_OWNER_LOCAL_ONLY && requested(req)){
                            VinetBgmRecoveryDecision decision=vinet_bgm_begin(&local_recovery,now);
                            if(decision==VINET_BGM_TRY){
                                event("BGM_READOPT_LOCAL_ONLY",0);
                                event("BGM_READOPT_ATTEMPT",(int)local_recovery.total);
                                rc=sceAudioOutSetAdopt_forUser(type,SCE_TRUE,20,SCE_FALSE);
                                event("BGM_READOPT_RESULT",rc);
                                if(rc>=0)adopted_here=true;
                                int after=sceAudioOutGetAdopt(type);
                                event("BGM_READOPT_AFTER",after);
                                vinet_bgm_result(&local_recovery,rc,after);
                                if(local_recovery.disabled)event("BGM_LOCAL_DISABLED",rc);
                            }else event("BGM_READOPT_SKIPPED_LOCAL_POLICY",decision);
                        }
#endif
                        else if(readopt_attempts>=3 || now<next_readopt_at)event("BGM_READOPT_SKIPPED_LIMIT",(int)readopt_attempts);
                        else if(requested(req)){
#ifndef VINET_REPEAT_ADOPT_PROBE
                            if(policy==BGM_OWNER_LOCAL_ONLY){
                                local_only_used=true;
                                event("BGM_READOPT_LOCAL_ONLY",0);
                            }
#endif
                            ++readopt_attempts;
                            next_readopt_at=now+5000000ull;
                            event("BGM_READOPT_ATTEMPT",(int)readopt_attempts);
                            rc=sceAudioOutSetAdopt_forUser(type,SCE_TRUE,100,SCE_FALSE);
                            event("BGM_READOPT_RESULT",rc);
                            if(rc>=0)adopted_here=true;
                            event("BGM_READOPT_AFTER",sceAudioOutGetAdopt(type));
                        }
                    }
                    last_adopt=current;
                }
            }
#endif
            /* Keep power tick at its validated cadence; sample health
               less often. Wall-time output duration is telemetry, NOT
               a count of proven audible underruns. */
            if(requested(req) && now>=health_at){
                event("AUDIO_ADOPT_RUNNING",sceAudioOutGetAdopt(type));
                event("AUDIO_GAIN_RUNNING",sceAudioOutGetPortVolume_forUser(type));
                event("AUDIO_REST_FRAMES",sceAudioOutGetRestSample(port));
#ifdef VINET_BG_SERVICE
                event("AUDIO_OUTPUT_MAX_US",(int)(output_max_us>0x7fffffff?0x7fffffff:output_max_us));
                event("AUDIO_OUTPUT_OVER_2BLOCKS",(int)long_outputs);
                output_max_us=0;long_outputs=0;
#endif
                health_at=now+15000000ull;
            }
            if (now-before<2000u) sceKernelDelayThread(1000);
        }
cleanup:
        set_state(VINET_AUDIO_STOPPING);
        if (port>=0) {
            /* Stop audible output before release; do not affect system volume. */
            int mute[2]={0,0};
            rc=sceAudioOutSetVolume(port,(SceAudioOutChannelFlag)
                                    (SCE_AUDIO_VOLUME_FLAG_L_CH|SCE_AUDIO_VOLUME_FLAG_R_CH),mute);
            event("AUDIO_MUTE_BEFORE_RELEASE",rc);
#ifdef VINET_REPEAT_ADOPT_PROBE
            bool muted=rc>=0;
#endif
            if (gain_changed) {
                rc=sceAudioOutSetPortVolume_forUser(SCE_AUDIO_OUT_PORT_MASK_BGM,(unsigned)original_gain,100);
                event("BGM_PRIVATE_GAIN_RESTORE",rc);
                if(rc<0) { error=rc; poisoned=true; }
            }
            if (adopted_here) {
#ifdef VINET_REPEAT_ADOPT_PROBE
                /* Firmware 3.65 waited ~4.5-4.7 s for ramp=100 despite
                   already-muted output. Keep the synchronous handshake
                   and shorten the inaudible release ramp to 1. */
                uint64_t release_begin=(uint64_t)sceKernelGetSystemTimeWide();
#ifdef VINET_OWNER_EXIT_PROBE
                /* On confirmed owner destruction the service may have very
                   little remaining time. The already-muted output permits
                   a nonwaiting release; verify that adoption was cleared.
                   On any doubt retain the validated synchronous handshake.
                   Ordinary STOP and station changes use the original path. */
                bool fast=false;
                if(muted && atomic_load(&owner_terminated)) {
                    rc=sceAudioOutSetAdopt_forUser(type,SCE_FALSE,1,SCE_FALSE);
                    event("BGM_OWNER_EXIT_RELEASE_NOWAIT",rc);
                    if(rc>=0) {
                        int after=sceAudioOutGetAdopt(type);
                        event("BGM_OWNER_EXIT_RELEASE_AFTER",after);
                        fast=after==0;
                    }
                }
                if(!fast)
#endif
                rc=sceAudioOutSetAdopt_forUser(type,SCE_FALSE,muted?1:100,SCE_TRUE);
                uint64_t release_us=(uint64_t)sceKernelGetSystemTimeWide()-release_begin;
                event("BGM_ADOPT_RELEASE_US",(int)(release_us>0x7fffffffull?0x7fffffffull:release_us));
#else
                rc=sceAudioOutSetAdopt_forUser(type,SCE_FALSE,100,SCE_TRUE);
#endif
                event("BGM_ADOPT_RELEASE",rc);
                if(rc<0) { error=rc; poisoned=true; }
            }
            /* MAIN returned BUSY on both 0.2.2 hardware sessions. Unlike
               verified BGM, drain this diagnostic port and retry only BUSY.
               Native drain may block; this remains in the audio worker. */
            if (!bgm && !first) {
                rc=sceAudioOutOutput(port,NULL);
                event("MAIN_DRAIN",rc);
                event("MAIN_REST_AFTER_DRAIN",sceAudioOutGetRestSample(port));
            }
            rc=sceAudioOutReleasePort(port);
            if (!bgm) {
                for (unsigned attempt=0;rc==(int)SCE_AUDIO_OUT_ERROR_BUSY && attempt<10;++attempt) {
                    event("MAIN_RELEASE_BUSY",rc);
                    sceKernelDelayThread(50000);
                    rc=sceAudioOutReleasePort(port);
                    event("MAIN_RELEASE_RETRY",(int)(attempt+1));
                }
            }
            event("AUDIO_PORT_RELEASE",rc);
            if (rc<0) { error=rc; poisoned=true; }
        }
#ifdef VINET_POWER_PROBE
        if(power_locked){
            rc=sceKernelPowerUnlock(SCE_KERNEL_POWER_TICK_DISABLE_AUTO_SUSPEND);
            event("AUDIO_POWER_UNLOCK",rc);
            if(rc!=0){error=-1;poisoned=true;}
        }
#endif
        if (acquired) {
            rc=sceAppMgrReleaseBgmPort();
            event("BGM_RELEASE",rc);
            if (rc<0) { error=rc; poisoned=true; }
        }
#ifdef VINET_RADIO_SERVICE
        if(radio_started){
#if defined(VINET_UI_0622_RELEASE) && defined(VINET_MODERN_TLS)
            if(!vinet_radio_end_keep()){error=-1;
#else
            if(!vinet_radio_end()){error=-1;
#endif
poisoned=true;event("RADIO_SOURCE_CLEANUP_ERROR",error);}
        }
        if(radio_mode)vinet_radio_events(event);
#endif
        event("AUDIO_SESSION_BLOCKS_TOTAL",(int)atomic_load(&accepted));
        atomic_store(&unusable,poisoned);
        set_state(error<0 ? VINET_AUDIO_ERROR : VINET_AUDIO_STOPPED);
    }
    event("AUDIO_WORKER_EXIT",0);
    return 0;
}
bool vinet_audio_init(void)
{
    worker=sceKernelCreateThread("vinet_bgm",audio_thread,0x10000100,
                             64*1024,0,SCE_KERNEL_CPU_MASK_SYSTEM,NULL);
    vinet_log_event("AUDIO_WORKER_CREATE",worker);
    if (worker<0) { atomic_store(&state,VINET_AUDIO_ERROR); return false; }
    int rc=sceKernelStartThread(worker,0,NULL);
    vinet_log_event("AUDIO_WORKER_START",rc);
    if (rc<0) {
        vinet_log_event("AUDIO_WORKER_DELETE",sceKernelDeleteThread(worker));
        worker=-1;
        atomic_store(&state,VINET_AUDIO_ERROR);
        return false;
    }
    return true;
}
bool vinet_audio_play_source(unsigned source)
{
#ifdef VINET_RADIO_SERVICE
    if(source>VINET_SOURCE_LOCAL_AAC)return false;
#else
    if(source>VINET_SOURCE_TONE)return false;
#endif
    if (!vinet_audio_retryable() || atomic_load(&quitting)) return false;
    unsigned c=atomic_load(&command);
    VinetAudioState s=vinet_audio_state();
    if ((s!=VINET_AUDIO_STOPPED && s!=VINET_AUDIO_ERROR) ||
        ((c&1u) && s!=VINET_AUDIO_ERROR)) return false;
    /* Publish a new STARTING state before the recovery command. Otherwise
       the service can mistake the previous clean ERROR for the new result
       while the worker is still sleeping. No event here: event is SPSC. */
    if(s==VINET_AUDIO_ERROR)atomic_store(&state,VINET_AUDIO_STARTING);
    atomic_store(&command,((c&~7u)+8u)|1u|(source<<1));
    return true;
}
bool vinet_audio_play_profile(bool main_test) { return vinet_audio_play_source(main_test?VINET_SOURCE_TONE:VINET_SOURCE_RADIO); }
bool vinet_audio_play(void) { return vinet_audio_play_source(VINET_SOURCE_RADIO); }
bool vinet_audio_stop(void)
{
    if (worker<0) return false;
    unsigned c=atomic_load(&command);
    if (!(c&1u)) return false;
    atomic_store(&command,(c&~7u)+8u);
    return true;
}
bool vinet_audio_shutdown(void)
{
    if (worker<0) return true;
    atomic_store(&quitting,1);
    #ifdef VINET_RADIO_SERVICE
    SceUInt timeout=18000000;
#else
    SceUInt timeout=3000000;
#endif
    int status=0;
    int rc=sceKernelWaitThreadEnd(worker,&status,&timeout);
    vinet_audio_drain_log();
    vinet_log_event("AUDIO_WORKER_JOIN",rc);
    if (rc<0) return false; /* caller exits process; never frees live worker memory */
    rc=sceKernelDeleteThread(worker);
    vinet_log_event("AUDIO_WORKER_DELETE",rc);
    worker=-1;
    return rc>=0;
}
