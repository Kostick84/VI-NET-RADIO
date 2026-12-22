#include "https_transport.h"
#include <assert.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <pthread.h>
#include <time.h>
static bool stage_tcp,stage_tls,stage_errno;
static unsigned profiles,alternates,fresh_retries,early_stalls;
static int prefill_bytes, prefill_stall, request_icy=-1;
static int last_limit,mss_request,mss_set,mss_actual;
static int profile[8],negotiated;
static void event(const char *n,int v){
    if(!strcmp(n,"RADIO_TLS_TCP_MS"))stage_tcp=true;
    if(!strcmp(n,"RADIO_TLS_HANDSHAKE_MS"))stage_tls=true;
    if(!strcmp(n,"RADIO_TLS_SOCKET_ERRNO"))stage_errno=true;
    if(!strcmp(n,"RADIO_TLS_PROFILE")){assert(profiles<8);profile[profiles++]=v;}
    if(!strcmp(n,"RADIO_TLS_COMPAT_RETRY"))alternates++;
    if(!strcmp(n,"RADIO_TLS_FRESH_RETRY"))fresh_retries++;
    if(strstr(n,"_EARLY_BODY_STALL"))early_stalls++;
    if(strstr(n,"_PREFILL_BYTES"))prefill_bytes=v;
    if(strstr(n,"_PREFILL_STALL"))prefill_stall=v;
    if(strstr(n,"_REQUEST_ICY"))request_icy=v;
    if(!strcmp(n,"RADIO_TLS_CONNECT_LIMIT_MS"))last_limit=v;
    if(!strcmp(n,"RADIO_TLS_NEGOTIATED"))negotiated=v;
    if(strstr(n,"_MSS_REQUEST"))mss_request=v;
    if(strstr(n,"_MSS_MAXSEG_SET"))mss_set=v+1;
    if(strstr(n,"_MSS_MAXSEG")&&!strstr(n,"_MSS_MAXSEG_SET"))mss_actual=v;
    fprintf(stderr,"%s %d\n",n,v);
}
static void drain(VinetHttps *s,atomic_bool *cancel,bool stop){
    unsigned char b[173];unsigned total=0;
    for(;;){
        int n=vinet_https_read(s,b,sizeof(b));assert(n>=0);
        if(!n)break;
        for(int i=0;i<n;i++)assert(b[i]==(unsigned char)((total+(unsigned)i)%251));
        total+=(unsigned)n;
        if(stop&&total>500){atomic_store(cancel,true);assert(vinet_https_read(s,b,sizeof(b))<0);break;}
    }
    if(!stop)assert(total==100000);
    printf("PASS: verified HTTPS body %u bytes\n",total);
}
static void *cancel_later(void *p){
    struct timespec t={.tv_sec=0,.tv_nsec=300000000};nanosleep(&t,NULL);
    atomic_store((atomic_bool *)p,true);return NULL;
}
int main(int argc,char **argv){
    assert(argc==3);
    atomic_bool cancel=false;const char *headers=NULL;unsigned hn=0;
    bool retryable=false;pthread_t timer;
    if(!strcmp(argv[2],"segment-profile")){
        for(unsigned stage=0;stage<3;stage++){
            mss_request=mss_set=mss_actual=0;
            VinetHttps *s=vinet_transport_open_segment_profile(argv[1],&cancel,event,&headers,&hn,&retryable,stage+1,0,stage);
            assert(s&&strstr(headers,"icy-metaint: 113"));
            if(stage)assert(mss_request==(stage==1?1200:1000)&&mss_set==1&&mss_actual>0);
            else assert(!mss_request);
            drain(s,&cancel,false);vinet_https_close(s);
        }
        puts("PASS: optional TCP MAXSEG, normal ICY and identical HTTP/TLS bodies at all stages");
        return 0;
    }
    if(!strcmp(argv[2],"segment-handshake")){
        VinetHttps *s=vinet_transport_open_segment_profile(argv[1],&cancel,event,&headers,&hn,&retryable,1,0,0);
        assert(s&&mss_request==1200&&mss_set==1&&negotiated==12);
        drain(s,&cancel,false);vinet_https_close(s);
        puts("PASS: TCP connected handshake timeout triggers smaller segment on verified retry");
        return 0;
    }
    if(!strcmp(argv[2],"receive-recovery")){
        const bool tls=!strncmp(argv[1],"https://",8);
        const unsigned burst=tls?15799:30066;
        VinetHttps *s=vinet_transport_open_receive_profile(argv[1],&cancel,event,&headers,&hn,&retryable,1,0,0,false);
        assert(s&&strstr(headers,"icy-metaint: 16000"));
        unsigned char b[173];unsigned total=0;
        for(;;){int n=vinet_https_read(s,b,sizeof(b));if(n<0)break;assert(n>0);
            for(int i=0;i<n;i++)assert(b[i]==(unsigned char)((total+(unsigned)i)%251));
            total+=(unsigned)n;
        }
        unsigned stalled=vinet_transport_early_stall_profile(s);
        assert(total==burst&&early_stalls==1&&stalled==(tls?13:1));
        vinet_https_close(s);
        s=vinet_transport_open_receive_profile(argv[1],&cancel,event,&headers,&hn,&retryable,2,stalled,1,false);
        assert(s&&request_icy==1&&strstr(headers,"icy-metaint: 16000"));
        assert(!vinet_transport_prefill(s)&&prefill_stall==(int)burst&&early_stalls==2);
        stalled=vinet_transport_early_stall_profile(s);
        assert(stalled==(tls?12:1));vinet_https_close(s);
        s=vinet_transport_open_receive_profile(argv[1],&cancel,event,&headers,&hn,&retryable,3,stalled,2,true);
        assert(s&&request_icy==0&&!strstr(headers,"icy-metaint:"));
        assert(vinet_transport_prefill(s)&&prefill_bytes>=49152&&prefill_bytes<=65536);
        vinet_transport_pump(s);drain(s,&cancel,false);vinet_https_close(s);
        s=vinet_transport_open_receive_profile(argv[1],&cancel,event,&headers,&hn,&retryable,1,0,0,false);
        assert(s&&strstr(headers,"icy-metaint: 16000"));vinet_https_close(s);
        puts("PASS: early HTTP/TLS starvation, bounded compressed prefill, no-ICY recovery, full body and token reset");
        return 0;
    }
    bool cancel_mode=!strcmp(argv[2],"cancel-handshake");
    if(cancel_mode)assert(!pthread_create(&timer,NULL,cancel_later,&cancel));
    VinetHttps *s=vinet_https_open_retry(argv[1],&cancel,event,&headers,&hn,&retryable);
    if(cancel_mode){assert(!pthread_join(timer,NULL)&&!s&&!retryable&&!alternates);return 0;}
    if(!strcmp(argv[2],"retry-connect")){assert(!s&&retryable&&stage_tcp&&stage_tls&&stage_errno&&!alternates);return 0;}
    if(!strcmp(argv[2],"retry")){assert(!s&&retryable&&!alternates);return 0;}
    if(!strcmp(argv[2],"reject")){assert(!s&&!retryable&&!alternates);return 0;}
    if(!strcmp(argv[2],"fallback-protocol")){
        assert(!s&&retryable&&alternates==1&&profiles==2&&profile[0]==13&&profile[1]==12);return 0;
    }
    if(!strcmp(argv[2],"fallback-reject")){
        assert(!s&&!retryable&&alternates==1&&profiles==2&&profile[0]==13&&profile[1]==12);return 0;
    }
    assert(s&&headers&&hn&&strstr(headers,"Content-Type: audio/mpeg")&&strstr(headers,"icy-metaint: 113"));
    if(!strcmp(argv[2],"early-body")){
        assert(negotiated==13);
        unsigned char b[173];unsigned total=0;
        for(;;){int n=vinet_https_read(s,b,sizeof(b));if(n<0)break;assert(n>0);
            for(int i=0;i<n;i++)assert(b[i]==(unsigned char)((total+(unsigned)i)%251));
            total+=(unsigned)n;}
        unsigned stalled=vinet_transport_early_stall_profile(s);
        assert(total==15768&&stalled==13&&early_stalls==1);
        vinet_https_close(s);
        s=vinet_transport_open_recovery(argv[1],&cancel,event,&headers,&hn,&retryable,2,stalled);
        assert(s&&negotiated==12&&profiles==2&&profile[1]==12);
        drain(s,&cancel,false);assert(!vinet_transport_early_stall_profile(s));vinet_https_close(s);
        puts("PASS: 15768-byte TLS 1.3 body starvation, bounded detection, verified TLS 1.2 recovery and chunked read");
        return 0;
    }
    bool compat=!strcmp(argv[2],"fallback-cache");
    if(compat){assert(alternates==1&&profiles==2&&profile[0]==13&&profile[1]==12&&negotiated==12);}
    if(!strcmp(argv[2],"ok12"))assert(negotiated==12&&profile[0]==13&&!alternates);
    if(!strcmp(argv[2],"ok13"))assert(negotiated==13&&profile[0]==13&&!alternates);
    drain(s,&cancel,!strcmp(argv[2],"stop"));
    vinet_https_close(s);
    if(!strcmp(argv[2],"fresh-round")){
        assert(negotiated==13&&profiles==1&&!alternates);
        char second[512];assert(strlen(argv[1])<sizeof(second)-12);
        strcpy(second,argv[1]);char *path=strrchr(second,'/');assert(path);strcpy(path,"/other");
        /* Different stream path, same verified origin. */
        s=vinet_https_open_round(second,&cancel,event,&headers,&hn,&retryable,1);
        assert(!s&&retryable&&fresh_retries==1&&profiles==2&&!alternates&&last_limit==10000);
        s=vinet_https_open_round(second,&cancel,event,&headers,&hn,&retryable,2);
        assert(s&&negotiated==13&&profiles==3&&!alternates&&last_limit==18000);
        drain(s,&cancel,false);vinet_https_close(s);
        puts("PASS: verified TLS 1.3 origin avoids redundant profile retry; fresh round grants extended handshake budget");
    }
    if(compat){
        headers=NULL;hn=0;
        s=vinet_https_open_retry(argv[1],&cancel,event,&headers,&hn,&retryable);
        assert(s&&headers&&hn&&profiles==3&&profile[2]==12&&alternates==1);
        drain(s,&cancel,false);vinet_https_close(s);
        puts("PASS: handshake stall triggers exactly one TLS 1.2 alternate; verified success caches profile for same URL");
    }
    return 0;
}
