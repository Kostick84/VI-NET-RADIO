#define _POSIX_C_SOURCE 200809L
#include "audio_probe.h"
#include "pcm_probe.h"
#include "mock_vita.h"
#include <psp2/appmgr.h>
#include <assert.h>
#include <pthread.h>
#include <stdatomic.h>
#include <stdio.h>
#include <string.h>
#include <time.h>
static pthread_t th;
static SceKernelThreadEntry entry;
static atomic_int acquire_calls,release_calls,open_calls,close_calls,output_calls,power_calls;
static atomic_int acquired,opened,fail_acquire,fail_open;
static atomic_int profile,adopted,gain,adopt_calls,gain_calls;
static atomic_int main_busy,drain_calls,busy_calls;
#ifdef VINET_BGM_RECOVERY_PROBE
static atomic_int owner_pid=123,owner_rc,owner_queries,deny_adopt,muted_outputs;
#ifdef VINET_REPEAT_ADOPT_PROBE
static atomic_int short_releases,local_sets;
#ifdef VINET_OWNER_EXIT_PROBE
static atomic_int async_releases,async_mode;
#endif
#endif
SceUID sceKernelGetProcessId(void){return 123;}
int sceAppMgrGetIdByName(SceUID *pid,const char *name){assert(!strcmp(name,"VINET0004"));*pid=42;return 0;}
int _sceAppMgrGetCurrentBgmState(ScePID *pid,SceUInt32 *state){*pid=owner_pid;*state=0x1234;++owner_queries;return owner_rc;}
#endif
#ifdef VINET_POWER_PROBE
static atomic_int lock_calls,unlock_calls,wake_held,deny_lock,low_battery,fail_output;
static atomic_uint_fast64_t clock_offset;
#endif
static void delay(unsigned us) {
    struct timespec t={us/1000000,(long)(us%1000000)*1000};
    nanosleep(&t,NULL);
}
static void *run(void *p) { (void)p; entry(0,NULL); return NULL; }
SceUID sceKernelCreateThread(const char *n,SceKernelThreadEntry e,int pr,SceSize st,SceUInt at,int cpu,const void *o)
{ (void)n;(void)pr;(void)st;(void)at;(void)o; assert(cpu==SCE_KERNEL_CPU_MASK_SYSTEM);entry=e;return 1; }
int sceKernelStartThread(SceUID id,SceSize n,void *p) { (void)id;(void)n;(void)p;return pthread_create(&th,NULL,run,NULL)==0?0:-1; }
int sceKernelWaitThreadEnd(SceUID id,int *stat,SceUInt *timeout) { (void)id;(void)timeout;*stat=0;return pthread_join(th,NULL)==0?0:-1; }
int sceKernelDeleteThread(SceUID id) { (void)id;return 0; }
int sceKernelDelayThread(unsigned us) { delay(us);return 0; }
uint64_t sceKernelGetProcessTimeWide(void) { struct timespec t; clock_gettime(CLOCK_MONOTONIC,&t);return (uint64_t)t.tv_sec*1000000+(uint64_t)t.tv_nsec/1000
#ifdef VINET_POWER_PROBE
    +atomic_load(&clock_offset)
#endif
    ; }
int64_t sceKernelGetSystemTimeWide(void){return (int64_t)sceKernelGetProcessTimeWide();}
int sceKernelPowerTick(int type) { assert(type==1 && opened); ++power_calls;return 0; }
#ifdef VINET_POWER_PROBE
SceBool scePowerIsLowBattery(void){return low_battery;}
int sceKernelPowerLock(int type){assert(type==1&&opened&&acquired&&!wake_held);++lock_calls;if(deny_lock)return -77;wake_held=1;return 0;}
int sceKernelPowerUnlock(int type){assert(type==1&&acquired&&wake_held);wake_held=0;++unlock_calls;return 0;}
#endif
int sceAppMgrAcquireBgmPort(void) { ++acquire_calls;if(fail_acquire)return -13;assert(!acquired);acquired=1;return 0; }
int sceAppMgrReleaseBgmPort(void) { assert(acquired && !opened);acquired=0;++release_calls;return 0; }
int sceAudioOutOpenPort(int type,int len,int freq,int mode) {
    ++open_calls;assert(!opened && (type==0 ? !acquired : acquired) && len==VINET_PCM_FRAMES && freq==48000 && mode==1);
    profile=type;
    if(fail_open)return -14;
    opened=1;return 9;
}
int sceAudioOutSetVolume(int port,SceAudioOutChannelFlag flags,int *v) {
    assert(port==9 && opened && flags==3 && v[0]==v[1] && (v[0]==32768 || v[0]==0));return 0;
}
int sceAudioOutOutput(int port,const void *buf) {
    assert(port==9 && opened);
    if (!buf) { assert(profile==0); ++drain_calls; return 0; }
    if(profile==1){
#ifdef VINET_BGM_RECOVERY_PROBE
        if(!adopted)++muted_outputs;
#ifdef VINET_LOCAL_ADOPT_PROBE
        assert(gain>=0&&gain<=256);
#else
        assert(gain>0&&gain<=256);
#endif
#else
        assert(adopted && gain>0 && gain<=256);
#endif
    }
    const int16_t *p=buf;
    for (int i=0;i<VINET_PCM_FRAMES;i++)assert(p[2*i]==p[2*i+1] && p[2*i]>=-VINET_PCM_PEAK && p[2*i]<=VINET_PCM_PEAK);
    ++output_calls;delay(2000);
#ifdef VINET_POWER_PROBE
    if(fail_output)return -88;
#endif
    return 0;
}
int sceAudioOutGetAdopt(int type) { assert(opened && profile==type); return type==1?adopted:1; }
int sceAudioOutSetAdopt_forUser(int type,int set,int ramp,int wait) {
#ifdef VINET_REPEAT_ADOPT_PROBE
#ifdef VINET_OWNER_EXIT_PROBE
    assert(opened&&type==1&&(!set||!wait));
    if(!set&&!wait){
        assert(ramp==1);++async_releases;
        if(async_mode==1)return -93;
        if(async_mode==2)return 0; /* not yet cleared: fall back */
    }
#else
    assert(opened&&type==1&&(set?!wait:wait));
#endif
    assert(set?(ramp==100||ramp==20):(ramp==100||ramp==1));
    if(set&&ramp==20)++local_sets;
    if(!set&&ramp==1)++short_releases;
#else
    assert(opened && type==1 && ramp==100 && (set?!wait:wait));
#endif
    ++adopt_calls;
#ifdef VINET_BGM_RECOVERY_PROBE
    if(set&&deny_adopt)return -91;
#endif
    adopted=set;return 0;
}
int sceAudioOutGetPortVolume_forUser(int type) { assert(opened && profile==type);return type==1?gain:256; }
int sceAudioOutSetPortVolume_forUser(int mask,unsigned v,int ramp) {
    assert(opened && profile==1 && mask==4 && ramp==100 && (v==256 || v==0));
    gain=v;++gain_calls;return 0;
}
int sceAudioOutGetRestSample(int port) { assert(opened && port==9);return VINET_PCM_FRAMES; }
int sceAudioOutGetConfig(int port,int type) { assert(opened && port==9 && type>=0 && type<=2);return type==0?VINET_PCM_FRAMES:type==1?48000:1; }
int sceAudioOutReleasePort(int port) {
    assert(port==9 && opened);
    if (profile==0 && main_busy>0) {
        --main_busy; ++busy_calls; return (int)SCE_AUDIO_OUT_ERROR_BUSY;
    }
    opened=0;++close_calls;return 0;
}
bool vinet_log_event(const char *n,int rc) { (void)n;(void)rc;return true; }
static void wait_state(VinetAudioState state) {
    for(int i=0;i<2000;i++){vinet_audio_drain_log();if(vinet_audio_state()==state)return;delay(1000);}
    assert(!"state timeout");
}
#ifdef VINET_RADIO_SERVICE
#include "radio_mp3.h"
static atomic_int radio_open,radio_ends,radio_ready,radio_error,radio_cleanup_fails,radio_reconnect;
bool vinet_radio_start(void){assert(!radio_open);radio_open=1;return true;}
bool vinet_radio_start_local(void){assert(!radio_open);radio_open=2;return true;}
bool vinet_radio_start_local_aac(void){assert(!radio_open);radio_open=3;return true;}
bool vinet_radio_end(void){assert(radio_open);radio_open=0;radio_ends++;return !radio_cleanup_fails;}
bool vinet_radio_reconnecting(void){return radio_reconnect!=0;}
bool vinet_radio_failed(void){return radio_error!=0;}
unsigned vinet_radio_prefill_frames(void){return VINET_RADIO_PREFILL_FRAMES;}
unsigned vinet_radio_buffered(void){return radio_ready?VINET_RADIO_PREFILL_FRAMES:0;}
bool vinet_radio_take(int16_t *dst,unsigned frames){
    assert(radio_open);
    if(!radio_ready)return false;
    for(unsigned i=0;i<frames*2;i++)dst[i]=1000;
    return true;
}
void vinet_radio_events(void (*sink)(const char *,int)){(void)sink;}
int main(void){
    assert(vinet_audio_init());
    assert(vinet_audio_play());wait_state(VINET_AUDIO_STARTING);
    radio_reconnect=1;wait_state(VINET_AUDIO_RECONNECTING);
    assert(vinet_audio_stop());wait_state(VINET_AUDIO_STOPPED);
    assert(radio_ends==1&&!radio_open&&!opened);
#ifdef VINET_POWER_PROBE
    assert(!lock_calls&&!unlock_calls&&!wake_held);
#endif
    radio_reconnect=0;radio_ready=1;
    assert(vinet_audio_play());wait_state(VINET_AUDIO_PLAYING);
    assert(profile==1&&radio_open&&opened);
#ifdef VINET_POWER_PROBE
    assert(wake_held&&lock_calls==1);
#endif
    radio_ready=0;delay(40000);assert(vinet_audio_state()==VINET_AUDIO_PLAYING);
    radio_reconnect=1;wait_state(VINET_AUDIO_RECONNECTING);
#ifdef VINET_POWER_PROBE
    assert(wake_held);
#endif
    radio_reconnect=0;radio_ready=1;wait_state(VINET_AUDIO_PLAYING);
    assert(vinet_audio_stop());wait_state(VINET_AUDIO_STOPPED);
    assert(radio_ends==2&&!radio_open&&!opened);
#ifdef VINET_POWER_PROBE
    assert(!wake_held&&lock_calls==unlock_calls);
#endif
    assert(vinet_audio_play());wait_state(VINET_AUDIO_PLAYING);
    radio_error=1;wait_state(VINET_AUDIO_ERROR);
    assert(radio_ends==3&&!radio_open&&!opened&&vinet_audio_retryable());
#ifdef VINET_POWER_PROBE
    assert(!wake_held&&lock_calls==unlock_calls);
#endif
    assert(vinet_audio_play_profile(true));wait_state(VINET_AUDIO_PLAYING);
    assert(!radio_open&&opened&&profile==1);
    assert(vinet_audio_stop());wait_state(VINET_AUDIO_STOPPED);
    radio_error=0;
    assert(vinet_audio_play_source(VINET_SOURCE_LOCAL_MP3));wait_state(VINET_AUDIO_PLAYING);
    assert(radio_open==2&&vinet_audio_source()==VINET_SOURCE_LOCAL_MP3);
    assert(vinet_audio_stop());wait_state(VINET_AUDIO_STOPPED);
    assert(radio_ends==4&&!radio_open);
    assert(vinet_audio_play_source(VINET_SOURCE_LOCAL_AAC));wait_state(VINET_AUDIO_PLAYING);
    assert(radio_open==3&&vinet_audio_source()==VINET_SOURCE_LOCAL_AAC);
    assert(vinet_audio_stop());wait_state(VINET_AUDIO_STOPPED);
    assert(vinet_audio_play());wait_state(VINET_AUDIO_PLAYING);
    radio_cleanup_fails=1;
    assert(vinet_audio_stop());wait_state(VINET_AUDIO_ERROR);
    assert(!vinet_audio_retryable()&&!vinet_audio_play_profile(true));
    assert(vinet_audio_shutdown());assert(!opened&&!acquired);
#ifdef VINET_POWER_PROBE
    assert(!wake_held&&lock_calls==unlock_calls);
    puts("PASS: wake lock balanced through radio prefill cancellation, reconnect, failure and unsafe cleanup.");
#endif
    puts("PASS: mocked radio prefill cancellation, PCM output and silence-refill, source shutdown, error, independent BGM tone replay, refusal after unsafe cleanup.");
}
#elif defined(VINET_OWNER_EXIT_TEST)
int main(int argc,char **argv){
    assert(argc==2);async_mode=argv[1][0]-'0';
    adopted=0;gain=256; /* initial manual adoption, then ordinary STOP */
    assert(vinet_audio_init()&&vinet_audio_play());wait_state(VINET_AUDIO_PLAYING);
    assert(adopted&&opened&&acquired&&wake_held);
    assert(vinet_audio_stop());wait_state(VINET_AUDIO_STOPPED);
    assert(!async_releases&&!opened&&!acquired&&!wake_held&&!adopted);
    assert(vinet_audio_play());wait_state(VINET_AUDIO_PLAYING);
    assert(adopted&&opened&&acquired&&wake_held);
    vinet_audio_owner_terminated();
    assert(vinet_audio_shutdown());
    assert(async_releases==1&&!opened&&!acquired&&!wake_held&&!adopted);
    assert(short_releases==2);
    assert(!vinet_audio_play());
    puts("PASS: owner exit release, verified immediate readback or synchronous fallback; ordinary STOP unchanged");
}
#elif defined(VINET_ADOPTION_ONLY_TEST)
static void observe(int queries){
    atomic_fetch_add(&clock_offset,600000ull);
    for(int i=0;i<2000&&owner_queries<queries;i++)delay(1000);
    assert(owner_queries>=queries);
    delay(30000);vinet_audio_drain_log();
}
static void advance(void){atomic_fetch_add(&clock_offset,6000000ull);delay(30000);}
int main(void)
{
    adopted=1;gain=256;
    assert(vinet_audio_init());assert(vinet_audio_play());wait_state(VINET_AUDIO_PLAYING);
    observe(1);assert(!adopt_calls);
    adopted=0;observe(2);assert(adopted&&adopt_calls==1);
    observe(3);advance();
    owner_pid=999;adopted=0;observe(4);
    assert(!adopted&&adopt_calls==1&&muted_outputs>0);
    adopted=1;observe(5);
    owner_rc=-1;adopted=0;observe(6);assert(!adopted&&adopt_calls==1);
    owner_rc=0;adopted=1;observe(7);advance();
    owner_pid=0;deny_adopt=1;adopted=0;observe(8);
    assert(!adopted&&adopt_calls==2);advance();advance();assert(adopt_calls==2);
    deny_adopt=0;adopted=1;observe(9);
    owner_pid=42;adopted=0;observe(10);assert(adopted&&adopt_calls==3);
    observe(11);advance();
    adopted=0;observe(12);assert(!adopted&&adopt_calls==3);advance();
    assert(!adopted&&adopt_calls==3&&vinet_audio_state()==VINET_AUDIO_PLAYING);
    assert(vinet_audio_stop());wait_state(VINET_AUDIO_STOPPED);
    assert(adopt_calls==4&&!opened&&!acquired&&!wake_held&&!gain_calls&&gain==256);
    owner_pid=123;adopted=1;low_battery=1;
    assert(vinet_audio_play());wait_state(VINET_AUDIO_PLAYING);observe(13);
    adopted=0;observe(14);assert(!adopted&&adopt_calls==4);
#ifdef VINET_REPEAT_ADOPT_PROBE
    assert(vinet_audio_stop());wait_state(VINET_AUDIO_STOPPED);
    low_battery=0;owner_rc=(int)SCE_APPMGR_ERROR_NOEXEC;
    adopted=1;assert(vinet_audio_play());wait_state(VINET_AUDIO_PLAYING);
    int q=14, calls=adopt_calls;
    observe(++q);
    for(int i=0;i<8;i++){
        adopted=0;observe(++q);assert(adopted&&adopt_calls==++calls);
        observe(++q);advance();
    }
    assert(local_sets==8);
    /* Very rapid revocation: no fight before a measured stable interval.
       Once the system naturally restores adoption and keeps it, rearm. */
    adopted=0;observe(++q);assert(adopted&&adopt_calls==++calls);
    observe(++q);
    adopted=0;observe(++q);assert(!adopted&&adopt_calls==calls);
    adopted=1;observe(++q);advance();
    adopted=0;observe(++q);assert(adopted&&adopt_calls==++calls);
    observe(++q);
    assert(vinet_audio_stop());wait_state(VINET_AUDIO_STOPPED);
    ++calls;assert(adopt_calls==calls&&short_releases==2&&!wake_held);

    /* A rejected local setter is latched until STOP and a fresh Play. */
    adopted=1;deny_adopt=1;
    assert(vinet_audio_play());wait_state(VINET_AUDIO_PLAYING);observe(++q);
    adopted=0;observe(++q);assert(!adopted&&adopt_calls==++calls);
    advance();assert(adopt_calls==calls);
    adopted=1;observe(++q);advance();adopted=0;observe(++q);
    assert(!adopted&&adopt_calls==calls);
    assert(vinet_audio_stop());wait_state(VINET_AUDIO_STOPPED);
    assert(adopt_calls==calls);
    adopted=1;deny_adopt=0;
    assert(vinet_audio_play());wait_state(VINET_AUDIO_PLAYING);observe(++q);
    gain=0;adopted=0;observe(++q);assert(!adopted&&adopt_calls==calls);
    gain=256;
    puts("PASS: NOEXEC repeat restore across eight cycles, fast re-mute prevented, denial latched, own gain untouched, shorter synchronous STOP release.");
#elif defined(VINET_LOCAL_ADOPT_PROBE)
    assert(vinet_audio_stop());wait_state(VINET_AUDIO_STOPPED);
    low_battery=0;owner_rc=(int)SCE_APPMGR_ERROR_NOEXEC;
    adopted=1;assert(vinet_audio_play());wait_state(VINET_AUDIO_PLAYING);observe(15);
    adopted=0;observe(16);assert(adopted&&adopt_calls==5);
    observe(17);advance();
    adopted=0;observe(18);assert(!adopted&&adopt_calls==5);
    assert(vinet_audio_stop());wait_state(VINET_AUDIO_STOPPED);
    assert(adopt_calls==6&&!wake_held);
    /* A refused local setter must not loop after NOEXEC, even if the
       system re-adopts briefly and removes adoption again. */
    adopted=1;deny_adopt=1;
    assert(vinet_audio_play());wait_state(VINET_AUDIO_PLAYING);observe(19);
    adopted=0;observe(20);assert(!adopted&&adopt_calls==7);
    advance();assert(adopt_calls==7);
    adopted=1;observe(21);advance();adopted=0;observe(22);
    assert(!adopted&&adopt_calls==7);
    assert(vinet_audio_stop());wait_state(VINET_AUDIO_STOPPED);
    assert(adopt_calls==7);
    /* Do not attempt the local fallback when our own gain was muted. */
    adopted=1;deny_adopt=0;
    assert(vinet_audio_play());wait_state(VINET_AUDIO_PLAYING);observe(23);
    gain=0;adopted=0;observe(24);assert(!adopted&&adopt_calls==7);
    gain=256;
    puts("PASS: NOEXEC one local-only restoration per play, known refusal no retries, muted gain left unchanged.");
#endif
    assert(vinet_audio_shutdown());assert(!opened&&!acquired&&!wake_held&&!gain_calls);
    puts("PASS: dropped adoption with continuing PCM; own or client/no owner restoration, foreign/unknown owner skipped, sustained denial not retried, three-attempt cap, low-battery gate, STOP/shutdown cleanup, no private gain changes.");
}
#elif defined(VINET_POWER_ONLY_TEST)
int main(void)
{
    assert(vinet_audio_init());
    assert(vinet_audio_play());wait_state(VINET_AUDIO_PLAYING);
    assert(lock_calls==1&&wake_held);
    for(int i=0;i<2000&&!power_calls;i++)delay(1000);
    assert(power_calls>0);
    low_battery=1;
    atomic_fetch_add(&clock_offset,6000000ull);
    for(int i=0;i<2000&&wake_held;i++)delay(1000);
    assert(!wake_held&&unlock_calls==1);
    int ticks=power_calls;
    low_battery=0;
    atomic_fetch_add(&clock_offset,6000000ull);
    delay(50000);
    assert(!wake_held&&power_calls==ticks&&lock_calls==1);
    assert(vinet_audio_stop());wait_state(VINET_AUDIO_STOPPED);
    assert(unlock_calls==1);
    low_battery=1;
    assert(vinet_audio_play());wait_state(VINET_AUDIO_PLAYING);
    delay(20000);assert(lock_calls==1&&power_calls==ticks&&!wake_held);
    assert(vinet_audio_stop());wait_state(VINET_AUDIO_STOPPED);
    low_battery=0;deny_lock=1;
    assert(vinet_audio_play());wait_state(VINET_AUDIO_PLAYING);
    delay(20000);assert(lock_calls==2&&!wake_held&&power_calls>ticks);
    assert(vinet_audio_stop());wait_state(VINET_AUDIO_STOPPED);
    assert(unlock_calls==1);
    deny_lock=0;
    assert(vinet_audio_play());wait_state(VINET_AUDIO_PLAYING);
    assert(wake_held);
    fail_output=1;wait_state(VINET_AUDIO_ERROR);
    assert(!wake_held&&unlock_calls==2&&vinet_audio_retryable());
    fail_output=0;
    assert(vinet_audio_play());wait_state(VINET_AUDIO_PLAYING);
    assert(wake_held);
    assert(vinet_audio_shutdown());
    assert(lock_calls==4&&unlock_calls==3&&!wake_held&&!opened&&!acquired);
    puts("PASS: active BGM lock, low-battery release/no reacquire, low-battery start, denied lock keeps audio, output failure and shutdown.");
}
#else
int main(void)
{
    assert(vinet_audio_init());
    assert(vinet_audio_play());
    assert(!vinet_audio_play());
    wait_state(VINET_AUDIO_PLAYING);
    for(int i=0;i<2000 && power_calls==0;i++)delay(1000);
    assert(vinet_audio_blocks()>0 && power_calls>0);
    assert(vinet_audio_stop());wait_state(VINET_AUDIO_STOPPED);
    assert(acquire_calls==1 && open_calls==1 && close_calls==1 && release_calls==1);
    assert(adopt_calls==2 && gain_calls==2 && !adopted && !gain);
    unsigned before=vinet_audio_blocks();int ticks=power_calls;delay(30000);
    assert(vinet_audio_blocks()==before && power_calls==ticks && !opened && !acquired);
    fail_acquire=1;
    assert(vinet_audio_play());wait_state(VINET_AUDIO_ERROR);delay(30000);
    assert(acquire_calls==2 && open_calls==1 && release_calls==1);
    fail_acquire=0;fail_open=1;
    assert(vinet_audio_play());
    for(int i=0;i<2000 && release_calls<2;i++)delay(1000);
    wait_state(VINET_AUDIO_ERROR);
    assert(acquire_calls==3 && open_calls==2 && release_calls==2 && close_calls==1);
    fail_open=0;
    assert(vinet_audio_play());wait_state(VINET_AUDIO_PLAYING);
    assert(vinet_audio_stop());wait_state(VINET_AUDIO_STOPPED);
    assert(!adopted && !gain);
    /* Existing adoption and nonzero gain must not be changed. */
    adopted=1;gain=128;
    assert(vinet_audio_play());wait_state(VINET_AUDIO_PLAYING);
    assert(vinet_audio_stop());wait_state(VINET_AUDIO_STOPPED);
    assert(adopted==1 && gain==128 && adopt_calls==4 && gain_calls==4);
    adopted=0;gain=0;
    int old_ticks=power_calls;
    assert(vinet_audio_play_profile(true));wait_state(VINET_AUDIO_PLAYING);
    assert(vinet_audio_main_test() && profile==0 && !acquired);
    delay(30000);assert(power_calls==old_ticks);
    main_busy=2;
    assert(vinet_audio_stop());wait_state(VINET_AUDIO_STOPPED);
    assert(!opened && !acquired && busy_calls==2 && drain_calls==1);
    /* MAIN releases after BUSY, then BGM can start again without process restart. */
    adopted=1;gain=128;
    assert(vinet_audio_play());wait_state(VINET_AUDIO_PLAYING);
    assert(vinet_audio_stop());wait_state(VINET_AUDIO_STOPPED);
    assert(!opened && !acquired);
    assert(vinet_audio_play_profile(true));wait_state(VINET_AUDIO_PLAYING);
    assert(vinet_audio_shutdown());assert(!opened && !acquired);
    assert(acquire_calls==6 && open_calls==7 && release_calls==5 && close_calls==6);
    assert(drain_calls==2 && busy_calls==2);
    adopted=0;gain=0;
    assert(adopt_calls==4 && gain_calls==4 && !adopted && !gain);
    puts("PASS: mocked BGM acquire/open, PCM output, duplicate play, Stop, failures, retry, BGM adoption and private gain restore, MAIN drain/BUSY retry, subsequent BGM, shutdown cleanup.");
}

#endif
