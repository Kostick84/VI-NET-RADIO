#include "radio_mp3.h"
#include "mock_vita.h"
#include <psp2/sysmodule.h>
#include <psp2/net/http.h>
#include <psp2/net/net.h>
#include <psp2/net/netctl.h>
#include <psp2/kernel/sysmem.h>
#include <psp2/kernel/error.h>
#include <psp2/appmgr.h>
#include "mp3_decoder.h"
#include "aac_decoder.h"
#include <psp2/libssl.h>
#include <psp2/io/fcntl.h>
#include <assert.h>
#include <stdio.h>
#include <string.h>
/* Deterministic host network/thread mock. A short real MP3 fixture can
   also exercise the production software decoder and PCM queue end-to-end.
   Native networking and ARM ABI are not emulated. */
static SceKernelThreadEntry worker;
static int scenario,worker_result,send_calls,retry_calls,cleanup_event;
static unsigned timeouts_remaining,retry_delay_calls,cancel_at_delay,cancelled_events,route_events;
static bool in_worker,cancel_during_retry,route_switch,reset_fixture_on_retry;
#ifdef VINET_UI_068_RELEASE
static unsigned route_init_failures,route_init_retries,media_restarts,media_stalls,remove_corruption_at_retry,stall_after;
static uint64_t mock_now=1000000;
#endif
#ifndef VINET_TEST_REAL_DECODER
static int decoder_calls,decoder_resets;
#endif
static uint8_t fixture[32768];
static unsigned fixture_pos,fixture_size;
static bool icy_fixture;
static int local_open,local_seeks;
static const char *expected_url=VINET_RADIO_DEFAULT_URL;
static bool sslmod,httpsmod,ssl,verify,ssl_error;
#ifndef VINET_TEST_REAL_AAC
static bool aac_open;
static unsigned aac_frames;
#endif
static bool fallback,netmod,httpmod,allocated,net,ctl,http,tmpl,conn,req;
static char pool[1024*1024];
static int16_t pcm_extra[VINET_RADIO_BASE_FRAMES*6];
static bool pcm_allocated,pcm_deny,pcm_map_fail;
static unsigned pcm_allocs,pcm_frees,pcm_extra_bytes;
static unsigned pool_limit=sizeof(pool),pool_attempts,alloc_bytes,last_init_bytes;
static int pool_error=(int)SCE_KERNEL_ERROR_NO_FREE_PHYSICAL_PAGE;
static int reported_free=-1;
#ifdef VINET_TEST_MODERN_OOM
#include "https_transport.h"
static unsigned char compressed_storage[2048u*1024u];
static unsigned compressed_expected,compressed_allocs,compressed_frees;
static bool compressed_allocated,compressed_deny,compressed_map_fail,transport_live,transport_attached;
struct VinetHttps { int unused; };
static VinetHttps transport;
VinetHttps *vinet_transport_open_segment_profile(const char *url,const atomic_bool *cancel,void (*event)(const char *,int),const char **headers,unsigned *len,bool *retryable,unsigned round,unsigned profile,unsigned stage){
    (void)url;(void)cancel;(void)event;(void)round;(void)profile;(void)stage;
    assert(net&&ctl&&!transport_live);transport_live=true;transport_attached=false;
    *headers="Content-Type: audio/mpeg\r\n";*len=(unsigned)strlen(*headers);*retryable=false;return &transport;
}
bool vinet_transport_attach_buffer(VinetHttps *s,void *memory,size_t bytes){
    assert(s==&transport&&transport_live&&compressed_allocated&&memory==compressed_storage&&bytes==compressed_expected);
    transport_attached=true;return true;
}
void vinet_transport_stream_prefill(VinetHttps *s){assert(s==&transport&&transport_attached);}
unsigned vinet_transport_buffered(const VinetHttps *s){assert(s==&transport);return 0;}
uint64_t vinet_transport_received(const VinetHttps *s){assert(s==&transport);return 0;}
void vinet_transport_pump(VinetHttps *s){assert(s==&transport);}
#ifdef VINET_UI_0619_RELEASE
void vinet_transport_enable_fast(VinetHttps *s){assert(s==&transport);}
bool vinet_transport_fast_used(const VinetHttps *s){(void)s;return false;}
bool vinet_transport_take_reconnected(VinetHttps *s,const char **h,unsigned *n){(void)s;(void)h;(void)n;return false;}
#endif
unsigned vinet_transport_early_stall_profile(const VinetHttps *s){(void)s;return 0;}
int vinet_https_read(VinetHttps *s,void *p,unsigned n){(void)p;(void)n;assert(s==&transport&&transport_attached);return -1;}
void vinet_https_close(VinetHttps *s){if(s){assert(s==&transport&&transport_live);transport_live=false;}}
#endif
int sceAppMgrGetBudgetInfo(SceAppMgrBudgetInfo *b){
    assert(b->size==sizeof(*b));
    if(reported_free<0)return -1;
    b->total_user_rw_mem=4*1024*1024;
    unsigned used=alloc_bytes+(pcm_allocated?pcm_extra_bytes:0);
#if defined(VINET_UI_0622_RELEASE) && defined(VINET_TEST_MODERN_OOM)
    if(compressed_allocated)used+=compressed_expected;
#endif
    b->free_user_rw=(unsigned)reported_free>=used?(unsigned)reported_free-used:0;
    return 0;
}
static void sink(const char *name,int code){
    if(!strcmp(name,"RADIO_DNS_RETRY_DEFAULT"))fallback=true;
    if(!strcmp(name,"RADIO_CLEANUP_OK"))cleanup_event=code;
    if(!strcmp(name,"RADIO_ROUTE_PROBE"))route_events++;
    if(!strcmp(name,"RADIO_HTTP_RETRY_CANCELLED"))cancelled_events++;
#ifdef VINET_UI_068_RELEASE
    if(!strcmp(name,"RADIO_ROUTE_INIT_RETRY"))route_init_retries++;
    if(!strcmp(name,"RADIO_MEDIA_RESTART"))media_restarts++;
    if(!strcmp(name,"RADIO_MEDIA_STALL_RESTART"))media_stalls++;
#endif
}
SceUID sceKernelCreateThread(const char*n,SceKernelThreadEntry e,int p,SceSize s,SceUInt a,int c,const void*o){
    (void)n;(void)p;(void)s;(void)a;(void)c;(void)o;assert(!worker);worker=e;return 1;
}
int sceKernelStartThread(SceUID id,SceSize s,void *v){assert(id==1);in_worker=true;worker_result=worker(s,v);in_worker=false;return 0;}
int sceKernelWaitThreadEnd(SceUID id,int *r,SceUInt *t){assert(id==1&&*t==VINET_RADIO_JOIN_US);if(in_worker)return -1;*r=worker_result;return 0;}
int sceKernelDeleteThread(SceUID id){assert(id==1);worker=NULL;return 0;}
int sceKernelDelayThread(unsigned n){
    if(n==50000){
        retry_delay_calls++;
        assert(!vinet_radio_failed()&&!netmod&&!httpmod&&!allocated&&!req);
        assert(vinet_radio_reconnecting());
        if(reset_fixture_on_retry&&(retry_delay_calls-1)%140==0)fixture_pos=0;
#ifdef VINET_UI_068_RELEASE
        if(remove_corruption_at_retry&&retry_delay_calls==remove_corruption_at_retry){assert(fixture_size>16);fixture_size-=16;remove_corruption_at_retry=0;}
#endif
        if(cancel_at_delay&&retry_delay_calls>=cancel_at_delay){cancel_at_delay=0;bool had_pcm=pcm_allocated;assert(!vinet_radio_end());assert(pcm_allocated==had_pcm);}
        if(cancel_during_retry){cancel_during_retry=false;assert(!vinet_radio_end());}
    }
    if(scenario==5||scenario==8){int16_t pcm[512];assert(vinet_radio_take(pcm,256));}return 0;}
int64_t sceKernelGetSystemTimeWide(void){
#ifdef VINET_UI_068_RELEASE
    return (int64_t)mock_now;
#else
    return 1000000;
#endif
}
int sceIoOpen(const char*p,int f,int m){(void)f;(void)m;if(scenario==5||scenario==8){assert(!strcmp(p,scenario==8?VINET_RADIO_LOCAL_AAC:VINET_RADIO_LOCAL_MP3)&&!local_open);local_open=1;return 6;}return -1;}
SceSSize sceIoRead(SceUID d,void*p,SceSize n){assert(d==6&&local_open);unsigned left=fixture_size-fixture_pos;if(n>73)n=73;if(n>left)n=left;memcpy(p,fixture+fixture_pos,n);fixture_pos+=n;return n;}
int sceIoClose(SceUID d){assert(d==6&&local_open);local_open=0;return 0;}
int64_t sceIoLseek(SceUID d,int64_t offset,int whence){assert(d==6&&local_open&&!offset&&whence==SCE_SEEK_SET);if(++local_seeks==2)return -1;fixture_pos=0;return 0;}
int sceSysmoduleLoadModule(int m){if(m==SCE_SYSMODULE_NET){assert(!netmod);netmod=true;}else if(m==SCE_SYSMODULE_SSL){assert(httpmod);sslmod=true;}else if(m==SCE_SYSMODULE_HTTPS){assert(sslmod);httpsmod=true;}else{assert(m==SCE_SYSMODULE_HTTP&&netmod);httpmod=true;}return 0;}
int sceSysmoduleUnloadModule(int m){
    if(m==SCE_SYSMODULE_HTTPS){assert(httpsmod&&!ssl&&!http&&!net);httpsmod=false;}
    else if(m==SCE_SYSMODULE_SSL){assert(sslmod&&!httpsmod&&!ssl&&!net);sslmod=false;}
    else if(m==SCE_SYSMODULE_HTTP){assert(httpmod&&!http&&!net&&!sslmod);httpmod=false;}
    else{assert(m==SCE_SYSMODULE_NET&&netmod&&!httpmod&&!net);netmod=false;}return 0;
}
SceUID sceKernelAllocMemBlock(const char*n,int t,unsigned b,const void*o){(void)t;(void)o;
    if(!strcmp(n,"vinet_pcm_extra")){assert(!pcm_allocated&&(b==128*1024||b==sizeof(pcm_extra))&&!netmod);pcm_allocs++;if(pcm_deny)return pool_error;pcm_allocated=true;pcm_extra_bytes=b;return 9;}
#ifdef VINET_TEST_MODERN_OOM
    if(!strcmp(n,"vinet_compressed")){assert(!net&&!ctl&&!transport_live&&!pcm_allocated&&!compressed_allocated&&b==compressed_expected);compressed_allocs++;
        if(compressed_deny)return pool_error;
        compressed_allocated=true;return 10;
    }
#endif
    assert(!strcmp(n,"vinet_net")&&b<=sizeof(pool)&&b>=128*1024&&!allocated);pool_attempts++;
    if(b>pool_limit)return pool_error;
    alloc_bytes=b;allocated=true;return 2;}
int sceKernelGetMemBlockBase(SceUID m,void**p){
#ifdef VINET_TEST_MODERN_OOM
    if(m==10){assert(compressed_allocated);if(compressed_map_fail)return -1;*p=compressed_storage;return 0;}
#endif
    if(m==9){assert(pcm_allocated);if(pcm_map_fail)return -1;*p=pcm_extra;return 0;}assert(m==2&&allocated);*p=pool;return 0;}
int sceKernelFreeMemBlock(SceUID m){
#ifdef VINET_TEST_MODERN_OOM
    if(m==10){assert(compressed_allocated&&!transport_live);compressed_allocated=false;compressed_frees++;return 0;}
#endif
    if(m==9){assert(pcm_allocated&&!in_worker);pcm_allocated=false;pcm_frees++;return 0;}assert(m==2&&allocated&&!net);allocated=false;alloc_bytes=0;return 0;}
int sceNetInit(SceNetInitParam *p){assert(p->memory==pool&&allocated&&netmod&&(unsigned)p->size==alloc_bytes);last_init_bytes=p->size;
#ifdef VINET_UI_068_RELEASE
    if(route_init_failures){route_init_failures--;return (int)0x80410132u;}
#endif
    net=true;return 0;}
int sceNetTerm(void){assert(net&&!ctl&&!http);net=false;return 0;}
int sceNetCtlInit(void){assert(net);ctl=true;return 0;}
void sceNetCtlTerm(void){assert(ctl&&!http);ctl=false;}
int sceNetCtlInetGetInfo(int code,SceNetCtlInfo *info){assert(ctl);if(code==SCE_NETCTL_INFO_GET_SSID){strcpy(info->ssid,"fixture");return 0;}assert(code==SCE_NETCTL_INFO_GET_DEVICE);info->device=0;return 0;}
int sceNetCtlInetGetState(int *s){assert(ctl);*s=route_switch&&!send_calls?0:SCE_NETCTL_STATE_CONNECTED;return 0;}
int sceSslInit(unsigned n){assert(n==512*1024&&sslmod&&httpsmod&&net&&ctl&&!ssl);ssl=true;return 0;}
int sceSslTerm(void){assert(ssl&&!http);ssl=false;return 0;}
int sceHttpsEnableOption(unsigned flags){assert(ssl&&http&&flags==61);verify=true;return 0;}
int sceHttpsGetSslError(int id,int *err,unsigned *detail){assert(id==5&&req&&verify&&scenario==6);*err=7;*detail=32;ssl_error=true;return 0;}
int sceHttpInit(unsigned n){assert(n==128*1024&&net&&ctl&&httpmod);http=true;return 0;}
int sceHttpTerm(void){assert(http&&!tmpl&&!conn&&!req);http=false;return 0;}
int sceHttpCreateTemplate(const char*u,int v,int a){assert(http&&u&&v==SCE_HTTP_VERSION_1_1&&!a);tmpl=true;return 3;}
#define TIMEOUT_FN(fn) int fn(int id,unsigned ms){assert(id==3&&tmpl&&ms);return 0;}
TIMEOUT_FN(sceHttpSetResolveTimeOut)
int sceHttpSetConnectTimeOut(int id,unsigned us){assert(id==3&&tmpl&&us==10000000);return 0;}
int sceHttpSetSendTimeOut(int id,unsigned us){assert(id==3&&tmpl&&us==6000000);return 0;}
int sceHttpSetRecvTimeOut(int id,unsigned us){assert(id==3&&tmpl&&us==10000000);return 0;}
TIMEOUT_FN(sceHttpSetResponseHeaderMaxSize)
int sceHttpSetResolveRetry(int id,int r){assert(id==3&&tmpl&&r==1);retry_calls++;return scenario==1?(int)SCE_HTTP_ERROR_INVALID_VALUE:scenario==2?-2:0;}
int sceHttpSetAutoRedirect(int id,int v){assert(id==3&&tmpl&&v==0);return 0;}
int sceHttpCreateConnectionWithURL(int id,const char*u,int k){assert(id==3&&tmpl&&!k&&!strcmp(u,expected_url));conn=true;return 4;}
int sceHttpCreateRequestWithURL(int id,int m,const char*u,unsigned long long n){assert(id==4&&conn&&m==SCE_HTTP_METHOD_GET&&!n&&!strcmp(u,expected_url));req=true;return 5;}
int sceHttpAddRequestHeader(int id,const char*k,const char*v,unsigned m){assert(id==5&&req&&!strcmp(k,"Icy-MetaData")&&!strcmp(v,"1")&&m==SCE_HTTP_HEADER_OVERWRITE);return 0;}
int sceHttpSendRequest(int id,const void*p,unsigned n){assert(id==5&&req&&!p&&!n);send_calls++;if(timeouts_remaining){timeouts_remaining--;return (int)SCE_HTTP_ERROR_TIMEOUT;}if(scenario==6)assert(ssl&&verify);else if(scenario==7)assert(!ssl&&!verify);return scenario==4||scenario==7?0:-3;}
int sceHttpGetStatusCode(int id,int*s){assert(id==5&&(scenario==4||scenario==7));*s=200;return 0;}
int sceHttpGetAllResponseHeaders(int id,char**s,unsigned*n){
    static char headers[]="Content-Type: audio/mpeg\r\n";
    static char aac_headers[]="Content-Type: audio/aacp; charset=binary\r\n";
    static char icy_mp3[]="Content-Type: audio/mpeg\r\nicy-metaint: 113\r\n";
    static char icy_aac[]="Content-Type: audio/aacp\r\nicy-metaint: 113\r\n";
    assert(id==5&&(scenario==4||scenario==7));
    if(icy_fixture){*s=scenario==7?icy_aac:icy_mp3;*n=(unsigned)strlen(*s)+1;return 0;}
    *s=scenario==7?aac_headers:headers;*n=scenario==7?sizeof(aac_headers):sizeof(headers);return 0;
}
int sceHttpReadData(int id,void*p,unsigned n){
    assert(id==5&&(scenario==4||scenario==7));
    unsigned left=fixture_size-fixture_pos;
    if(n>73)n=73;
    if(n>left)n=left;
    memcpy(p,fixture+fixture_pos,n);fixture_pos+=n;
#ifdef VINET_UI_068_RELEASE
    if(stall_after&&fixture_pos>=stall_after){mock_now+=21000000ull;stall_after=0;}
#endif
    return (int)n;
}
int sceHttpDeleteRequest(int id){assert(id==5&&req);if(scenario==3)return -4;req=false;return 0;}
int sceHttpDeleteConnection(int id){assert(id==4&&conn&&!req);conn=false;return 0;}
int sceHttpDeleteTemplate(int id){assert(id==3&&tmpl&&!conn&&!req);tmpl=false;return 0;}
#ifndef VINET_TEST_REAL_AAC
bool vinet_aac_open(const VinetAdts *f,void (*event)(const char*,int)){assert((scenario==7||scenario==8)&&f->rate==22050&&f->channels==1&&!aac_open);(void)event;aac_open=true;return true;}
int vinet_aac_frame(const uint8_t *p,size_t n,const VinetAdts *h,int16_t *dst,size_t cap,VinetAacOutput *output){
    assert(aac_open&&p[0]==255&&n>=h->bytes&&h->bytes==20&&h->rate==22050&&h->channels==1&&cap>=4096);
    for(unsigned i=0;i<4096;i++)dst[i]=900;
    *output=(VinetAacOutput){44100,2};aac_frames++;return 2048;
}
bool vinet_aac_close(void){aac_open=false;return true;}
#endif
#ifndef VINET_TEST_REAL_DECODER
void vinet_mp3_decoder_reset(void){assert(scenario==4);decoder_resets++;}
int vinet_mp3_decoder_frame(const uint8_t *input,size_t available,
                           const VinetMp3Header *h,int16_t *dst,size_t capacity)
{
    assert(scenario==4&&input[0]==0xff&&available>=417&&h->bytes==417&&
           h->rate==44100&&h->channels==2&&capacity==2304);
    decoder_calls++;
    if(decoder_calls==1)return 0; /* bit reservoir warmup */
    for(unsigned i=0;i<2304;i++)dst[i]=(int16_t)(i%100);
    return 1152;
}
#endif
#ifdef VINET_TEST_REAL_AAC
static void load_icy_fixture(const char *path){
    uint8_t audio[16384];FILE *f=fopen(path,"rb");assert(f);
    unsigned n=(unsigned)fread(audio,1,sizeof(audio),f);assert(feof(f));fclose(f);
    fixture_size=fixture_pos=0;unsigned interval=0;
    for(unsigned pos=0;pos<n;){
        unsigned amount=n-pos>113?113:n-pos;
        assert(fixture_size+amount+4081<sizeof(fixture));
        memcpy(fixture+fixture_size,audio+pos,amount);fixture_size+=amount;pos+=amount;
        if(amount==113){
            const char *title=interval==0?"StreamTitle='First - Track';":interval==2?"StreamTitle='Тест - Песня';":interval==3?"Other='ignored';":NULL;
            unsigned blocks=interval==0?255u:title?((unsigned)strlen(title)+15)/16:0;
            fixture[fixture_size++]=(uint8_t)blocks;
            if(blocks){memset(fixture+fixture_size,0,blocks*16);memcpy(fixture+fixture_size,title,strlen(title));fixture_size+=blocks*16;}
            interval++;
        }
    }
}
#endif
int main(int argc,char **argv){
#ifdef VINET_TEST_MODERN_OOM
    if(argc==2&&!strcmp(argv[1],"reuse")){
        for(unsigned size=512;size<=1024;size*=2){
            unsigned before=compressed_allocs,freed=compressed_frees;
            compressed_expected=size*1024u;reported_free=4*1024*1024;
            assert(vinet_radio_set_stream_policy(size,0,3));
            assert(vinet_radio_set_url("http://example.test/one"));
            assert(vinet_radio_start()&&vinet_radio_failed()&&vinet_radio_end_keep());
            assert(compressed_allocated&&compressed_allocs==before+1&&compressed_frees==freed&&!pcm_allocated&&!transport_live);
            assert(vinet_radio_set_url("https://example.test/two"));
            assert(vinet_radio_start()&&vinet_radio_failed()&&vinet_radio_end_keep());
            assert(compressed_allocs==before+1&&compressed_frees==freed);
            compressed_expected=256*1024;
            assert(vinet_radio_set_stream_policy(256,0,3));
            assert(vinet_radio_start()&&vinet_radio_failed()&&vinet_radio_end_keep());
            assert(compressed_allocs==before+2&&compressed_frees==freed+1);
            assert(vinet_radio_release_reserve()&&compressed_frees==freed+2&&!compressed_allocated);
        }
        compressed_expected=512*1024;reported_free=850*1024;unsigned old=pcm_allocs;
        assert(vinet_radio_set_stream_policy(512,0,3)&&vinet_radio_set_url("http://example.test/tight"));
        assert(vinet_radio_start()&&vinet_radio_end()&&pcm_allocs==old&&!compressed_allocated);
        puts("PASS: early exact reserve reused across HTTP/HTTPS, resize and idle release, low-memory PCM fallback.");
        return 0;
    }
    if(argc==2&&!strcmp(argv[1],"oom")){
        for(unsigned protocol=0;protocol<2;protocol++){
            assert(vinet_radio_set_url(protocol?"https://example.test/stream":"http://example.test/stream"));
#ifdef VINET_UI_0617_RELEASE
            const unsigned sizes[]={128,256,512,1024};
#else
            const unsigned sizes[]={128,256,512,1024,2048};
#endif
            for(unsigned i=0;i<sizeof(sizes)/sizeof(sizes[0]);i++){
                unsigned size=sizes[i];
#ifdef VINET_UI_0617_RELEASE
                /* Recreate the observed high-budget free memory; the old
                   allocator would choose 768 KiB. Only high mode caps it. */
                reported_free=size==1024?0x1ef000:0x0ef000;
                pool_attempts=0;
#endif
                compressed_expected=size*1024u;
                for(unsigned mode=0;mode<3;mode++){
                    compressed_deny=mode==1;compressed_map_fail=mode==2;
                    compressed_allocs=compressed_frees=0;retry_delay_calls=0;
                    assert(vinet_radio_set_stream_policy(size,mode? -1:0,3));
                    if(mode)assert(!vinet_radio_start());else assert(vinet_radio_start()&&vinet_radio_failed());
                    assert(vinet_radio_buffer_oom()==(mode!=0));
                    assert(vinet_radio_end()&&compressed_allocs==1&&compressed_frees==(mode==1?0:1));
                    assert(!compressed_allocated&&!transport_live&&!allocated&&!net&&!netmod&&!retry_delay_calls);
#ifdef VINET_UI_0617_RELEASE
                    if(size==1024)assert(last_init_bytes==128*1024&&pool_attempts==1);
#endif
                    vinet_radio_events(sink);
                }
            }
        }
#ifdef VINET_UI_0617_RELEASE
        assert(!vinet_radio_set_stream_policy(2048,0,3));
        puts("PASS: HTTP/HTTPS four exact sizes, high mode 128 KiB network pool, allocation/map failure, no downgrade, no retry, cleanup.");
#else
        puts("PASS: HTTP/HTTPS all 5 sizes, exact allocation once, allocation/map failure, no downgrade, no retry, complete cleanup.");
#endif
        return 0;
    }
#endif
#if defined(VINET_UI_0615_RELEASE) && !defined(VINET_TEST_REAL_DECODER)
    if(argc==2&&!strcmp(argv[1],"interval")){
        scenario=0;
        for(unsigned i=0;i<3;i++){
            unsigned sec=(unsigned[]){3,5,10}[i];
            send_calls=retry_delay_calls=0;timeouts_remaining=10;
#ifdef VINET_UI_0617_RELEASE
            assert(vinet_radio_set_stream_policy(1024,3,sec));
#else
            assert(vinet_radio_set_stream_policy(2048,3,sec));
#endif
            assert(vinet_radio_start()&&vinet_radio_failed()&&vinet_radio_end());
            assert(send_calls==4&&retry_delay_calls==3*sec*20);
            vinet_radio_events(sink);
            send_calls=retry_delay_calls=0;timeouts_remaining=10;cancel_at_delay=1;
            assert(vinet_radio_set_stream_policy(128,-1,sec));
            assert(vinet_radio_start()&&!vinet_radio_failed()&&vinet_radio_end());
            assert(send_calls==1&&retry_delay_calls==1);
            vinet_radio_events(sink);
        }
        assert(!vinet_radio_set_stream_policy(4096,-1,3)&&!vinet_radio_set_stream_policy(128,-1,7));
        puts("PASS: actual producer 3/5/10 second backoff, finite attempts and STOP cancellation.");
        return 0;
    }
#endif
#ifdef VINET_TEST_REAL_DECODER
    #ifdef VINET_TEST_REAL_AAC
    assert(argc==3);
#else
    assert(argc==2);
#endif
    FILE *f=fopen(argv[1],"rb");assert(f);
    unsigned n=(unsigned)fread(fixture+3,1,sizeof(fixture)-5,f);
    assert(n>1000&&n<sizeof(fixture)-5&&feof(f));fclose(f);
    fixture_size=3+n+2;
#else
    (void)argc;(void)argv;fixture_size=3+417*3+2;
    for(unsigned i=0;i<3;i++){
        unsigned off=3+i*417;
        fixture[off]=0xff;fixture[off+1]=0xfb;
        fixture[off+2]=0x90;fixture[off+3]=0x64;
    }
#endif
    fixture[fixture_size-2]=0xff;fixture[fixture_size-1]=0xfb;
    for(scenario=0;scenario<5;scenario++){
        fallback=false;send_calls=retry_calls=0;cleanup_event=-1;
        pool_attempts=0;pool_limit=scenario==4?512u*1024u:sizeof(pool);
        if(scenario==4){char selected[]="http://example.test/selected.mp3";expected_url="http://example.test/selected.mp3";assert(vinet_radio_set_url(selected));selected[7]='X';}
        if(scenario==4){retry_delay_calls=0;cancel_at_delay=1;}
        uint64_t traffic_before=vinet_radio_traffic_bytes();
        assert(vinet_radio_start());assert(vinet_radio_failed()==(scenario!=4));
        vinet_radio_events(sink);
        assert(pcm_allocated&&vinet_radio_prefill_frames()==VINET_RADIO_PREFILL_FRAMES);
        assert(retry_calls==1&&send_calls==(scenario!=2));
        assert(fallback==(scenario==1)&&cleanup_event==(scenario!=3));
        if(scenario!=3)assert(!netmod&&!httpmod&&!allocated&&!net&&!ctl&&!http&&!tmpl&&!conn&&!req);
        else assert(netmod&&httpmod&&allocated&&net&&ctl&&http&&tmpl&&conn&&req);
        if(scenario==3){ /* only the mock resets intentionally leaked handles */
            netmod=httpmod=allocated=net=ctl=http=tmpl=conn=req=false;
        }
        if(scenario==4){
            assert(pool_attempts==3&&last_init_bytes==512*1024);
            puts("PASS: MP3 after 1 MiB and 768 KiB allocation failures; 512 KiB pool selected.");
            assert(fixture_pos==fixture_size);
            assert(vinet_radio_traffic_bytes()-traffic_before==fixture_size);
#ifdef VINET_TEST_REAL_DECODER
            unsigned frames=vinet_radio_buffered();assert(frames>=12000&&frames<32768);
            int peak=0;unsigned consumed=0;
            while(vinet_radio_buffered()>=256){
                int16_t pcm[512];assert(vinet_radio_take(pcm,256));consumed+=256;
                for(unsigned j=0;j<512;j++){int v=pcm[j];if(v<0)v=-v;if(v>peak)peak=v;}
            }
            assert(peak>100&&consumed>12000);printf("PASS: real MP3 through fragmented HTTP mock, decoded/resampled %u PCM frames, peak %d\n",frames,peak);
#else
            assert(decoder_resets==1&&decoder_calls==3);
            assert(vinet_radio_buffered()>2000&&vinet_radio_buffered()<3000);
            int16_t pcm[200*2];assert(vinet_radio_take(pcm,200));
#endif
        }
        assert(vinet_radio_end()==(scenario!=3));assert(!pcm_allocated&&!vinet_radio_buffered());vinet_radio_events(sink);
    }
#ifdef VINET_TEST_REAL_DECODER
    scenario=5;fixture_pos=0;fixture_size-=5;memmove(fixture,fixture+3,fixture_size);
    cleanup_event=-1;send_calls=0;
    uint64_t before_local=vinet_radio_traffic_bytes();
    assert(vinet_radio_start_local());assert(vinet_radio_failed());
    assert(vinet_radio_traffic_bytes()==before_local); /* injected second seek failure */
    assert(local_seeks==2&&!local_open&&send_calls==0&&!netmod&&!httpmod);
    vinet_radio_events(sink);assert(cleanup_event==1);
    int peak=0;unsigned frames=vinet_radio_buffered();
    while(vinet_radio_buffered()>=256){int16_t pcm[512];assert(vinet_radio_take(pcm,256));for(unsigned j=0;j<512;j++){int a=pcm[j];if(a<0)a=-a;if(a>peak)peak=a;}}
    assert(frames>12000&&peak>100);
    assert(vinet_radio_end()&&!pcm_allocated);
    printf("PASS: local MP3 through shared decoder + queue, successful rewind, injected second seek error, network unused, peak %d\n",peak);
#endif
    pool_limit=sizeof(pool);pool_attempts=0;
    expected_url="https://example.test/probe.aacp";assert(vinet_radio_set_url(expected_url));
    scenario=6;cleanup_event=-1;unsigned before_pcm=pcm_allocs;
    assert(vinet_radio_start()&&vinet_radio_failed());
    assert(!pcm_allocated&&pcm_allocs==before_pcm&&vinet_radio_prefill_frames()==VINET_RADIO_BASE_PREFILL_FRAMES);
    assert(vinet_radio_end());vinet_radio_events(sink);
    puts("PASS: HTTPS retains the 128 KiB base ring and never allocates HTTP extension.");
    assert(verify&&ssl_error&&cleanup_event==1&&!sslmod&&!httpsmod&&!ssl&&!http&&!net);
    expected_url="http://radiorecord.hostingradio.ru/rr_main96.aacp";assert(vinet_radio_set_url(expected_url));
    verify=false;fixture_pos=0;cleanup_event=-1;
#ifdef VINET_TEST_REAL_AAC
    FILE *af=fopen(argv[2],"rb");assert(af);
    fixture_size=(unsigned)fread(fixture,1,sizeof(fixture),af);
    assert(fixture_size>300&&feof(af));fclose(af);
#else
    fixture_size=4*20;memset(fixture,0,fixture_size);
    for(unsigned i=0;i<4;i++){const uint8_t h[]={0xff,0xf1,0x5c,0x40,0x02,0x9f,0xfc};memcpy(fixture+i*20,h,sizeof(h));}
    aac_frames=0;
#endif
    scenario=7;reported_free=778*1024;pool_attempts=0;send_calls=0;timeouts_remaining=1;retry_delay_calls=0;cancel_at_delay=141;route_switch=true;route_events=0;
    assert(vinet_radio_start()&&!vinet_radio_failed());
    route_switch=false;vinet_radio_events(sink);assert(route_events==1);
    assert(!verify&&vinet_radio_buffered()>4000&&cleanup_event==1&&!sslmod&&!httpsmod&&!ssl);
    assert(pool_attempts==2&&last_init_bytes==384*1024&&send_calls==2&&retry_delay_calls==141);
    reported_free=-1;puts("PASS: AAC timeout, clean reconnect and success with 384 KiB pool; disconnected route still attempted; 7-second retry.");
#ifdef VINET_TEST_REAL_AAC
    unsigned out=vinet_radio_buffered();int aac_peak=0;
    while(vinet_radio_buffered()>=256){
        int16_t buf[512];assert(vinet_radio_take(buf,256));
        for(unsigned i=0;i<512;i++){int v=buf[i];if(v<0)v=-v;if(v>aac_peak)aac_peak=v;}
    }
    assert(aac_peak>100);
    printf("PASS: real software AAC over fragmented HTTP: %u PCM frames, peak %d\n",out,aac_peak);
#else
    assert(aac_frames==4&&!aac_open&&vinet_radio_buffered()>8000);aac_frames=0;
#endif
    assert(vinet_radio_end()&&!pcm_allocated);
    scenario=8;fixture_pos=0;local_seeks=0;cleanup_event=-1;
    assert(vinet_radio_start_local_aac()&&vinet_radio_failed()&&vinet_radio_end());vinet_radio_events(sink);
    assert(local_seeks==2&&!local_open&&cleanup_event==1);
#ifndef VINET_TEST_REAL_AAC
    assert(aac_frames==8&&!aac_open);
#endif
#ifdef VINET_TEST_REAL_AAC
    /* A truncated AAC session must not poison the following MP3. */
    scenario=7;fixture_pos=0;fixture_size=5;cleanup_event=-1;retry_delay_calls=0;cancel_at_delay=1;
    assert(vinet_radio_start()&&!vinet_radio_failed()&&vinet_radio_end());vinet_radio_events(sink);
    assert(cleanup_event==1&&vinet_radio_buffered()==0);
    FILE *again=fopen(argv[1],"rb");assert(again);
    fixture_size=(unsigned)fread(fixture,1,sizeof(fixture),again);
    assert(fixture_size>1000&&feof(again));fclose(again);
    fixture_pos=0;scenario=4;cleanup_event=-1;expected_url="http://example.test/recovery.mp3";
    assert(vinet_radio_set_url(expected_url));
    retry_delay_calls=0;cancel_at_delay=141;reset_fixture_on_retry=true;send_calls=0;
    assert(vinet_radio_start()&&!vinet_radio_failed());vinet_radio_events(sink);
    reset_fixture_on_retry=false;assert(send_calls==2&&retry_delay_calls==141);
    unsigned total=vinet_radio_buffered();assert(cleanup_event==1&&total>VINET_RADIO_BASE_FRAMES&&!(total%2));
    static int16_t first_pcm[VINET_RADIO_BASE_FRAMES*2],second_pcm[VINET_RADIO_BASE_FRAMES*2];
    assert(vinet_radio_take(first_pcm,total/2)&&vinet_radio_take(second_pcm,total/2));
    assert(!memcmp(first_pcm,second_pcm,total*sizeof(int16_t)));
    assert(vinet_radio_end()&&!pcm_allocated);
    puts("PASS: actual MP3 replay after invalid AAC, identical PCM across base/extension boundary.");
#ifdef VINET_UI_068_RELEASE
    /* Two independent damaged-frame interruptions, then restore the actual
       valid MP3 fixture. The producer must completely recreate its native
       stack each time, even when the transport has not reported EOF. */
    unsigned valid_size=fixture_size;assert(valid_size+16<sizeof(fixture));
    memset(fixture+valid_size,0,16);fixture_size+=16;fixture_pos=0;
    send_calls=retry_delay_calls=media_restarts=0;remove_corruption_at_retry=141;
    reset_fixture_on_retry=true;cancel_at_delay=281;
    assert(vinet_radio_start()&&!vinet_radio_failed());vinet_radio_events(sink);
    assert(media_restarts==2&&send_calls==3&&retry_delay_calls==281&&cleanup_event==1);
    assert(vinet_radio_buffered()>VINET_RADIO_BASE_FRAMES&&vinet_radio_end()&&!pcm_allocated);
    reset_fixture_on_retry=false;assert(fixture_size==valid_size);
    /* Data trickles without new PCM for 21 simulated seconds after
       successful decoding. A clean network restart must restore sound. */
    fixture_pos=0;send_calls=retry_delay_calls=media_stalls=0;
    stall_after=fixture_size/2;reset_fixture_on_retry=true;cancel_at_delay=141;
    assert(vinet_radio_start()&&!vinet_radio_failed());vinet_radio_events(sink);
    assert(media_stalls==1&&send_calls==2&&retry_delay_calls==141&&cleanup_event==1);
    assert(vinet_radio_buffered()>VINET_RADIO_BASE_PREFILL_FRAMES&&vinet_radio_end()&&!pcm_allocated);
    reset_fixture_on_retry=false;
    puts("PASS: two damaged MP3 stream interruptions + clean full restart; no-PCM watchdog restores stream without replacing BGM port.");
    FILE *af_recover=fopen(argv[2],"rb");assert(af_recover);
    fixture_size=(unsigned)fread(fixture,1,sizeof(fixture)-16,af_recover);
    assert(feof(af_recover)&&fixture_size>300);fclose(af_recover);
    valid_size=fixture_size;memset(fixture+fixture_size,0,16);fixture_size+=16;
    fixture_pos=0;scenario=7;send_calls=retry_delay_calls=media_restarts=0;
    remove_corruption_at_retry=141;reset_fixture_on_retry=true;cancel_at_delay=281;
    assert(vinet_radio_start()&&!vinet_radio_failed());vinet_radio_events(sink);
    assert(media_restarts==2&&send_calls==3&&retry_delay_calls==281&&cleanup_event==1);
    assert(vinet_radio_buffered()>VINET_RADIO_BASE_PREFILL_FRAMES&&vinet_radio_end()&&!pcm_allocated);
    reset_fixture_on_retry=false;assert(fixture_size==valid_size);
    puts("PASS: two damaged AAC stream interruptions, complete decoder cleanup and another successful stream.");

#endif
    icy_fixture=true;
    for(int i=0;i<2;i++){
        scenario=i?7:4;load_icy_fixture(argv[i+1]);retry_delay_calls=0;cancel_at_delay=1;
        assert(vinet_radio_start()&&!vinet_radio_failed());
        VinetStreamInfo info;assert(vinet_radio_stream_info(&info));
        assert(info.codec==(i?VINET_CODEC_AAC:VINET_CODEC_MP3)&&info.sample_rate==44100&&info.channels==2);
        assert(!strcmp(info.title,"Тест - Песня"));
        assert(vinet_radio_buffered()>(i?4000u:12000u));
        assert(vinet_radio_end());vinet_radio_events(sink);assert(cleanup_event==1);
    }
    icy_fixture=false;scenario=0;
    assert(vinet_radio_start()&&vinet_radio_failed()&&vinet_radio_end());
    VinetStreamInfo empty;assert(vinet_radio_stream_info(&empty)&&!empty.title[0]&&!empty.codec);
    puts("PASS: real MP3 and AAC with interleaved ICY, 73-byte fragmented reads, max metadata, empty/ignored blocks, UTF-8 titles and new-session reset.");
#endif
    /* No RAM available even for minimum pool: unload modules, never enter NetInit.
       Non-memory errors are not retried. Later requests can recover. */
    scenario=0;pool_limit=0;pool_attempts=0;cleanup_event=-1;send_calls=0;
    expected_url="http://example.test/no-memory.mp3";assert(vinet_radio_set_url(expected_url));
    assert(vinet_radio_start()&&vinet_radio_failed()&&vinet_radio_end());vinet_radio_events(sink);
    assert(pool_attempts==6&&send_calls==0&&cleanup_event==1&&!allocated&&!net&&!netmod&&!httpmod);
    pool_attempts=0;pool_error=-99;cleanup_event=-1;
    assert(vinet_radio_start()&&vinet_radio_failed()&&vinet_radio_end());vinet_radio_events(sink);
    assert(pool_attempts==1&&send_calls==0&&cleanup_event==1&&!allocated&&!net&&!netmod&&!httpmod);
    pool_limit=sizeof(pool);pool_attempts=0;cleanup_event=-1;
    assert(vinet_radio_start()&&vinet_radio_failed()&&vinet_radio_end());vinet_radio_events(sink);
    assert(pool_attempts==1&&send_calls==1&&cleanup_event==1&&!allocated&&!net&&!netmod&&!httpmod);
    puts("PASS: exhausted pools and unrelated allocation error clean up; next request reaches HTTP.");
    /* Optional extension failure must preserve the base ring and normal
       network attempt. Failure to map an allocated block frees it. */
    for(unsigned i=0;i<2;i++){
        pcm_deny=i==0;pcm_map_fail=i==1;
        send_calls=0;unsigned freed=pcm_frees;
        assert(vinet_radio_start()&&vinet_radio_failed());
        assert(!pcm_allocated&&vinet_radio_prefill_frames()==VINET_RADIO_BASE_PREFILL_FRAMES&&send_calls==1);
        assert(vinet_radio_end()&&pcm_frees==freed+(i==1));
        vinet_radio_events(sink);
    }
    pcm_deny=pcm_map_fail=false;
    puts("PASS: HTTP extension allocation/map failure falls back to 128 KiB, no memory leak.");
    /* Repeated timeouts continue beyond two attempts, until explicit STOP. */
    scenario=0;pool_limit=sizeof(pool);pool_error=(int)SCE_KERNEL_ERROR_NO_FREE_PHYSICAL_PAGE;
    pool_attempts=0;send_calls=0;cleanup_event=-1;retry_delay_calls=0;timeouts_remaining=3;cancel_at_delay=281;
    assert(vinet_radio_start()&&!vinet_radio_failed()&&vinet_radio_end());vinet_radio_events(sink);
    assert(send_calls==3&&pool_attempts==3&&retry_delay_calls==281&&cleanup_event==1);
    assert(!allocated&&!net&&!netmod&&!httpmod&&!req);
    puts("PASS: repeated timeouts retry indefinitely until STOP and release resources.");
#ifdef VINET_UI_068_RELEASE
    /* Route is temporarily down during SceNetInit itself, not during an
       HTTP request. Complete teardown precedes subsequent attempt. */
    route_init_failures=1;route_init_retries=0;
    send_calls=pool_attempts=retry_delay_calls=0;
    timeouts_remaining=1;cancel_at_delay=141;
    assert(vinet_radio_start()&&!vinet_radio_failed()&&vinet_radio_end());vinet_radio_events(sink);
    assert(route_init_retries==1&&pool_attempts==2&&send_calls==1&&cleanup_event==1);
    puts("PASS: transient network initialization failure retries after releasing all modules and pool.");
#endif

    /* Stop while awaiting retry: set cancel via real public Stop/Join API,
       mocked join says the worker is still running; later join succeeds. */
    send_calls=0;pool_attempts=0;cleanup_event=-1;retry_delay_calls=0;timeouts_remaining=1;
    cancel_during_retry=true;cancelled_events=0;
    assert(vinet_radio_start()&&!vinet_radio_failed()&&vinet_radio_end());vinet_radio_events(sink);
    assert(send_calls==1&&pool_attempts==1&&retry_delay_calls==1&&cancelled_events==1&&cleanup_event==1);
    assert(!allocated&&!net&&!netmod&&!httpmod&&!req);
    puts("PASS: stop during retry backoff aborts second connection, clean join.");

    /* User policy: 3 retries after initial failure, then terminal error.
       Explicit larger buffer is granted only with a sufficient budget. */
    scenario=0;send_calls=0;pool_attempts=0;retry_delay_calls=0;timeouts_remaining=10;
    reported_free=2*1024*1024;
    assert(vinet_radio_set_policy(512,3));
    assert(vinet_radio_start()&&vinet_radio_failed()&&pcm_allocated&&pcm_extra_bytes==384*1024);
    assert(vinet_radio_end()&&send_calls==4&&retry_delay_calls==420);
    vinet_radio_events(sink);
    send_calls=0;retry_delay_calls=0;timeouts_remaining=10;reported_free=-1;
    assert(vinet_radio_set_policy(512,0));
    assert(vinet_radio_start()&&vinet_radio_failed()&&pcm_allocated&&pcm_extra_bytes==128*1024);
    assert(vinet_radio_end()&&send_calls==1&&retry_delay_calls==0);vinet_radio_events(sink);
    send_calls=0;timeouts_remaining=10;
    assert(vinet_radio_set_policy(128,0));
    assert(vinet_radio_start()&&vinet_radio_failed()&&!pcm_allocated);
    assert(vinet_radio_end()&&send_calls==1);vinet_radio_events(sink);
    assert(vinet_radio_set_policy(256,-1));reported_free=-1;
    puts("PASS: 512 KiB opt-in, adaptive fallback, 128 KiB, finite and disabled reconnect.");
    /* Retry must not free dependencies or start a second connection if
       request deletion fails. Test intentionally poisons mock resources. */
    scenario=3;send_calls=0;pool_attempts=0;retry_delay_calls=0;timeouts_remaining=1;cleanup_event=-1;
    assert(vinet_radio_start()&&vinet_radio_failed()&&!vinet_radio_end());vinet_radio_events(sink);
    assert(send_calls==1&&pool_attempts==1&&retry_delay_calls==0&&cleanup_event==0);
    assert(netmod&&httpmod&&allocated&&net&&ctl&&http&&tmpl&&conn&&req);
    assert(!pcm_allocated);
    puts("PASS: timeout plus failed request cleanup never retries unsafe session.");
    puts("PASS: TLS verification/error cleanup; HTTP AAC MIME selection, fragmented ADTS and local rewind.");
    puts("PASS: native API mock: DNS retry=1; invalid optional override falls back and reaches SendRequest; fatal setting aborts cleanly; failed request deletion prevents unsafe dependent teardown; split MP3 frame reads, sync, reservoir warmup, PCM buffering and EOF.");
}
