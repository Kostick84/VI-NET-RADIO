#define VINET_BG_CLIENT 1
#include "bg_probe_protocol.h"
#include "mock_vita.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
#ifdef VINET_UI_0620_RELEASE
#include "quick_runtime.h"
static VqUpdate update;
#endif
static uint64_t now=1000000;
static BgRequest request;
static BgStatus reply;
static bool read_ok=true,write_ok=true;
static int mode0,mode1,first_rc,load_count,unload_count,thread_count;
static SceKernelThreadEntry entry;
static bool launched,finished;
static int result;
int64_t sceKernelGetSystemTimeWide(void){return (int64_t)now++;}
SceUID sceKernelGetProcessId(void){return 42;}
int sceSysmoduleLoadModule(int m){assert(m==0x34);++load_count;return 0;}
int sceSysmoduleUnloadModule(int m){assert(m==0x34);++unload_count;return 0;}
int sceBgAppUtilStartBgApp(int mode){if(mode==0){++mode0;return first_rc;}assert(mode==1);++mode1;return 0;}
SceUID sceKernelCreateThread(const char *n,SceKernelThreadEntry fn,int prio,SceSize stack,SceUInt attr,int affinity,const void *opt){
    (void)n;(void)prio;(void)stack;(void)attr;(void)affinity;(void)opt;
    assert(!entry);entry=fn;return ++thread_count;
}
int sceKernelStartThread(SceUID id,SceSize n,void *arg){(void)id;(void)n;(void)arg;launched=true;return 0;}
int sceKernelWaitThreadEnd(SceUID id,int *r,SceUInt *timeout){(void)id;assert(*timeout==1);if(!finished)return -1;*r=result;return 0;}
int sceKernelDeleteThread(SceUID id){(void)id;entry=NULL;launched=finished=false;return 0;}
static void complete_launch(void){assert(launched&&entry);result=entry(0,NULL);finished=true;}
#ifdef VINET_UI_066_RELEASE
bool vinet_log_session_enabled(void){return true;}
#endif
bool vinet_log_event(const char*n,int r){(void)n;(void)r;return true;}
bool bg_write(const char *path,const void*p,unsigned n){
    assert(!strcmp(path,BG_REQUEST)&&n==sizeof(request));if(!write_ok)return false;memcpy(&request,p,n);return true;
}
bool bg_read(const char *path,void*p,unsigned n){
    if(!read_ok)return false;
    if(!strcmp(path,BG_REQUEST)){if(n!=sizeof(request))return false;memcpy(p,&request,n);return request.token!=0;}
#ifdef VINET_UI_0620_RELEASE
    if(!strcmp(path,VQ_UPDATE)){assert(n==sizeof(update));memcpy(p,&update,n);return true;}
#endif
    assert(!strcmp(path,BG_STATUS)&&n==sizeof(reply));memcpy(p,&reply,n);return true;
}
static void step(uint64_t d){now+=d;vinet_audio_drain_log();}
static void answer(VinetAudioState s,unsigned blocks){reply=(BgStatus){.token=request.token,.updated=now,.magic=BG_MAGIC,.state=s,.blocks=blocks,.owner=42,.resident=1};}
int main(void){
    /* Startup cancellation of orphan mailbox, then block immediate relaunch. */
    request=(BgRequest){.token=1,.magic=BG_MAGIC,.owner=99,.action=1,.expires=now+BG_DURATION_US};
    assert(vinet_audio_init()&&load_count==1&&request.action==2);
    assert(!vinet_audio_play());step(1600000);
    first_rc=(int)0x80106501u;
#ifdef VINET_UI_0615_RELEASE
#ifdef VINET_UI_0617_RELEASE
    vinet_audio_buffer_policy(1024,10);
#else
    vinet_audio_buffer_policy(2048,10);
#endif
#endif
    assert(vinet_audio_play()&&launched&&mode0==0&&bg_valid_request(&request,now));
#ifdef VINET_UI_066_RELEASE
    assert(request.magic==BG_MAGIC_LOG);
#endif
#ifdef VINET_UI_0615_RELEASE
#ifdef VINET_UI_0617_RELEASE
    assert(request.buffer_kib==1024&&request.reconnect_seconds==10);
#else
    assert(request.buffer_kib==2048&&request.reconnect_seconds==10);
#endif
#endif
    assert(!vinet_audio_play() && request.source==0 && !vinet_audio_main_test());
    /* Scheduler has not returned the system launch call. UI polling and
       status acknowledgements must work independently. */
    answer(VINET_AUDIO_PLAYING,11);reply.token^=2;step(600000);
    assert(vinet_audio_state()==VINET_AUDIO_STARTING);
    answer(VINET_AUDIO_PLAYING,25);step(600000);
    assert(vinet_audio_state()==VINET_AUDIO_PLAYING&&vinet_audio_blocks()==25);
    assert(vinet_audio_stop()&&request.action==0&&vinet_audio_state()==VINET_AUDIO_STOPPING);
    answer(VINET_AUDIO_PLAYING,26);step(600000);assert(vinet_audio_state()==VINET_AUDIO_STOPPING);
    answer(VINET_AUDIO_STOPPED,26);step(600000);assert(vinet_audio_state()==VINET_AUDIO_STOPPED);
    assert(vinet_audio_play_profile(true)&&thread_count==1&&mode0==0&&request.source==1&&vinet_audio_main_test());
#ifdef VINET_UI_066_RELEASE
    assert(request.magic==BG_MAGIC_LOG); /* same session mode on replay */
#endif
    answer(VINET_AUDIO_PLAYING,40);step(600000);assert(vinet_audio_state()==VINET_AUDIO_PLAYING);
    complete_launch();step(600000);assert(mode0==1&&mode1==1&&!launched);
    assert(vinet_audio_stop());answer(VINET_AUDIO_STOPPED,41);step(600000);
    assert(vinet_audio_state()==VINET_AUDIO_STOPPED);
    assert(vinet_audio_play_source(VINET_SOURCE_LOCAL_MP3)&&request.source==2&&vinet_audio_source()==2&&!vinet_audio_main_test()&&thread_count==1);
    answer(VINET_AUDIO_PLAYING,1);step(600000);assert(vinet_audio_state()==VINET_AUDIO_PLAYING);
    assert(vinet_audio_stop());answer(VINET_AUDIO_STOPPED,2);step(600000);assert(vinet_audio_state()==VINET_AUDIO_STOPPED);
    assert(!vinet_audio_play_source(4));
    assert(vinet_audio_play_source(VINET_SOURCE_LOCAL_AAC)&&request.source==3);
    answer(VINET_AUDIO_PLAYING,1);step(600000);
    assert(vinet_audio_stop());answer(VINET_AUDIO_STOPPED,2);step(600000);
    const char *u1="http://example.test/one",*u2="https://example.test/two",*u3="https://example.test/three";
    assert(!vinet_audio_play_url("ftp://example.test/blocked"));
    assert(vinet_audio_play_url(u1)&&!strcmp(request.url,u1));
    answer(VINET_AUDIO_PLAYING,1);
    reply.service_pid=123;reply.traffic_bytes=1000000;reply.content_blocks=24;reply.network=VNET_WIFI;
    reply.info=(VinetStreamInfo){.codec=VINET_CODEC_MP3,.sample_rate=44100,.channels=2,.bitrate_kbps=128,.title="Artist - Song"};
    step(600000);
    assert(!strcmp(vinet_audio_stream_info()->title,"Artist - Song"));
    assert(vinet_audio_received_bytes()==1000000&&vinet_audio_played_seconds()==1&&vinet_audio_network_kind()==VNET_WIFI);
    step(600000);assert(vinet_audio_received_bytes()==1000000);
    uint64_t old_token=request.token;
    answer(VINET_AUDIO_RECONNECTING,1);step(600000);
    assert(vinet_audio_state()==VINET_AUDIO_RECONNECTING&&request.action==1);
    now+=BG_START_TIMEOUT_US+10000000;
    answer(VINET_AUDIO_RECONNECTING,1);step(600000);
    assert(vinet_audio_state()==VINET_AUDIO_RECONNECTING&&request.token==old_token);
    /* Active verified radio remains playing well past the stale-command
       admission deadline, with a fresh status (no UI-only lease). */
    now=request.expires+2*BG_DURATION_US;
    answer(VINET_AUDIO_PLAYING,10000);step(600000);
    assert(vinet_audio_state()==VINET_AUDIO_PLAYING&&request.action==1&&request.token==old_token);
    assert(vinet_audio_play_url(u1)&&request.token==old_token&&request.action==1);
    answer(VINET_AUDIO_RECONNECTING,1);step(600000);
    assert(vinet_audio_play_url(u2)&&request.action==0&&request.token==old_token);
    assert(vinet_audio_play_url(u3)&&!strcmp(request.url,u1));
    answer(VINET_AUDIO_PLAYING,2);step(600000);assert(request.token==old_token);
    answer(VINET_AUDIO_STOPPED,2);step(600000);
    assert(request.token!=old_token&&request.action==1&&!strcmp(request.url,u3)&&thread_count==1);
    assert(!vinet_audio_stream_info()->title[0]);
    answer(VINET_AUDIO_PLAYING,1);reply.token=old_token;strcpy(reply.info.title,"Stale title");step(600000);
    assert(vinet_audio_state()==VINET_AUDIO_STARTING&&!vinet_audio_stream_info()->title[0]);
    answer(VINET_AUDIO_PLAYING,1);step(600000);
#ifdef VINET_UI_0620_RELEASE
    /* Foreground resumes after fast external switch; adopt the same-token
       URL and transition even if the intermediate STOPPED was not seen. */
    update=(VqUpdate){.token=request.token,.magic=VQ_MAGIC,.owner=42,.epoch=1,.group=0};strcpy(update.station.url,u2);strcpy(update.station.name,"Two");
    answer(VINET_AUDIO_STARTING,0);reply.reserved=0x80000001u;step(600000);
    assert(vinet_audio_state()==VINET_AUDIO_STARTING&&!strcmp(vinet_audio_station_url(),u2));
    answer(VINET_AUDIO_PLAYING,1);reply.reserved=0x80000001u;step(600000);
    assert(vinet_audio_state()==VINET_AUDIO_PLAYING);assert(vinet_audio_quick_update()->epoch==1);
    assert(vinet_audio_play_url(u3)&&vinet_audio_stop());
#else
    assert(vinet_audio_play_url(u2)&&vinet_audio_stop());
#endif
    answer(VINET_AUDIO_STOPPED,1);step(600000);
    assert(request.action==0&&vinet_audio_state()==VINET_AUDIO_STOPPED);
    /* Regression: natural service deadline replies STOPPING. The system
       clock advances during set(), making stop_at later than the initial
       poll timestamp. Must not underflow and falsely time out. */
    assert(vinet_audio_play_profile(true)&&thread_count==1);
    answer(VINET_AUDIO_PLAYING,1);step(600000);
    now=request.expires+100000;
    answer(VINET_AUDIO_STOPPING,14000);step(600000);
    assert(vinet_audio_state()==VINET_AUDIO_STOPPING&&request.action==1);
    answer(VINET_AUDIO_STOPPED,14000);step(600000);
    assert(vinet_audio_state()==VINET_AUDIO_STOPPED);
    /* A clean source error leaves a resident service available; no
       sceBgAppUtilStartBgApp call for the tone, even after an ERROR. */
    assert(vinet_audio_play()&&thread_count==1);
    answer(VINET_AUDIO_ERROR,0);step(600000);
    assert(vinet_audio_state()==VINET_AUDIO_ERROR);
    assert(vinet_audio_play_profile(true)&&request.source==1&&thread_count==1);
    answer(VINET_AUDIO_PLAYING,1);step(600000);
    assert(vinet_audio_state()==VINET_AUDIO_PLAYING);
    assert(vinet_audio_stop());answer(VINET_AUDIO_STOPPED,1);step(600000);
    assert(vinet_audio_play());answer(VINET_AUDIO_ERROR,0);step(600000);
    assert(vinet_audio_stop()&&request.action==0);
    answer(VINET_AUDIO_STOPPED,0);step(600000);
    assert(vinet_audio_state()==VINET_AUDIO_STOPPED);
    /* Missing fresh heartbeat while playing is not proof of process death.
       Cancel; no duplicate launch or replay while status is unresolved. */
    assert(vinet_audio_play()&&thread_count==1);
    answer(VINET_AUDIO_PLAYING,1);step(600000);
    assert(vinet_audio_state()==VINET_AUDIO_PLAYING);
    read_ok=false;step(BG_STATUS_LOST_US+1000000ull);
    assert(vinet_audio_state()==VINET_AUDIO_ERROR&&request.action==0);
    assert(!vinet_audio_play()&&thread_count==1);
    now=request.expires+BG_DURATION_US;
    assert(!vinet_audio_play()&&thread_count==1);
    read_ok=true;answer(VINET_AUDIO_PLAYING,2);step(600000);
    assert(!vinet_audio_play()); /* late PLAYING cannot clear stale fault */
    answer(VINET_AUDIO_STOPPED,2);step(600000);
    assert(vinet_audio_state()==VINET_AUDIO_STOPPED);
    /* Resident process exits and no immediate duplicate system call. */
    answer(VINET_AUDIO_STOPPED,41);reply.resident=0;step(600000);
    assert(!vinet_audio_play());step(1600000);
    first_rc=0;
    assert(vinet_audio_play()&&thread_count==2);
    read_ok=false;step(BG_START_TIMEOUT_US+1000000ull);
    assert(vinet_audio_state()==VINET_AUDIO_ERROR&&request.action==0);
    assert(!vinet_audio_play()); /* Pending system call, never duplicate. */
    assert(vinet_audio_shutdown()&&request.action==2&&unload_count==0);
    puts("PASS: delayed/blocked launch, nonblocking polling, resident replay while launch pending, stop ack, stale token, continuous radio past admission lease, diagnostic natural deadline without false timeout, stale service cancellation, orphan cancellation, cooldown, timeout, clean error recovery without launch, clear error and safe shutdown.");
}
