#include "bg_probe_protocol.h"
#include "mock_vita.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#ifdef VINET_UI_0620_RELEASE
#include "quick_runtime.h"
#endif
int bg_service_main(void);
static uint64_t now=1000000;
static BgRequest req;
static VinetAudioState state;
static int scenario,phase,plays,stops,inits,shuts,exits;
static unsigned reserve_releases;
bool vinet_radio_release_reserve(void){++reserve_releases;return true;}
static bool gone_logged,deadline_logged,unverified_logged;
static unsigned past_lease_count;
static unsigned blocks,status_writes,request_reads;
static BgStatus last;
#ifdef VINET_UI_0620_RELEASE
static VqUpdate update;
static VqCommand queued;
static int pipe_closes, sent;
#ifdef VINET_UI_0621_RELEASE
static unsigned name_lookups;
#endif
static uint64_t stopped_at;
static char lasturl[VQ_URL_CAP];
SceUID vqOpenPipe(const char* name){assert(!strcmp(name,VQ_PIPE));assert(scenario==15||scenario==16);return (scenario==15
#ifdef VINET_UI_0621_RELEASE
    ||scenario==16
#endif
    )?78:-1;}
int vqClosePipe(SceUID id){assert(id==78);++pipe_closes;return 0;}
int sceKernelTryReceiveMsgPipe(SceUID id,void *buf,SceSize n,int mode,void *unused){
    assert(id==78&&n==sizeof(queued)&&mode==1&&!unused);
    if(!queued.action)return -1;
    memcpy(buf,&queued,n);queued.action=0;sent++;return 0;
}
static void queue_press(unsigned action){assert(!queued.action);queued=(VqCommand){req.token,now,req.owner,action};}
bool vq_read_current(uint32_t owner,const char *url,VqStation *station,uint32_t *group){assert(owner==42);
#ifdef VINET_UI_0621_RELEASE
    name_lookups++;
    if(scenario==16&&name_lookups==1)return false; /* UI queue not ready on first heartbeat */
#endif
    memset(station,0,sizeof(*station));strcpy(station->url,url);strcpy(station->name,!strcmp(url,"https://example.test/next")?"Next":"Selected");*group=0;return true;}
bool vq_read_neighbor(uint32_t owner,const char *url,uint32_t action,VqStation *station,uint32_t *group){
    if(action==VQ_NEXT&&!strcmp(url,"http://example.test/selected"))return vq_read_current(owner,"https://example.test/next",station,group);
    if(action==VQ_PREVIOUS&&!strcmp(url,"https://example.test/next"))return vq_read_current(owner,"http://example.test/selected",station,group);
    return false;
}
#endif
int64_t sceKernelGetSystemTimeWide(void){return now;}
#ifdef VINET_POWER_PROBE
static bool gap_injected,gap_logged;
uint64_t sceKernelGetProcessTimeWide(void){return now;}
#endif
SceUID sceKernelGetProcessId(void){return 123;}
void sceKernelExitProcess(int rc){assert(rc==(scenario==6?1:0));++exits;}
int sceKernelDelayThread(unsigned us){
#ifdef VINET_POWER_PROBE
    if(scenario==0&&!gap_injected){gap_injected=true;now+=2000000;}
#endif
    now+=us;assert(now<BG_IDLE_US+BG_DURATION_US*4+5000000);
    if(state==VINET_AUDIO_PLAYING)blocks++;
    return 0;
}
#ifdef VINET_OWNER_EXIT_PROBE
static SceKernelCallbackFunction exit_cb;
static bool callback_delivered,wrong_delivered,owner_exit,callback_logged;
static int registers,unregisters,deletes;
int sceKernelCreateCallback(const char *name,unsigned attr,SceKernelCallbackFunction cb,void *arg){assert(!strcmp(name,"vinet_owner_exit")&&attr==0&&!arg);exit_cb=cb;return 99;}
int sceKernelRegisterProcessTerminationCallback(ScePID pid,SceUID cb){assert(pid==42&&cb==99);registers++;return scenario==14?-1:0;}
int sceKernelUnregisterProcessTerminationCallback(ScePID pid,SceUID cb){assert(pid==42&&cb==99);unregisters++;return 0;}
int sceKernelDeleteCallback(SceUID cb){assert(cb==99);deletes++;return 0;}
int sceKernelDelayThreadCB(unsigned us){
    assert(scenario!=14);int rc=sceKernelDelayThread(us);
    if(scenario==13&&state==VINET_AUDIO_PLAYING){
        if(!wrong_delivered){exit_cb(99,1,43,NULL);wrong_delivered=true;}
        else if(!callback_delivered){assert(!owner_exit);exit_cb(99,1,42,NULL);callback_delivered=true;}
    }return rc;
}
void vinet_audio_owner_terminated(void){owner_exit=true;}
#endif
int sceAppMgrGetIdByName(SceUID *pid,const char *name){
    assert(!strcmp(name,"VINET0004"));
    if(scenario==2||scenario==8)return (int)0x80802001u; /* inaccessible, not proof of death */
    if(((scenario==1||scenario==14) && now>2200000)||(scenario==9 && now>BG_DURATION_US+60000000ull))return (int)0x80802012u;
    *pid=42;return 0;
}
bool vinet_log_init(void){return true;}
#ifdef VINET_UI_066_RELEASE
static bool log_mode_received;
bool vinet_log_init_mode(bool enabled){log_mode_received=enabled;return true;}
#endif
bool vinet_log_shutdown(void){return true;}
bool vinet_log_flush(void){return true;}
bool vinet_log_event(const char*n,int r){
#ifdef VINET_POWER_PROBE
    if(!strcmp(n,"BG_SERVICE_WALL_GAP_MS")){assert(scenario==0&&r>=2000);gap_logged=true;}
#endif
#ifdef VINET_OWNER_EXIT_PROBE
    if(!strcmp(n,"BG_OWNER_EXIT_CB_RECEIVED")){assert(r==42);callback_logged=true;}
#endif
    (void)r;if(!strcmp(n,"BG_OWNER_GONE"))gone_logged=true;
    if(!strcmp(n,"BG_DEADLINE"))deadline_logged=true;
    if(!strcmp(n,"BG_UNVERIFIED_OWNER_LEASE"))unverified_logged=true;
    if(!strcmp(n,"BG_RADIO_PAST_LEASE"))past_lease_count++;
    return true;
}
bool bg_read(const char *path,void *p,unsigned n){assert(!strcmp(path,BG_REQUEST)&&n==sizeof(req));request_reads++;memcpy(p,&req,n);return true;}
bool bg_write(const char *path,const void *p,unsigned n){
#ifdef VINET_UI_0620_RELEASE
    if(!strcmp(path,VQ_UPDATE)){assert(scenario==15&&n==sizeof(update));memcpy(&update,p,n);assert(update.token==req.token&&update.owner==req.owner&&update.magic==VQ_MAGIC);return true;}
#endif
    assert(!strcmp(path,BG_STATUS)&&n==sizeof(last));status_writes++;memcpy(&last,p,n);
#ifdef VINET_UI_0615_RELEASE
    assert(last.buffer_oom==(unsigned)(scenario==4&&last.state==VINET_AUDIO_ERROR&&req.source==VINET_SOURCE_RADIO));
#endif
    if(!last.resident)return true;
#ifdef VINET_UI_0621_RELEASE
    if(scenario!=15&&scenario!=16)assert(!last.quick_display.magic&&!last.quick_display.station[0]);
    if(scenario==16){
        if(!last.quick_display.magic)return true;
        assert(last.quick_display.magic==VQ_DISPLAY_MAGIC);
        if(phase==0&&last.state==VINET_AUDIO_PLAYING&&last.quick_display.station[0]){
            assert(!strcmp(last.quick_display.station,"Selected")&&last.quick_display.language==VQ_LANG_RU);
            req.token++;strcpy(req.url,"https://example.test/next");req.action=1;req.expires=now+BG_DURATION_US;phase++;
        }else if(phase==1&&last.token==req.token&&last.state==VINET_AUDIO_PLAYING){
            assert(!strcmp(last.quick_display.station,"Next")&&last.quick_display.language==VQ_LANG_EN);
            req.action=0;req.expires=now+BG_DURATION_US;phase++;
        }else if(phase==2&&last.state==VINET_AUDIO_STOPPED){
            assert(!strcmp(last.quick_display.station,"Next"));req.action=2;phase++;
        }
        return true;
    }
#endif
    if(last.state==VINET_AUDIO_PLAYING && req.source==VINET_SOURCE_RADIO){
        assert(last.info.codec==VINET_CODEC_MP3&&!strcmp(last.info.title,"Artist - Song"));
    }else assert(!last.info.codec&&!last.info.title[0]);
#ifdef VINET_UI_0620_RELEASE
    if(scenario==15){
        assert(last.reserved&0x80000000u);
#ifdef VINET_UI_0621_RELEASE
        if(last.state==VINET_AUDIO_PLAYING){
            assert(last.quick_display.magic==VQ_DISPLAY_MAGIC);
            assert(!strcmp(last.quick_display.station,plays==2?"Next":"Selected"));
        }
#endif
        if(phase==0&&last.state==VINET_AUDIO_PLAYING){queue_press(VQ_NEXT);phase++;}
        else if(phase==1&&last.state==VINET_AUDIO_PLAYING&&plays==2){assert(!strcmp(lasturl,"https://example.test/next"));queue_press(VQ_PREVIOUS);phase++;}
        else if(phase==2&&last.state==VINET_AUDIO_PLAYING&&plays==3){assert(!strcmp(lasturl,"http://example.test/selected"));queue_press(VQ_TOGGLE);phase++;}
        else if(phase==3&&last.state==VINET_AUDIO_STOPPED){if(!stopped_at)stopped_at=now;if(now-stopped_at>BG_IDLE_US){queue_press(VQ_TOGGLE);phase++;}}
        else if(phase==4&&last.state==VINET_AUDIO_PLAYING&&plays==4){req.action=0;req.expires=now+BG_DURATION_US;phase++;}
        else if(phase==5&&last.state==VINET_AUDIO_STOPPED){queue_press(VQ_TOGGLE);phase++;}
        else if(phase==6&&last.state==VINET_AUDIO_PLAYING&&plays==5){req.action=0;req.expires=now+BG_DURATION_US;phase++;}
        else if(phase==7&&last.state==VINET_AUDIO_STOPPED){req.action=2;phase++;}
        return true;
    }
#endif
    if(scenario==0){
        if(phase==0 && last.state==VINET_AUDIO_PLAYING){req.action=0;phase++;}
        else if(phase==1 && last.state==VINET_AUDIO_STOPPED){req.token++;req.action=1;req.source=VINET_SOURCE_LOCAL_AAC;req.url[0]=0;req.expires=now+BG_DURATION_US;phase++;}
        else if(phase==2 && last.state==VINET_AUDIO_PLAYING){req.action=0;phase++;}
        else if(phase==3 && last.state==VINET_AUDIO_STOPPED){req.action=2;phase++;}
    }else if(scenario==11||scenario==12){
        if(!phase && now>BG_START_TIMEOUT_US+10000000 && last.state==(scenario==11?VINET_AUDIO_PLAYING:VINET_AUDIO_RECONNECTING)){req.action=0;phase++;}
        else if(phase==1 && last.state==VINET_AUDIO_STOPPED){req.action=2;phase++;}
    }else if(scenario==7 || scenario==10){
        if(!phase && last.state==VINET_AUDIO_PLAYING && now>=req.expires+2*BG_DURATION_US){
            req.action=scenario==7?0:2;phase++;
        }else if(scenario==7 && phase==1 && last.state==VINET_AUDIO_STOPPED){req.action=2;phase++;}
    }else if(scenario==3 && last.state==VINET_AUDIO_STOPPED){req.action=2;phase++;}
    else if(scenario==4 || scenario==5){
        if(phase==0 && last.state==VINET_AUDIO_ERROR){
            phase++;
            if(scenario==4){req.token++;req.action=1;req.source=1;req.url[0]=0;req.expires=now+BG_DURATION_US;}
            else req.action=0;
        }else if(scenario==5 && phase==1 && last.state==VINET_AUDIO_STOPPED){
            req.token++;req.action=1;req.source=1;req.url[0]=0;req.expires=now+BG_DURATION_US;phase++;
        }else if(phase==(scenario==4?1:2) && last.state==VINET_AUDIO_PLAYING){
            req.action=0;phase++;
        }else if(phase==(scenario==4?2:3) && last.state==VINET_AUDIO_STOPPED){
            req.action=2;phase++;
        }
    }
    return true;
}
bool vinet_radio_stream_info(VinetStreamInfo *out){*out=(VinetStreamInfo){.codec=VINET_CODEC_MP3,.sample_rate=44100,.bitrate_kbps=128,.channels=2,.title="Artist - Song"};return true;}
#ifdef VINET_UI_063_RELEASE
#include "settings.h"
#include "store.h"
static unsigned policies,urls;
int vinet_store_read(const char *p,char *data,size_t cap,bool *recovered){
    (void)recovered;assert(!strcmp(p,VINET_SETTINGS_PATH));
    const char *config="[general]\nconfig_version=1\n[network]\ncompressed_buffer_kib=512\nreconnect_attempts=3\n";
    #ifdef VINET_UI_0621_RELEASE
    if(scenario==16)config=plays==0?"[general]\nconfig_version=1\nlanguage=ru\n[network]\ncompressed_buffer_kib=512\nreconnect_attempts=3\n":"[general]\nconfig_version=1\nlanguage=en\n[network]\ncompressed_buffer_kib=512\nreconnect_attempts=3\n";
#endif
    assert(cap>strlen(config));strcpy(data,config);return (int)strlen(config);
}
#ifdef VINET_UI_0615_RELEASE
bool vinet_radio_buffer_oom(void){return scenario==4;}
bool vinet_radio_set_stream_policy(unsigned kb,int retries,unsigned seconds){assert(kb==req.buffer_kib&&retries==3&&seconds==10);++policies;return true;}
#endif
bool vinet_radio_set_policy(unsigned kb,int retries){assert(kb==512&&retries==3);++policies;return true;}
#endif
bool vinet_radio_set_url(const char *url){
#ifdef VINET_UI_0620_RELEASE
    if(scenario==15)strcpy(lasturl,url);else
#endif
    assert(!strcmp(url,req.url));
#ifdef VINET_UI_063_RELEASE
    assert(policies==++urls);
#endif
    return true;}
#ifdef VINET_MEM5_EXPERIMENT
static unsigned memory_probes;
void vinet_bg_memory_probe(void) { assert(inits==0 && ++memory_probes==1); }
#endif
bool vinet_audio_init(void){
#ifdef VINET_MEM5_EXPERIMENT
#ifdef VINET_UI_0617_RELEASE
    assert(memory_probes==(unsigned)(req.buffer_kib==1024));
#else
    assert(memory_probes==1);
#endif
#endif
    ++inits;state=VINET_AUDIO_STOPPED;return true;}
bool vinet_audio_play_source(unsigned source){assert(source==req.source);assert(state==VINET_AUDIO_STOPPED || state==VINET_AUDIO_ERROR);++plays;state=VINET_AUDIO_STARTING;return true;}
bool vinet_audio_stop(void){assert(state!=VINET_AUDIO_STOPPED);++stops;state=VINET_AUDIO_STOPPING;return true;}
bool vinet_audio_shutdown(void){shuts++;state=VINET_AUDIO_STOPPED;return true;}
bool vinet_audio_retryable(void){return scenario!=6;}
void vinet_audio_drain_log(void){if(state==VINET_AUDIO_STARTING)state=(scenario==11||scenario==12)?VINET_AUDIO_RECONNECTING:(scenario>=4&&scenario<=6&&plays==1)?VINET_AUDIO_ERROR:VINET_AUDIO_PLAYING;else if(state==VINET_AUDIO_RECONNECTING&&scenario==11&&now>BG_START_TIMEOUT_US+10000000)state=VINET_AUDIO_PLAYING;else if(state==VINET_AUDIO_STOPPING)state=VINET_AUDIO_STOPPED;}
VinetAudioState vinet_audio_state(void){return state;}
unsigned vinet_audio_blocks(void){return blocks;}
unsigned vinet_audio_content_blocks(void){return blocks;}
uint64_t vinet_radio_traffic_bytes(void){return 0;}
unsigned vinet_radio_network_kind(void){return VNET_WIFI;}
int main(int argc,char **argv){
    assert(argc==2);scenario=atoi(argv[1]);
    req=(BgRequest){.token=12,.expires=now+BG_DURATION_US,.magic=BG_MAGIC,.owner=42,.action=scenario==3?0:1};
#ifdef VINET_UI_066_RELEASE
    if(scenario%2==0)req.magic=BG_MAGIC_LOG;
    if(scenario==15)req.magic=BG_MAGIC_QUICK;
    if(scenario==16)req.magic=BG_MAGIC_LOG_QUICK;
#ifdef VINET_UI_0615_RELEASE
#ifdef VINET_UI_0617_RELEASE
    req.buffer_kib=(unsigned[]){128,256,512,1024}[scenario%4];
#else
    req.buffer_kib=2048;
#endif
    req.reconnect_seconds=10;
#endif
#endif
    if(scenario==2)req.source=VINET_SOURCE_TONE;
    else strcpy(req.url,"http://example.test/selected");
    assert(bg_valid_request(&req,now)==(scenario!=3));
    assert(!bg_valid_request(&req,req.expires));
#ifdef VINET_UI_0617_RELEASE
    BgRequest removed=req;removed.action=1;removed.buffer_kib=2048;assert(!bg_valid_request(&removed,now));
#endif
    assert(bg_service_main()==(scenario==6?1:0) && inits==1 && shuts==1 && exits==1 && !last.resident && last.state==(scenario==6?VINET_AUDIO_ERROR:VINET_AUDIO_STOPPED));
#ifdef VINET_UI_066_RELEASE
    assert(log_mode_received==(scenario%2==0));
#endif
#ifdef VINET_UI_0620_RELEASE
    if(scenario==15){assert(phase==8&&plays==5&&stops==5&&sent==5&&pipe_closes==1&&now-stopped_at>BG_IDLE_US);}
#ifdef VINET_UI_0621_RELEASE
    if(scenario==16){assert(phase==3&&plays==2&&stops==2&&pipe_closes==1&&name_lookups==3);}
#endif
#endif
    if(scenario==0){assert(phase==4&&plays==2&&stops==2);
#ifdef VINET_POWER_PROBE
        assert(gap_logged);
#endif
    }
    if(scenario==1){assert(gone_logged&&plays==1&&!deadline_logged&&now<10000000);}
    if(scenario==2){assert(!gone_logged&&deadline_logged&&plays==1&&stops==1);
        /* At 300 s play + 120 s idle, steady-state status I/O is ~1/s,
           request reads ~5/s; transition writes are additional. */
        assert(status_writes>400&&status_writes<440&&request_reads>2000&&request_reads<2200);}
    if(scenario==3){assert(phase==1&&plays==0&&stops==0);}
    if(scenario==4)assert(phase==3&&plays==2&&stops==1);
    if(scenario==5)assert(phase==4&&plays==2&&stops==2);
    if(scenario==6)assert(plays==1&&stops==0);
    if(scenario==7)assert(phase==2&&plays==1&&stops==1&&now>=3*BG_DURATION_US&&!gone_logged&&!deadline_logged&&!unverified_logged&&past_lease_count==1);
    if(scenario==8)assert(plays==1&&stops==1&&unverified_logged&&!deadline_logged&&!past_lease_count);
    if(scenario==9)assert(plays==1&&stops==0&&gone_logged&&!deadline_logged&&past_lease_count==1);
    if(scenario==10)assert(phase==1&&plays==1&&stops==0&&now>=3*BG_DURATION_US&&past_lease_count==1&&!deadline_logged);
    if(scenario==11||scenario==12)assert(phase==2&&plays==1&&stops==1&&!deadline_logged);
#ifdef VINET_OWNER_EXIT_PROBE
    assert(registers==1&&deletes==1);
    if(scenario==13)assert(callback_delivered&&wrong_delivered&&owner_exit&&callback_logged&&!gone_logged&&plays==1&&stops==0&&!unregisters&&now<3000000);
    else if(scenario==14)assert(!callback_delivered&&owner_exit&&gone_logged&&!callback_logged&&!unregisters&&now<10000000);
    else {assert(unregisters==1);assert(owner_exit==(scenario==1||scenario==9));}
#endif
    printf("PASS: BG service scenario %d (0=resident replay, 1=verified owner gone, 2=lease, 3=stop before launch, 4=clean error to tone, 5=clear error then tone, 6=unsafe error exit, 7=15 min radio then STOP, 8=unverified radio lease, 9=verified owner gone after lease, 10=15 min radio then close, 11=long retry then recover, 12=long retry then STOP)\n",scenario);
}
