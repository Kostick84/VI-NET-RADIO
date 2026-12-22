#include "https_transport.h"
#include "tls_endpoint_policy.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
static unsigned dns_count,reused,fresh;
static bool failover;
bool vinet_test_dns(const char *host,char ip[VINET_TLS_IP_CAP]){
    assert(!strcmp(host,"localhost"));
    /* Once the first connection succeeds, DNS points to another server. */
    strcpy(ip,failover?(dns_count++==0?"127.0.0.2":"127.0.0.1"):
                       (dns_count++==0?"127.0.0.1":"127.0.0.2"));
    return true;
}
static void event(const char *name,int value){
    if(!strcmp(name,"RADIO_TLS_ENDPOINT_REUSE"))++reused;
    if(!strcmp(name,"RADIO_TLS_ENDPOINT_FRESH_DNS"))++fresh;
    fprintf(stderr,"%s %d\n",name,value);
}
static bool try_url(const char *url,const char *path,bool expected){
    char dest[512];
    int n=snprintf(dest,sizeof(dest),"%s%s",url,path);
    assert(n>0&&(size_t)n<sizeof(dest));
    const char *headers=NULL;unsigned hn=0;bool retry=false;atomic_bool cancel=false;
    VinetHttps *s=vinet_https_open_retry(dest,&cancel,event,&headers,&hn,&retry);
    assert(!!s==expected);
    if(s){
        unsigned char buf[4096];unsigned total=0;
        for(;;){int got=vinet_https_read(s,buf,sizeof(buf));assert(got>=0);if(!got)break;
            for(int i=0;i<got;i++)assert(buf[i]==(unsigned char)((total+(unsigned)i)%251));
            total+=(unsigned)got;
        }
        assert(total==100000);vinet_https_close(s);
    }else assert(retry); /* 503 must be a temporary HTTP error */
    return !!s;
}
int main(int argc,char **argv){
    assert(argc==3);failover=!strcmp(argv[2],"failover");
    try_url(argv[1],"/audio",true);
    assert(dns_count==1&&reused==0&&fresh==0);
    if(!failover){
        try_url(argv[1],"/unavailable",false);
        try_url(argv[1],"/another-station",true);
        assert(dns_count==1&&reused==2&&fresh==0);
        puts("PASS: failing station HTTP 503 does not poison the same authenticated origin or force bad DNS");
    }else{
        try_url(argv[1],"/another-station",true);
        assert(dns_count==2&&reused==1&&fresh==1);
        try_url(argv[1],"/third",true);
        assert(dns_count==2&&reused==2);
        puts("PASS: cached endpoint handshake stall, fresh DNS + authenticated alternate endpoint, successful replay");
    }
}
