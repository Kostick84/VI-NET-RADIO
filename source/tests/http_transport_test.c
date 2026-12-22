#include "https_transport.h"
#include "tls_endpoint_policy.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include <pthread.h>
#include <unistd.h>
static unsigned dns_count,reused,fresh,redirects,http10;
static const char *mode;
bool vinet_test_dns(const char *host,char ip[VINET_TLS_IP_CAP]){
    assert(!strcmp(host,"localhost"));
    bool first_bad=(!strcmp(mode,"cold-failover")||!strcmp(mode,"warm-failover"));
    strcpy(ip,(first_bad?dns_count==0:!strcmp(mode,"cache")&&dns_count>0)?"127.0.0.2":"127.0.0.1");
    ++dns_count;return true;
}
static void event(const char *name,int value){
    if(!strcmp(name,"RADIO_HTTP_CURL_ENDPOINT_REUSE"))++reused;
    if(!strcmp(name,"RADIO_HTTP_CURL_ENDPOINT_FRESH_DNS"))++fresh;
    if(!strcmp(name,"RADIO_HTTP_CURL_REDIRECT"))++redirects;
    if(!strcmp(name,"RADIO_HTTP_CURL_REQUEST_VERSION")&&value==10)++http10;
    fprintf(stderr,"%s %d\n",name,value);
}
static atomic_bool cancel;
static void *cancel_later(void *unused){(void)unused;usleep(250000);atomic_store(&cancel,true);return NULL;}
static void attempt(const char *url,const char *path,bool expected,bool expected_retry){
    char dest[512];int n=snprintf(dest,sizeof(dest),"%s%s",url,path);
    assert(n>0&&(size_t)n<sizeof(dest));
    const char *headers=NULL;unsigned hn=0;bool retry=false;
    VinetHttps *s=vinet_http_open_round(dest,&cancel,event,&headers,&hn,&retry,1);
    assert(!!s==expected);
    if(s){
        assert(headers&&hn&&strstr(headers,"audio/mpeg"));
        unsigned char buf[4096];unsigned total=0;
        for(;;){int got=vinet_https_read(s,buf,sizeof(buf));assert(got>=0);if(!got)break;
            for(int i=0;i<got;i++)assert(buf[i]==(unsigned char)((total+(unsigned)i)%251));
            total+=(unsigned)got;
        }
        assert(total==100000);vinet_https_close(s);
    }else assert(retry==expected_retry);
}
int main(int argc,char **argv){
    assert(argc==3); mode=argv[2];atomic_init(&cancel,false);
    if(!strcmp(mode,"cache")){
        attempt(argv[1],"/audio",true,false);
        attempt(argv[1],"/unavailable",false,true);
        attempt(argv[1],"/icy",true,false);
        attempt(argv[1],"/redirect301",true,false);
        assert(dns_count==1&&reused==4&&fresh==0&&redirects==1);
    }else if(!strcmp(mode,"legacy-http")){
        attempt(argv[1],"/legacy-http",true,false);
        assert(dns_count==2&&fresh==1&&http10==1);
    }else if(!strcmp(mode,"warm-failover")){
        attempt(argv[1],"/audio",true,false);
        attempt(argv[1],"/stall",true,false);
        assert(dns_count==2&&reused==1&&fresh==1);
        attempt(argv[1],"/audio",true,false);
        assert(dns_count==2&&reused==2);
    }else if(!strcmp(mode,"cold-failover")){
        attempt(argv[1],"/audio",true,false);
        assert(dns_count==2&&fresh==1);
    }else if(!strcmp(mode,"upgrade")){
        attempt(argv[1],"/upgrade",true,false);
        assert(redirects==1);
        attempt(argv[1],"/bad-upgrade",false,false);
        attempt(argv[1],"/downgrade-after-upgrade",false,false);
        attempt(argv[1],"/loop",false,false);
    }else if(!strcmp(mode,"cancel")){
        pthread_t thread;assert(!pthread_create(&thread,NULL,cancel_later,NULL));
        attempt(argv[1],"/stall",false,false);pthread_join(thread,NULL);
        assert(fresh==0);
    }else assert(0);
    puts("PASS: plain HTTP transport scenario");return 0;
}
