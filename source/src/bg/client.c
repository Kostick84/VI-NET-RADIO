#include "bg_probe_protocol.h"
#include "log.h"
#ifdef VINET_UI_0620_RELEASE
#include "quick_runtime.h"
static VqUpdate quick_update;
static uint32_t quick_seen;
#ifdef VINET_UI_0622_RELEASE
static bool quick_enabled;
void vinet_audio_quick_policy(bool enabled){quick_enabled=enabled;}
#endif
const VqUpdate *vinet_audio_quick_update(void){return quick_seen?&quick_update:NULL;}
#endif
#include <psp2/bgapputil.h>
#include <psp2/sysmodule.h>
#include <psp2/kernel/threadmgr.h>
#include <psp2/kernel/processmgr.h>
#include <psp2/kernel/cpu.h>
#include <stdatomic.h>

static bool loaded,resident,stale_session,service_ended;
static VinetAudioState status=VINET_AUDIO_STOPPED;
static BgRequest req;
#ifdef VINET_UI_0615_RELEASE
static unsigned next_buffer_kib=256,next_reconnect_seconds=3;
static bool buffer_oom;
void vinet_audio_buffer_policy(unsigned kib,unsigned seconds){next_buffer_kib=kib;next_reconnect_seconds=seconds;}
bool vinet_audio_buffer_oom(void){return buffer_oom;}
#endif
static VinetStreamInfo current_info;
static uint64_t total_traffic,last_traffic,total_content;
static uint32_t last_content,last_pid;
static unsigned current_network;
unsigned vinet_audio_network_kind(void){return current_network;}
uint64_t vinet_audio_received_bytes(void){return total_traffic;}
uint64_t vinet_audio_played_seconds(void){return total_content*2048u/48000u;}
static void update_counters(const BgStatus *s){
    if(s->service_pid!=last_pid){last_pid=s->service_pid;last_traffic=0;last_content=0;}
    if(s->traffic_bytes>=last_traffic)total_traffic+=s->traffic_bytes-last_traffic;
    if(s->content_blocks>=last_content)total_content+=s->content_blocks-last_content;
    else total_content+=(uint32_t)(s->content_blocks-last_content); /* wrap */
    last_traffic=s->traffic_bytes;last_content=s->content_blocks;
}
static char pending_url[VINET_URL_CAP];
static unsigned blocks,owner;
static uint64_t poll_at,start_at,stop_at,last_seen,not_before;
static SceUID launcher=-1;
static atomic_bool launch_done;
static atomic_int launch_rc,launch_fallback;

/* The system launch call may wait on the shell. NEVER invoke it on the
   foreground UI thread; never make the UI wait for this worker to return. */
static int launch_thread(SceSize argc,void *argv)
{
    (void)argc;(void)argv;
    int rc=sceBgAppUtilStartBgApp(0);
    atomic_store(&launch_rc,rc);
    if(rc==(int)0x80106501u || rc==(int)0x80106502u){
        rc=sceBgAppUtilStartBgApp(1);
        atomic_store(&launch_fallback,rc);
    }
    atomic_store_explicit(&launch_done,true,memory_order_release);
    return rc;
}
static bool launch(void)
{
    if(launcher>=0)return false;
    atomic_store(&launch_done,false);
    atomic_store(&launch_rc,0);
    atomic_store(&launch_fallback,0);
    launcher=sceKernelCreateThread("vinet_bg_launch",launch_thread,0x10000110,
                                   64*1024,0,SCE_KERNEL_CPU_MASK_SYSTEM,NULL);
    if(launcher<0)launcher=sceKernelCreateThread("vinet_bg_launch",launch_thread,0x10000100,
                                   64*1024,0,SCE_KERNEL_CPU_MASK_SYSTEM,NULL);
    vinet_log_event("BG_LAUNCH_THREAD",launcher);
    if(launcher<0)return false;
    int rc=sceKernelStartThread(launcher,0,NULL);
    vinet_log_event("BG_LAUNCH_DISPATCH",rc);
    if(rc<0){sceKernelDeleteThread(launcher);launcher=-1;return false;}
    return true;
}
static void set(VinetAudioState s)
{
    if(s!=status){
        if(s==VINET_AUDIO_STOPPED||s==VINET_AUDIO_ERROR)current_network=VNET_UNKNOWN;
        if(s==VINET_AUDIO_STOPPING)stop_at=(uint64_t)sceKernelGetSystemTimeWide();
        status=s;
        if(s!=VINET_AUDIO_PLAYING)memset(&current_info,0,sizeof(current_info));
        vinet_log_event("BG_CLIENT_STATE",s);
    }
}
static bool send_action(unsigned action)
{
#ifdef VINET_UI_069_RELEASE
    vinet_log_event("BG_MAILBOX_ACTION",(int)action);
    if(req.url[0])vinet_log_event("BG_MAILBOX_URL_TAG",vinet_url_tag(req.url));
#endif
    req.action=action;
#ifdef VINET_UI_0620_RELEASE
    /* Each cancellation has its own admission timestamp, including repeated
       Stop while a quick-menu transition is underway. No layout change. */
    if(action==0){uint64_t n=(uint64_t)sceKernelGetSystemTimeWide()+BG_DURATION_US;req.expires=n>req.expires?n:req.expires+1;}
#endif
    return bg_write(BG_REQUEST,&req,sizeof(req));
}
bool vinet_audio_init(void)
{
    owner=(unsigned)sceKernelGetProcessId();
    int rc=sceSysmoduleLoadModule(SCE_SYSMODULE_BG_APP_UTIL);
    vinet_log_event("BG_MODULE_LOAD",rc);
    loaded=rc>=0;
    if(!loaded){set(VINET_AUDIO_ERROR);return false;}
    /* A prior UI may have crashed. Invalidate its mailbox before allowing a
       new session, and give the old service time to release BGM and exit. */
    BgRequest old={0};
    if(bg_read(BG_REQUEST,&old,sizeof(old)) && (bg_request_magic(old.magic)||old.magic==0x564e423eu) && old.owner && old.token){
        old.action=2;
        if(!bg_write(BG_REQUEST,&old,sizeof(old))){set(VINET_AUDIO_ERROR);loaded=false;return false;}
        not_before=(uint64_t)sceKernelGetSystemTimeWide()+1500000ull;
        vinet_log_event("BG_PREVIOUS_SESSION_CANCELLED",0);
    }
#ifdef VINET_UI_0615_RELEASE
    else {
        struct {uint64_t token,expires;uint32_t magic,action,owner,source;char url[VINET_URL_CAP];} legacy={0};
        if(bg_read(BG_REQUEST,&legacy,sizeof(legacy))&&bg_request_magic(legacy.magic)&&legacy.token&&legacy.owner){
            legacy.action=2;
            if(!bg_write(BG_REQUEST,&legacy,sizeof(legacy))){set(VINET_AUDIO_ERROR);loaded=false;return false;}
            not_before=(uint64_t)sceKernelGetSystemTimeWide()+1500000ull;
        }
    }
#endif
    return true;
}
static bool play_request(unsigned source,const char *url)
{
    if(source>VINET_SOURCE_LOCAL_AAC)return false;
    if(!loaded || stale_session || (status!=VINET_AUDIO_STOPPED && status!=VINET_AUDIO_ERROR))return false;
    uint64_t now=(uint64_t)sceKernelGetSystemTimeWide();
    if(now<not_before)return false;
    /* Don't call launch twice if the OS has not returned from its first call.
       If the service has acknowledged its presence, mailbox-only replay is OK. */
    if(resident && now-last_seen>BG_STATUS_FRESH_US){resident=false;not_before=now+1500000ull;return false;}
    if(!resident && launcher>=0)return false;
    if(status==VINET_AUDIO_ERROR && req.token && (req.source==VINET_SOURCE_RADIO || now<req.expires) && !resident && !service_ended)return false;
#ifdef VINET_UI_0620_RELEASE
    quick_seen=0;memset(&quick_update,0,sizeof(quick_update));
#endif
    req=(BgRequest){.token=(now^((uint64_t)owner<<32))|1,
                    .expires=now+BG_DURATION_US,.magic=BG_MAGIC,.action=1,.owner=owner,.source=source};
#ifdef VINET_UI_066_RELEASE
    if(vinet_log_session_enabled())req.magic=BG_MAGIC_LOG;
#ifdef VINET_UI_0622_RELEASE
    if(quick_enabled)req.magic=vinet_log_session_enabled()?BG_MAGIC_LOG_QUICK:BG_MAGIC_QUICK;
#endif
#endif
#ifdef VINET_UI_0615_RELEASE
    req.buffer_kib=next_buffer_kib;req.reconnect_seconds=next_reconnect_seconds;buffer_oom=false;
#endif
    if(url)memcpy(req.url,url,strlen(url)+1);
#ifdef VINET_UI_069_RELEASE
    if(url)vinet_log_event("BG_PLAY_URL_TAG",vinet_url_tag(url));
#endif
    if(!bg_write(BG_REQUEST,&req,sizeof(req))){set(VINET_AUDIO_ERROR);return false;}
    service_ended=false;start_at=now;poll_at=0;blocks=0;
    set(VINET_AUDIO_STARTING);
    vinet_log_event("BG_PLAY_VIA_RESIDENT",resident);
    if(!resident && !launch()){
        /* launch() failed before dispatch; no new BG instance was started.
           Cancel its mailbox. Allow retry only after writing cancellation. */
        if(send_action(0))req.token=0;
        set(VINET_AUDIO_ERROR);return false;
    }
    return true;
}
bool vinet_audio_play_source(unsigned source){pending_url[0]=0;return play_request(source,NULL);}
const char *vinet_audio_station_url(void){return req.url;}
const VinetStreamInfo *vinet_audio_stream_info(void){return &current_info;}
bool vinet_audio_play_url(const char *url){
    if(!vinet_url_type(url,VINET_URL_CAP)||!loaded||stale_session)return false;
    if((status==VINET_AUDIO_STARTING||status==VINET_AUDIO_BUFFERING)||status==VINET_AUDIO_PLAYING||status==VINET_AUDIO_RECONNECTING){
        if(req.source==VINET_SOURCE_RADIO&&!strcmp(req.url,url))return true;
#ifdef VINET_UI_069_RELEASE
        vinet_log_event("BG_SWITCH_CANCEL_TAG",vinet_url_tag(url));
#endif
        if(!send_action(0)){pending_url[0]=0;set(VINET_AUDIO_ERROR);return false;}
        set(VINET_AUDIO_STOPPING);poll_at=0;
    }
    if(status==VINET_AUDIO_STOPPING){
#ifdef VINET_UI_0620_RELEASE
        if(req.action!=0&&!send_action(0))return false;
#endif
        memcpy(pending_url,url,strlen(url)+1);return true;
    }
    pending_url[0]=0;return play_request(VINET_SOURCE_RADIO,url);
}
bool vinet_audio_play_profile(bool main_test){return vinet_audio_play_source(main_test?VINET_SOURCE_TONE:VINET_SOURCE_RADIO);}
bool vinet_audio_play(void){return vinet_audio_play_source(VINET_SOURCE_RADIO);}
unsigned vinet_audio_source(void){return req.source;}
bool vinet_audio_main_test(void){return req.source==VINET_SOURCE_TONE;}
VinetAudioState vinet_audio_state(void){return status;}
unsigned vinet_audio_blocks(void){return blocks;}
bool vinet_audio_stop(void)
{
#ifdef VINET_UI_069_RELEASE
    vinet_log_event("BG_STOP_EXPLICIT",(int)status);
#endif
    bool had_pending=pending_url[0]!=0;pending_url[0]=0;
    if(status==VINET_AUDIO_STOPPING){
#ifdef VINET_UI_0620_RELEASE
        /* Also cancel a switch initiated by the service. */
        return req.token&&send_action(0);
#else
        return had_pending;
#endif
    }
#ifdef VINET_UI_0620_RELEASE
    (void)had_pending;
#endif
    if(!req.token)return false;
    if(status==VINET_AUDIO_ERROR && resident && !stale_session){
        if(!send_action(0))return false;
        poll_at=0;return true; /* still ERROR until worker confirms STOPPED */
    }
    if(status!=VINET_AUDIO_BUFFERING && status!=VINET_AUDIO_STARTING && status!=VINET_AUDIO_PLAYING && status!=VINET_AUDIO_RECONNECTING)return false;
    if(!send_action(0)){set(VINET_AUDIO_ERROR);return false;}
    set(VINET_AUDIO_STOPPING);poll_at=0;return true;
}
void vinet_audio_drain_log(void)
{
    /* Join only a completed thread, nonblocking check. No logging inside
       launch_thread: the original diagnostic queue is single-producer. */
    if(launcher>=0 && atomic_load_explicit(&launch_done,memory_order_acquire)){
        SceUInt timeout=1;int result=0;
        if(sceKernelWaitThreadEnd(launcher,&result,&timeout)>=0){
            vinet_log_event("BG_START_MODE_0",atomic_load(&launch_rc));
            if(atomic_load(&launch_rc)==(int)0x80106501u || atomic_load(&launch_rc)==(int)0x80106502u)
                vinet_log_event("BG_START_MODE_1",atomic_load(&launch_fallback));
            sceKernelDeleteThread(launcher);launcher=-1;
            /* A status acknowledgement is stronger evidence than the API's
               result: the launch can return late, after audio has started. */
            if(result<0 && status==VINET_AUDIO_STARTING && !resident)
                vinet_log_event("BG_LAUNCH_REPORTED_ERROR",result);
        }
    }
    if(!req.token)return;
    uint64_t now=(uint64_t)sceKernelGetSystemTimeWide();
    if(now<poll_at)return;
    poll_at=now+((status==VINET_AUDIO_BUFFERING || status==VINET_AUDIO_STARTING || status==VINET_AUDIO_STOPPING)?250000ull:500000ull);
    BgStatus s={0};
    if(bg_read(BG_STATUS,&s,sizeof(s)) && bg_valid_status(&s,req.token) &&
       s.owner==owner && s.updated<=now && now-s.updated<=BG_STATUS_FRESH_US){
        if(!s.resident && (s.state==VINET_AUDIO_STOPPED || s.state==VINET_AUDIO_ERROR)){
            if(!service_ended)not_before=now+1500000ull;
            service_ended=true;
            stale_session=false;
        }
#ifdef VINET_UI_0615_RELEASE
        buffer_oom=s.buffer_oom!=0;
#endif
        resident=!!s.resident;
        last_seen=s.updated;
        blocks=s.blocks;
        update_counters(&s);current_network=s.network;
        if(s.state==VINET_AUDIO_STOPPED || (s.state==VINET_AUDIO_ERROR && s.resident))stale_session=false;
#ifdef VINET_UI_0620_RELEASE
        bool external=false;
        uint32_t qe=s.reserved&0x7fffffffu;
        if(qe && qe!=quick_seen){
            VqUpdate u={0};
            if(bg_read(VQ_UPDATE,&u,sizeof(u))&&u.token==req.token&&u.owner==owner&&u.magic==VQ_MAGIC&&u.epoch==qe&&
               vinet_url_type(u.station.url,sizeof(u.station.url))&&memchr(u.station.name,0,sizeof(u.station.name))){
                quick_update=u;quick_seen=u.epoch;
                memcpy(req.url,u.station.url,strlen(u.station.url)+1);
                /* A foreground cancellation/switch wins if already sent. */
                external=!(status==VINET_AUDIO_STOPPING&&req.action==0);
                if(external){if(s.state==VINET_AUDIO_STARTING||s.state==VINET_AUDIO_BUFFERING)start_at=now;
                    if(s.state==VINET_AUDIO_STOPPING)stop_at=now;
                    if(s.state!=VINET_AUDIO_STOPPING)req.action=1;}
                vinet_log_event("BG_QUICK_UI_ACK",u.epoch);
            }
        }
        if(external || (status!=VINET_AUDIO_STOPPING && status!=VINET_AUDIO_ERROR) || s.state==VINET_AUDIO_STOPPED || s.state==VINET_AUDIO_ERROR)
#else
        if((status!=VINET_AUDIO_STOPPING && status!=VINET_AUDIO_ERROR) || s.state==VINET_AUDIO_STOPPED || s.state==VINET_AUDIO_ERROR)
#endif
            set((VinetAudioState)s.state);
        if(status==VINET_AUDIO_PLAYING && s.state==VINET_AUDIO_PLAYING &&
           req.source==VINET_SOURCE_RADIO && vinet_stream_info_valid(&s.info))
            current_info=s.info;
        else if(status!=VINET_AUDIO_PLAYING || req.source!=VINET_SOURCE_RADIO)
            memset(&current_info,0,sizeof(current_info));
    }
    /* set(STOPPING) samples the clock after the initial poll timestamp.
       Refresh now and guard subtraction: unsigned wrap previously caused
       an immediate false timeout on the service-initiated test deadline. */
    now=(uint64_t)sceKernelGetSystemTimeWide();
    if((status==VINET_AUDIO_PLAYING||status==VINET_AUDIO_RECONNECTING) && last_seen && now>=last_seen && now-last_seen>BG_STATUS_LOST_US){
        /* A stale mailbox does not prove that a process has exited.
           Cancel and expose the fault; do not start another copy until
           STOPPED is observed or the user restarts the UI. */
        vinet_log_event("BG_STATUS_STALE",0);
        stale_session=true;resident=false;send_action(0);set(VINET_AUDIO_ERROR);
    }
    if(((status==VINET_AUDIO_STARTING||status==VINET_AUDIO_BUFFERING) && now>=start_at && now-start_at>BG_START_TIMEOUT_US) ||
       (status==VINET_AUDIO_STOPPING && now>=stop_at && now-stop_at>BG_STOP_TIMEOUT_US) ||
       (req.source!=VINET_SOURCE_RADIO && status!=VINET_AUDIO_STOPPED && status!=VINET_AUDIO_ERROR && now>req.expires+5000000ull)){
        vinet_log_event("BG_CLIENT_TIMEOUT",status);
        send_action(0);set(VINET_AUDIO_ERROR);
    }
    if(status==VINET_AUDIO_ERROR)pending_url[0]=0;
    if(status==VINET_AUDIO_STOPPED&&pending_url[0]&&!stale_session&&now>=not_before&&
       (resident||launcher<0)){
        char url[VINET_URL_CAP];memcpy(url,pending_url,strlen(pending_url)+1);pending_url[0]=0;
        bool ok=play_request(VINET_SOURCE_RADIO,url);vinet_log_event("BG_STATION_SWITCH_START",ok);
    }
}
bool vinet_audio_shutdown(void)
{
    pending_url[0]=0;
    bool ok=true;
    if(req.token)ok=send_action(2);
    /* Never unload code under a blocked launcher; process exit reclaims it. */
    if(loaded && launcher<0){int rc=sceSysmoduleUnloadModule(SCE_SYSMODULE_BG_APP_UTIL);vinet_log_event("BG_MODULE_UNLOAD",rc);if(rc<0)ok=false;}
    loaded=false;
    return ok;
}
