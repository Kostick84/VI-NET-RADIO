#include "bg_probe_protocol.h"
#include "log.h"
#include "radio_mp3.h"
#ifdef VINET_UI_0620_RELEASE
#include "quick_runtime.h"
#include <string.h>
static uint32_t quick_epoch;
#ifdef VINET_UI_0621_RELEASE
/* Metadata cache is owned by the BG service, independent of the UI cursor.
   Lookup is bounded per token; nothing is allocated, and the existing status
   heartbeat carries the optional display tail. */
static bool quick_display_enabled,quick_name_known;
static uint64_t quick_name_token;
static unsigned quick_name_attempts;
static uint32_t quick_language=VQ_LANG_EN;
static char quick_name[VQ_NAME_CAP];
static void quick_name_reset(uint64_t token){
    if(quick_name_token==token)return;
    quick_name_token=token;memset(quick_name,0,sizeof(quick_name));quick_name_known=false;quick_name_attempts=0;
}
static void quick_name_set(uint64_t token,const VqStation *station){
    quick_name_reset(token);
    if(!station->name[0]||!memchr(station->name,0,sizeof(station->name)))return;
    memcpy(quick_name,station->name,sizeof(quick_name));quick_name_known=true;
}
static void quick_display_status(const BgRequest *r,VqDisplay *out){
    if(!quick_display_enabled||r->source!=VINET_SOURCE_RADIO)return;
    quick_name_reset(r->token);
    if(!quick_name_known && quick_name_attempts<3 && r->url[0]){
        VqStation station={0};uint32_t group;
        ++quick_name_attempts;
        if(vq_read_current(r->owner,r->url,&station,&group))quick_name_set(r->token,&station);
    }
    out->magic=VQ_DISPLAY_MAGIC;out->language=quick_language;
    memcpy(out->station,quick_name,sizeof(out->station));
}
#endif
static bool publish_quick(const BgRequest *r,const VqStation *station,uint32_t group){
    VqUpdate u={.token=r->token,.magic=VQ_MAGIC,.owner=r->owner,.epoch=quick_epoch+1,.group=group,.station=*station};
    if(!u.epoch||u.epoch>=0x80000000u)u.epoch=1;
    if(!bg_write(VQ_UPDATE,&u,sizeof(u)))return false;
    quick_epoch=u.epoch;
#ifdef VINET_UI_0621_RELEASE
    quick_name_set(r->token,station);
#endif
    return true;
}
static VqStation current_quick(const BgRequest *r,uint32_t *group){
    VqStation s={0};*group=VQ_UNKNOWN_GROUP;
    if(!vq_read_current(r->owner,r->url,&s,group))memcpy(s.url,r->url,strlen(r->url)+1);
    return s;
}
#endif
#ifdef VINET_MEM5_EXPERIMENT
#include "bg_memory_probe.h"
#endif
#ifdef VINET_UI_063_RELEASE
#include "settings.h"
#include "store.h"
static char policy_data[8193];
#endif
#include <psp2/kernel/cpu.h>
#include <psp2/kernel/threadmgr.h>
#include <psp2/kernel/processmgr.h>
#include <psp2/appmgr.h>
const unsigned int sceUserMainThreadCpuAffinityMask=SCE_KERNEL_CPU_MASK_SYSTEM;
const int sceUserMainThreadPriority=0x10000100;
const SceSize sceUserMainThreadStackSize=64*1024;
unsigned int _newlib_heap_size_user=1024*1024;

#ifdef VINET_OWNER_EXIT_PROBE
/* Callback is delivered on the service's own callback-aware wait. Do not
   perform file I/O or release worker-owned resources in callback context. */
static unsigned exit_owner;
static bool exit_notified;
static int owner_exit_cb(int id,int count,int arg,void *data)
{
    (void)id;(void)count;(void)data;
    if((unsigned)arg==exit_owner)exit_notified=true;
    return 0;
}
#endif

static void report(const BgRequest *r,VinetAudioState state,bool resident)
{
    BgStatus s={.token=r->token,.updated=(uint64_t)sceKernelGetSystemTimeWide(),
                .magic=BG_MAGIC,.state=state,.blocks=vinet_audio_blocks(),
                .owner=r->owner,.resident=resident,.traffic_bytes=vinet_radio_traffic_bytes(),
                .network=vinet_radio_network_kind(),.content_blocks=vinet_audio_content_blocks(),.service_pid=(uint32_t)sceKernelGetProcessId()};
#ifdef VINET_UI_0615_RELEASE
    s.buffer_oom=state==VINET_AUDIO_ERROR&&r->source==VINET_SOURCE_RADIO&&vinet_radio_buffer_oom();
#ifdef VINET_UI_0620_RELEASE
#ifdef VINET_UI_0622_RELEASE
    s.reserved=bg_request_quick(r->magic)?0x80000000u|quick_epoch:0;
#else
    s.reserved=0x80000000u|quick_epoch;
#endif
#ifdef VINET_UI_0621_RELEASE
    quick_display_status(r,&s.quick_display);
#endif
#endif
#endif
    if(state==VINET_AUDIO_PLAYING&&r->source==VINET_SOURCE_RADIO)
        (void)vinet_radio_stream_info(&s.info);
    bg_write(BG_STATUS,&s,sizeof(s));
}

static bool play_request(const BgRequest *r){
#ifdef VINET_UI_060_RELEASE
    if(r->source!=VINET_SOURCE_RADIO)return false;
#endif
    if(r->source==VINET_SOURCE_RADIO){
#ifdef VINET_UI_063_RELEASE
        VinetSettings s;vinet_settings_defaults(&s);
        int n=vinet_store_read(VINET_SETTINGS_PATH,policy_data,sizeof(policy_data),NULL);
        if(n>=0)(void)vinet_settings_parse(&s,policy_data,(size_t)n);
#ifdef VINET_UI_0621_RELEASE
        quick_language=s.language==VLANG_RU?VQ_LANG_RU:VQ_LANG_EN;
#endif
#ifdef VINET_UI_0615_RELEASE
        if(!vinet_radio_set_stream_policy(r->buffer_kib,s.reconnect_attempts,r->reconnect_seconds))return false;
        vinet_log_event("BG_POLICY_COMPRESSED_KIB",r->buffer_kib);
        vinet_log_event("BG_POLICY_RETRY_SECONDS",r->reconnect_seconds);
#else
        if(!vinet_radio_set_policy(s.compressed_buffer_kib,s.reconnect_attempts))return false;
#endif
#ifdef VINET_UI_0615_RELEASE
        vinet_log_event("BG_POLICY_BUFFER_KIB",r->buffer_kib);
#else
        vinet_log_event("BG_POLICY_BUFFER_KIB",s.compressed_buffer_kib);
#endif
        vinet_log_event("BG_POLICY_RETRIES",s.reconnect_attempts);
#endif
        if(!vinet_radio_set_url(r->url))return false;
    }
    return vinet_audio_play_source(r->source);
}

int main(void)
{
    BgRequest r={0};
#ifdef VINET_UI_066_RELEASE
    bool read_request=bg_read(BG_REQUEST,&r,sizeof(r));
    /* Service may start long after the UI, so use the mode in its request.
       A failed log initialization must not prevent radio playback. */
#ifdef VINET_UI_0622_RELEASE
    (void)vinet_log_init_mode(read_request&&bg_request_log(r.magic));
#else
    (void)vinet_log_init_mode(read_request&&r.magic==BG_MAGIC_LOG);
#endif
#else
    if(!vinet_log_init())return 1;
    bool read_request=bg_read(BG_REQUEST,&r,sizeof(r));
#endif
    vinet_log_event("BG_SERVICE_START",sceKernelGetProcessId());
    uint64_t now=(uint64_t)sceKernelGetSystemTimeWide();
    if(!read_request ||
       !(bg_valid_request(&r,now) || (r.action==0 && bg_request_magic(r.magic) && r.token && r.owner &&
         r.source<=VINET_SOURCE_LOCAL_AAC && r.expires>now && r.expires-now<=BG_DURATION_US))){
        vinet_log_event("BG_REQUEST_REJECTED",0);vinet_log_shutdown();sceKernelExitProcess(1);return 1;
    }
#ifdef VINET_OWNER_EXIT_PROBE
    exit_owner=r.owner;
    exit_notified=false;
    SceUID exit_callback=sceKernelCreateCallback("vinet_owner_exit",0,owner_exit_cb,NULL);
    vinet_log_event("BG_OWNER_EXIT_CB_CREATE",exit_callback);
    bool exit_registered=false;
    if(exit_callback>=0){
        int cb_rc=sceKernelRegisterProcessTerminationCallback((ScePID)r.owner,exit_callback);
        vinet_log_event("BG_OWNER_EXIT_CB_REGISTER",cb_rc);
        exit_registered=cb_rc>=0;
    }
    bool exit_wait=exit_registered;
#endif
#ifdef VINET_UI_066_RELEASE
    vinet_log_event("BG_UI_OWNER_PID",(int)r.owner);
    vinet_log_event("SESSION_SYSTEM_US_LO",(int)(uint32_t)now);
    vinet_log_event("SESSION_SYSTEM_US_HI",(int)(uint32_t)(now>>32));
    vinet_log_event("BG_START_SOURCE",(int)r.source);
    vinet_log_event("BG_START_ACTION",(int)r.action);
#endif
#ifdef VINET_MEM5_EXPERIMENT
#ifdef VINET_UI_0617_RELEASE
    /* The client sends the effective (not pending) buffer for this UI run. */
    if(r.buffer_kib==1024)vinet_bg_memory_probe();
    else vinet_log_event("BG_MEM5_NOT_NEEDED",r.buffer_kib);
#else
    vinet_bg_memory_probe();
#endif
#endif
    bool starting=r.action==1,stopping=false,owner_verified=false,past_lease_reported=false,continuous_announced=false;
    bool ok=vinet_audio_init() && (!starting || play_request(&r));
    uint64_t next_report=now+BG_STATUS_PERIOD_US,next_log=0,next_flush=0,next_owner=0,idle_at=starting?0:now,command_at=now;
    report(&r,starting?VINET_AUDIO_STARTING:VINET_AUDIO_STOPPED,true);
    VinetAudioState idle_state=VINET_AUDIO_STOPPED;
    unsigned bad=0,owner_misses=0;
#ifdef VINET_UI_0622_RELEASE
    bool reserve_idle_released=false;
#endif
#ifdef VINET_UI_0620_RELEASE
    SceUID quick_pipe=-1;
    uint64_t quick_probe_at=0,consumed_stop=r.action==0?r.expires:0;
    bool quick_pending=false;
    VqStation quick_target={0};uint32_t quick_group=VQ_UNKNOWN_GROUP;
#endif
#ifdef VINET_POWER_PROBE
    uint64_t last_wall=now,last_proc=sceKernelGetProcessTimeWide();
    unsigned last_blocks=vinet_audio_blocks();
#endif
    while(ok){
#ifdef VINET_OWNER_EXIT_PROBE
        if(exit_notified){
            vinet_audio_owner_terminated();
            vinet_log_event("BG_OWNER_EXIT_CB_RECEIVED",(int)exit_owner);
            vinet_log_flush();
            break;
        }
#endif
        now=(uint64_t)sceKernelGetSystemTimeWide();
#ifdef VINET_POWER_PROBE
        uint64_t proc=sceKernelGetProcessTimeWide();
        unsigned blocks=vinet_audio_blocks();
        if(now>=last_wall && now-last_wall>1500000ull){
            uint64_t gap=(now-last_wall)/1000ull;
            uint64_t pgap=proc>=last_proc?(proc-last_proc)/1000ull:0;
            vinet_log_event("BG_SERVICE_WALL_GAP_MS",(int)(gap>0x7fffffffull?0x7fffffffull:gap));
            vinet_log_event("BG_SERVICE_GAP_PROC_MS",(int)(pgap>0x7fffffffull?0x7fffffffull:pgap));
            vinet_log_event("BG_SERVICE_GAP_BLOCKS",(int)(blocks-last_blocks));
        }
        last_wall=now;last_proc=proc;last_blocks=blocks;
#endif
        /* Only use NOT_FOUND to stop after the API successfully observed this
           exact owner. Unknown/denied lookups are not evidence of termination.
           A suspended owner still exists; do not rely on foreground heartbeats. */
        if(now>=next_owner){
            SceUID pid=-1;
            int rc=sceAppMgrGetIdByName(&pid,"VINET0004");
            if(rc==0 && (unsigned)pid==r.owner){if(!owner_verified)vinet_log_event("BG_OWNER_VERIFIED",pid);owner_verified=true;owner_misses=0;}
            else if((rc==0 && pid>0 && (unsigned)pid!=r.owner) ||
                    (owner_verified && rc==(int)SCE_APPMGR_ERROR_NOT_FOUND)){
                if(++owner_misses>=3){
#ifdef VINET_OWNER_EXIT_PROBE
                    vinet_audio_owner_terminated();
#endif
                    vinet_log_event("BG_OWNER_GONE",rc);break;}

            }else {owner_misses=0;if(!owner_verified && next_owner==0)vinet_log_event("BG_OWNER_LOOKUP_UNAVAILABLE",rc);}
            next_owner=now+1000000ull;
        }
        vinet_audio_drain_log();
        VinetAudioState state=vinet_audio_state();
        if(state==VINET_AUDIO_ERROR){
            /* Fail only the playback session, not the BG process, when
               every resource is safely released. The resident worker can
               accept a new token for either MP3 or the reference tone. */
            if(!vinet_audio_retryable()){ok=false;vinet_log_event("BG_UNSAFE_TO_REPLAY",0);break;}
            if(!stopping && (!idle_at || idle_state!=VINET_AUDIO_ERROR)){
                starting=false;idle_at=now;idle_state=VINET_AUDIO_ERROR;
                report(&r,idle_state,true);next_report=now+BG_STATUS_PERIOD_US;
                vinet_log_event("BG_RECOVERABLE_ERROR_IDLE",0);
            }
        }
        if(!past_lease_reported && !stopping && !idle_at && state==VINET_AUDIO_PLAYING &&
           r.source==VINET_SOURCE_RADIO && owner_verified && now>=r.expires){
            past_lease_reported=true;vinet_log_event("BG_RADIO_PAST_LEASE",0);
        }
        if(starting && (state==VINET_AUDIO_PLAYING||state==VINET_AUDIO_RECONNECTING)){
            starting=false;next_report=0;
        }
        if(!continuous_announced&&!idle_at&&!stopping&&state==VINET_AUDIO_PLAYING&&r.source==VINET_SOURCE_RADIO){
            continuous_announced=true;vinet_log_event("BG_RADIO_CONTINUOUS",owner_verified);
        }
        if(stopping && state==VINET_AUDIO_STOPPED && now-command_at>=200000ull){
            stopping=false;starting=false;idle_at=now;idle_state=VINET_AUDIO_STOPPED;
            report(&r,VINET_AUDIO_STOPPED,true);
            next_report=now+BG_STATUS_PERIOD_US;
            vinet_log_event("BG_SERVICE_IDLE",0);
        }
        BgRequest cur={0};
        if(!bg_read(BG_REQUEST,&cur,sizeof(cur))){
            if(++bad>=5){vinet_log_event("BG_REQUEST_LOST",0);break;}
        }else{
            bad=0;
            if(cur.magic!=r.magic || cur.owner!=r.owner || cur.action==2){
                vinet_log_event("BG_SESSION_CLOSED",0);break;
            }
#ifdef VINET_UI_0620_RELEASE
            bool ui_stop=cur.token==r.token&&cur.action==0&&cur.expires!=consumed_stop;
            if(ui_stop){consumed_stop=cur.expires;quick_pending=false;}
            if(cur.token!=r.token&&bg_valid_request(&cur,now))quick_pending=false;
#else
            bool ui_stop=cur.token==r.token&&cur.action==0;
#endif
            if(cur.token!=r.token && idle_at && !stopping && bg_valid_request(&cur,now)){
#ifdef VINET_UI_0620_RELEASE
                quick_epoch=0;quick_pending=false;consumed_stop=0;
#endif
                r=cur;idle_at=0;starting=true;past_lease_reported=false;continuous_announced=false;command_at=now;
                report(&r,VINET_AUDIO_STARTING,true);
                next_report=now+BG_STATUS_PERIOD_US;
                ok=play_request(&r);
                vinet_log_event("BG_RESIDENT_REPLAY",ok);
                if(!ok)break;
#ifdef VINET_UI_0620_RELEASE
            }else if(cur.token!=r.token&&!idle_at&&!stopping&&bg_valid_request(&cur,now)){
                /* A foreground Play can race with the STOPPED notification
                   of an external step. Stop the old token before admitting
                   the newer foreground request; never run two decoders. */
                stopping=true;starting=false;command_at=now;
                ok=vinet_audio_stop();if(!ok)break;
                report(&r,VINET_AUDIO_STOPPING,true);next_report=now+BG_STATUS_PERIOD_US;
                vinet_log_event("BG_QUICK_UI_PREEMPT",0);
#endif
            }else if(idle_at && idle_state==VINET_AUDIO_ERROR &&
                     ui_stop){
                idle_at=0;stopping=true;starting=false;command_at=now;
                ok=vinet_audio_stop();
                if(!ok)break;
                report(&r,VINET_AUDIO_STOPPING,true);next_report=now+BG_STATUS_PERIOD_US;
                vinet_log_event("BG_ERROR_CLEARED_REQUEST",0);
            }else if(!idle_at && !stopping &&
                     (ui_stop || bg_playback_expired(&r,now,owner_verified))){
                stopping=true;starting=false;command_at=now;
                vinet_audio_stop();
                report(&r,VINET_AUDIO_STOPPING,true);
                next_report=now+BG_STATUS_PERIOD_US;
                vinet_log_event(ui_stop?"BG_CANCELLED":
                                r.source==VINET_SOURCE_RADIO?"BG_UNVERIFIED_OWNER_LEASE":"BG_DEADLINE",0);
            }
        }
#ifdef VINET_UI_0620_RELEASE
        /* One optional pipe, no additional threads or audio/network buffers.
           Owner verification still controls session lifetime. */
#ifdef VINET_UI_0622_RELEASE
        if(bg_request_quick(r.magic)&&quick_pipe<0 && now>=quick_probe_at){
#else
        if(quick_pipe<0 && now>=quick_probe_at){
#endif
            quick_probe_at=now+2000000ull;quick_pipe=vqOpenPipe(VQ_PIPE);
            if(quick_pipe>=0){
#ifdef VINET_UI_0621_RELEASE
                quick_display_enabled=true;next_report=0;
#endif
                vinet_log_event("BG_QUICK_PIPE",quick_pipe);
            }}
        if(quick_pending&&idle_at&&!stopping&&idle_state==VINET_AUDIO_STOPPED&&owner_verified){
            if(publish_quick(&r,&quick_target,quick_group)){
                memcpy(r.url,quick_target.url,strlen(quick_target.url)+1);r.expires=now+BG_DURATION_US;
                idle_at=0;starting=true;past_lease_reported=false;continuous_announced=false;command_at=now;
                report(&r,VINET_AUDIO_STARTING,true);next_report=now+BG_STATUS_PERIOD_US;
                ok=play_request(&r);vinet_log_event("BG_QUICK_SWITCH_START",ok);
            }else vinet_log_event("BG_QUICK_SYNC_WRITE_FAIL",0);
            quick_pending=false;if(!ok)break;
        }
        if(quick_pipe>=0){
            VqCommand cmd={0};
            /* At most one command for this loop; stale/foreign messages are dropped. */
            if(sceKernelTryReceiveMsgPipe(quick_pipe,&cmd,sizeof(cmd),1,NULL)>=0){
                if(owner_verified&&r.source==VINET_SOURCE_RADIO&&!bad&&vq_valid_command(&cmd,r.token,r.owner,(uint64_t)sceKernelGetSystemTimeWide())&&!stopping&&!quick_pending){
                    if(cmd.action==VQ_TOGGLE && idle_at){
                        uint32_t group;VqStation st=current_quick(&r,&group);
                        if(vinet_url_type(r.url,sizeof(r.url))&&publish_quick(&r,&st,group)){
                            r.expires=now+BG_DURATION_US;idle_at=0;starting=true;past_lease_reported=false;continuous_announced=false;command_at=now;
                            report(&r,VINET_AUDIO_STARTING,true);next_report=now+BG_STATUS_PERIOD_US;
                            ok=play_request(&r);vinet_log_event("BG_QUICK_PLAY",ok);if(!ok)break;
                        }
                    }else if(!idle_at && (cmd.action==VQ_TOGGLE || vq_read_neighbor(r.owner,r.url,cmd.action,&quick_target,&quick_group))){
                        bool jump=cmd.action!=VQ_TOGGLE;
                        uint32_t group;VqStation st=current_quick(&r,&group);
                        /* Publish transition before changing audio, so the UI can
                           adopt a service-initiated STOPPING even after suspend. */
                        if(publish_quick(&r,&st,group)){
                            ok=vinet_audio_stop();if(!ok)break;
                            quick_pending=jump;stopping=true;starting=false;command_at=now;
                            report(&r,VINET_AUDIO_STOPPING,true);next_report=now+BG_STATUS_PERIOD_US;
                            vinet_log_event(jump?"BG_QUICK_STEP":"BG_QUICK_STOP",cmd.action);
                        }
                    }else vinet_log_event("BG_QUICK_NO_TARGET",cmd.action);
                }else vinet_log_event("BG_QUICK_IGNORED",cmd.action);
            }
        }
        /* When the optional plugin is loaded, keep the already-running service
           resident after Stop, with decoder and buffers released. This allows
           Play from a game after any idle duration. Owner exit still ends it. */
        if(idle_at && now-idle_at>=BG_IDLE_US && (quick_pipe<0 || !owner_verified)){vinet_log_event("BG_IDLE_EXPIRED",0);break;}
#else
        if(idle_at && now-idle_at>=BG_IDLE_US){vinet_log_event("BG_IDLE_EXPIRED",0);break;}
#endif
#ifdef VINET_UI_0622_RELEASE
        /* Preserve the reservation through immediate local/quick switches
           and release after a real stop. Only after the audio owner has
           acknowledged idle, never while a producer might still access it. */
        if(!idle_at)reserve_idle_released=false;
        else if(!stopping&&!reserve_idle_released&&now-idle_at>=3000000ull){
            if(!vinet_radio_release_reserve()){ok=false;vinet_log_event("BG_COMPRESSED_IDLE_RELEASE_FAIL",0);break;}
            reserve_idle_released=true;vinet_log_event("BG_COMPRESSED_IDLE_RELEASE",1);
        }
#endif
        if((starting || stopping) && now-command_at>(starting?BG_START_TIMEOUT_US:BG_STOP_TIMEOUT_US)){ok=false;vinet_log_event("BG_AUDIO_TRANSITION_TIMEOUT",state);break;}
        if(now>=next_report){
            /* Use command state, not the pre-command audio snapshot. */
            report(&r,idle_at?idle_state:stopping?VINET_AUDIO_STOPPING:starting?(state==VINET_AUDIO_BUFFERING?VINET_AUDIO_BUFFERING:VINET_AUDIO_STARTING):vinet_audio_state(),true);
            next_report=now+BG_STATUS_PERIOD_US;
        }
        if(now>=next_log){vinet_log_event("BG_SERVICE_HEARTBEAT_BLOCKS",(int)vinet_audio_blocks());
#ifdef VINET_UI_066_RELEASE
            vinet_log_event("BG_SERVICE_HEARTBEAT_STATE",state);
            vinet_log_event("BG_SERVICE_HEARTBEAT_CONTENT_BLOCKS",(int)vinet_audio_content_blocks());
            vinet_log_event("BG_SERVICE_HEARTBEAT_NETWORK",vinet_radio_network_kind());
            uint64_t traffic=vinet_radio_traffic_bytes();
            vinet_log_event("BG_SERVICE_TRAFFIC_BYTES_LO",(int)(uint32_t)traffic);
            vinet_log_event("BG_SERVICE_TRAFFIC_BYTES_HI",(int)(uint32_t)(traffic>>32));
#endif
            next_log=now+5000000ull;}
        if(now>=next_flush){vinet_log_flush();next_flush=now+1000000ull;}
#ifdef VINET_OWNER_EXIT_PROBE
        if(exit_wait){
            int wait_rc=sceKernelDelayThreadCB(BG_COMMAND_PERIOD_US);
            if(wait_rc<0 && !exit_notified){
                /* Do not spin on an unsupported callback-aware wait. */
                vinet_log_event("BG_OWNER_EXIT_CB_WAIT_ERROR",wait_rc);
                exit_wait=false;
                sceKernelDelayThread(BG_COMMAND_PERIOD_US);
            }
        }else
#endif
        sceKernelDelayThread(BG_COMMAND_PERIOD_US);
    }
#ifdef VINET_UI_0620_RELEASE
    if(quick_pipe>=0)vqClosePipe(quick_pipe);
#endif
    report(&r,VINET_AUDIO_STOPPING,true);
    if(!vinet_audio_shutdown())ok=false;
#ifdef VINET_UI_0622_RELEASE
    else if(!vinet_radio_release_reserve())ok=false;
#endif
#ifdef VINET_OWNER_EXIT_PROBE
    if(exit_registered && !exit_notified){
        int cb_rc=sceKernelUnregisterProcessTerminationCallback((ScePID)exit_owner,exit_callback);
        vinet_log_event("BG_OWNER_EXIT_CB_UNREGISTER",cb_rc);
    }
    if(exit_callback>=0)vinet_log_event("BG_OWNER_EXIT_CB_DELETE",sceKernelDeleteCallback(exit_callback));
#endif
    report(&r,ok?VINET_AUDIO_STOPPED:VINET_AUDIO_ERROR,false);
    vinet_log_event("BG_SERVICE_EXIT",ok?0:-1);
    vinet_log_shutdown();
    sceKernelExitProcess(ok?0:1);return ok?0:1;
}
