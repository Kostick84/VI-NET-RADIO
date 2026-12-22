#include "https_transport.h"
#include "stream_ring.h"
#include "https_roots.h"
#include "radio_url.h"
#include "tls_endpoint_policy.h"
#include <curl/curl.h>
#include <mbedtls/ssl.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <limits.h>
#include <errno.h>
#include <sys/types.h>
#include <sys/socket.h>
#include <netinet/in.h>
#include <netinet/tcp.h>
#ifdef __vita__
#include <psp2/net/net.h>
#include <psp2/kernel/processmgr.h>
#include <malloc.h>
/* Newlib's socket wrappers call this before using SceNet. Our caller
 * initializes/terminates SceNet for every session, with a bounded pool.
 * Interpose the SDK lazy initializer so it cannot allocate a second pool. */
int _vita_net_init(void) { return 0; }
static uint64_t now_ms(void){return sceKernelGetSystemTimeWide()/1000u;}
#else
#include <time.h>
#ifdef VINET_TLS_ENDPOINT_TEST
#include <arpa/inet.h>
/* Test injection is never compiled into the Vita service. */
extern bool vinet_test_dns(const char *host,char ip[VINET_TLS_IP_CAP]);
#endif
static uint64_t now_ms(void){struct timespec t;clock_gettime(CLOCK_MONOTONIC,&t);return (uint64_t)t.tv_sec*1000u+t.tv_nsec/1000000u;}
#endif
#ifndef VINET_CA_STORE
#define VINET_CA_STORE "app0:/ca-roots.bin"
#endif
enum { HEADER_MAX=8192, BODY_MAX=CURL_MAX_WRITE_SIZE, RECOVERY_BODY=65536, RECOVERY_PREFILL=49152, PREFILL_IDLE_MS=6000, PREFILL_MAX_MS=12000, CONNECT_MS=10000, START_MS=24000, RETRY_CONNECT_MS=18000, RETRY_START_MS=34000, READ_MS=10000, EARLY_READ_MS=5000, EARLY_BYTES=65536, REDIRECT_MAX=3 };
struct VinetHttps {
    CURL *easy; CURLM *multi; struct curl_slist *resolve,*request,*aliases;
    const atomic_bool *cancel; void (*event)(const char *,int);
    bool global,added,paused,done,header_done,retryable,handshake_stalled,ssl_connect_error,tls;
    unsigned status,negotiated,early_stall_profile,pauses,resumes; size_t hn,header_total; VinetStreamRing ring; bool extended;
    unsigned receive_stage,polls,poll_ready; bool tune_socket,segment_mode,tcp_connected; unsigned segment_profile;
    uint64_t delivered,received;
    char endpoint[VINET_TLS_IP_CAP]; bool endpoint_reused;
#ifdef VINET_UI_0619_RELEASE
    bool fast_enabled,fast_used,fast_boundary;
    size_t old_remaining;
    uint64_t fast_deadline;
#endif
    char headers[HEADER_MAX+1];
    unsigned char body[];
};
/* Single serialized audio/network owner. A verified successful TLS 1.2
 * compatibility connection can be remembered for this exact URL, only
 * for the lifetime of the BG process. No credentials or URLs in logs. */
static char compat_url[VINET_URL_CAP];
/* Bounded, volatile, origin-scoped verified endpoint and TLS profile hints. */
static VinetTlsHints tls_hints;
/* HTTP 200 is not authenticated. Keep its temporary address hints entirely
 * separate from authenticated HTTPS origin and negotiation hints. */
static VinetTlsHints http_hints;
static bool origin_key(const char *url,char out[260]){
    CURLU *u=curl_url();char *host=NULL,*port=NULL;bool ok=false;
    if(!u||curl_url_set(u,CURLUPART_URL,url,CURLU_DISALLOW_USER)||
       curl_url_get(u,CURLUPART_HOST,&host,0)||curl_url_get(u,CURLUPART_PORT,&port,CURLU_DEFAULT_PORT))goto done;
    int n=snprintf(out,260,"%s:%s",host,port);
    if(n<=0||n>=260)goto done;
    for(char *p=out;*p;p++)if(*p>='A'&&*p<='Z')*p=(char)(*p+'a'-'A');
    ok=true;
done:
    curl_free(host);curl_free(port);curl_url_cleanup(u);return ok;
}
static void event(VinetHttps *s,const char *label,int code){if(s->event)s->event(label,code);}
/* The logger queues static string pointers; never construct labels at runtime. */
#define TRANSFER_EVENT(s,label,value) event((s),(s)->tls?"RADIO_TLS_" label:"RADIO_HTTP_CURL_" label,(value))
static bool stopping(VinetHttps *s){return atomic_load(s->cancel);}
static size_t headers_cb(char *ptr,size_t size,size_t nmemb,void *arg) {
    VinetHttps *s=arg;
    if(size&&nmemb>SIZE_MAX/size)return 0;
    size_t n=size*nmemb;
    if(!n||n>HEADER_MAX||s->header_total>HEADER_MAX-n||stopping(s))return 0;
    s->header_total+=n;
    if(n>=12&&(!memcmp(ptr,"HTTP/",5)||!memcmp(ptr,"ICY ",4))) {
        const char *sp=memchr(ptr,' ',n);
        if(!sp||ptr+n-sp<4||sp[1]<'0'||sp[1]>'9'||sp[2]<'0'||sp[2]>'9'||sp[3]<'0'||sp[3]>'9')return 0;
        s->status=(unsigned)(sp[1]-'0')*100+(unsigned)(sp[2]-'0')*10+(unsigned)(sp[3]-'0');
        s->hn=0;s->header_done=false;
    }
    if(!s->status)return 0;
    if(s->hn>HEADER_MAX-n)return 0;
    memcpy(s->headers+s->hn,ptr,n);s->hn+=n;s->headers[s->hn]=0;
    if(n==2&&ptr[0]=='\r'&&ptr[1]=='\n'&&s->status>=200)s->header_done=true;
    return n;
}
static size_t body_cb(char *ptr,size_t size,size_t nmemb,void *arg) {
    VinetHttps *s=arg;
    if(size&&nmemb>SIZE_MAX/size)return CURL_WRITEFUNC_ERROR;
    size_t n=size*nmemb;
    if(stopping(s)||!s->header_done||s->status!=200||n>s->ring.cap)return CURL_WRITEFUNC_ERROR;
    if(!vinet_ring_write(&s->ring,ptr,n)){s->paused=true;s->pauses++;return CURL_WRITEFUNC_PAUSE;}
    s->received+=n;return n;
}
static CURLcode ssl_ctx(CURL *easy,void *ctx,void *user) {
    (void)easy;(void)user;
    /* Use the packaged Mozilla store but parse candidate roots on demand.
       Other certificates are transient, rather than holding all 113 in heap. */
    mbedtls_ssl_conf_ca_cb((mbedtls_ssl_config *)ctx,vinet_ca_lookup,(void *)VINET_CA_STORE);
    return CURLE_OK;
}
static int progress(void *user,curl_off_t a,curl_off_t b,curl_off_t c,curl_off_t d) {
    (void)a;(void)b;(void)c;(void)d;return stopping(user)?1:0;
}
static void reset_transfer(VinetHttps *s) {
    if(s->added){curl_multi_remove_handle(s->multi,s->easy);s->added=false;}
    if(s->easy){curl_easy_cleanup(s->easy);s->easy=NULL;}
    if(s->multi){curl_multi_cleanup(s->multi);s->multi=NULL;}
    curl_slist_free_all(s->resolve);s->resolve=NULL;
    curl_slist_free_all(s->request);s->request=NULL;
    curl_slist_free_all(s->aliases);s->aliases=NULL;
    s->hn=s->header_total=0;vinet_ring_reset(&s->ring);s->status=0;
    s->paused=s->done=s->header_done=s->tcp_connected=false;
    s->delivered=s->received=0;s->negotiated=s->early_stall_profile=s->pauses=s->resumes=0;
    s->polls=s->poll_ready=0;
}
void vinet_https_close(VinetHttps *s) {
    if(!s)return;
    reset_transfer(s);
    if(s->global)curl_global_cleanup();
#ifdef __vita__
    TRANSFER_EVENT(s,"HEAP_AFTER_CLEANUP",mallinfo().uordblks);
#endif
    free(s);
}
/* Resolve through the bounded native resolver; curl receives only the
 * address, never replaces the URL/SNI or certificate hostname. Reject
 * unsupported host spellings and IPv6 in this Vita-specific experiment. */
static bool prepare_resolve(VinetHttps *s,const char *url,bool force_dns) {
    s->endpoint[0]=0;s->endpoint_reused=false;
    CURLU *u=curl_url();char *host=NULL,*port=NULL;bool ok=false;
    if(!u||curl_url_set(u,CURLUPART_URL,url,CURLU_DISALLOW_USER)||
       curl_url_get(u,CURLUPART_HOST,&host,0)||curl_url_get(u,CURLUPART_PORT,&port,CURLU_DEFAULT_PORT))goto out;
    if(strlen(host)>253||!host[0]||strlen(port)>5||!port[0])goto out;
    for(const char *p=host;*p;p++)if(!((*p>='a'&&*p<='z')||(*p>='A'&&*p<='Z')||(*p>='0'&&*p<='9')||*p=='-'||*p=='.'))goto out;
#if defined(__vita__) || defined(VINET_TLS_ENDPOINT_TEST)
    char ip[VINET_TLS_IP_CAP]={0},entry[288];
    char origin[VINET_TLS_ORIGIN_CAP]={0};
    uint64_t at=now_ms();
    VinetTlsHint *hint=origin_key(url,origin)?vinet_tls_hint_find(s->tls?&tls_hints:&http_hints,origin,at):NULL;
    if(!force_dns&&vinet_tls_hint_address(hint,at)){
        strcpy(ip,hint->ip);s->endpoint_reused=true;
        TRANSFER_EVENT(s,"ENDPOINT_REUSE",1);
    }else{
#ifdef __vita__
        SceNetInAddr addr;
        if(sceNetInetPton(SCE_NET_AF_INET,host,&addr)!=1) {
            int rid=sceNetResolverCreate("vinet_tls_dns",NULL,0);TRANSFER_EVENT(s,"DNS_CREATE",rid);
            if(rid<0)goto out;
            int rc=sceNetResolverStartNtoa(rid,host,&addr,2000000,1,0);
            TRANSFER_EVENT(s,"DNS",rc);
            int clean=sceNetResolverDestroy(rid);TRANSFER_EVENT(s,"DNS_DESTROY",clean);
            if(clean<0)goto out;
            if(rc<0){s->retryable=true;goto out;}
        }
        if(!sceNetInetNtop(SCE_NET_AF_INET,&addr,ip,sizeof(ip)))goto out;
#else
        struct in_addr addr;
        if(!vinet_test_dns(host,ip)||inet_pton(AF_INET,ip,&addr)!=1){s->retryable=true;goto out;}
#endif
    }
    strcpy(s->endpoint,ip);
    /* Diagnostic correlation within the logs, not the literal address. */
    uint32_t tag=2166136261u;
    for(const unsigned char *p=(const unsigned char *)ip;*p;p++)tag=(tag^*p)*16777619u;
    TRANSFER_EVENT(s,"DNS_ADDR_TAG",(int)(tag&0x7fffffffu));
    int n=snprintf(entry,sizeof(entry),"%s:%s:%s",host,port,ip);
    if(n<=0||(size_t)n>=sizeof(entry))goto out;
    s->resolve=curl_slist_append(NULL,entry);if(!s->resolve)goto out;
#else
    (void)s;(void)force_dns;
#endif
    ok=true;
out:
    curl_free(host);curl_free(port);curl_url_cleanup(u);return ok;
}
/* Only on a recovery round, and only before connect with a sufficiently
 * large native network pool. The SDK POSIX socket wrapper maps curl's fd. */
static int socket_options(void *user,curl_socket_t fd,curlsocktype purpose){
    VinetHttps *s=user;
    if(purpose!=CURLSOCKTYPE_IPCXN)return CURL_SOCKOPT_OK;
    if(s->segment_profile){
        int target=s->segment_profile==1?1200:1000,rc=-1;
        TRANSFER_EVENT(s,"MSS_REQUEST",target);
#ifdef __vita__
        rc=setsockopt(fd,IPPROTO_TCP,SCE_NET_TCP_MSS_TO_ADVERTISE,&target,sizeof(target));
        TRANSFER_EVENT(s,"MSS_ADVERTISE_SET",rc);
        if(rc<0)TRANSFER_EVENT(s,"MSS_SET_ERRNO",errno);
#endif
        if(rc<0){
            rc=setsockopt(fd,IPPROTO_TCP,TCP_MAXSEG,&target,sizeof(target));
            TRANSFER_EVENT(s,"MSS_MAXSEG_SET",rc);
            if(rc<0)TRANSFER_EVENT(s,"MSS_SET_ERRNO",errno);
        }
        int actual=0;socklen_t size=sizeof(actual);
        rc=getsockopt(fd,IPPROTO_TCP,TCP_MAXSEG,&actual,&size);
        TRANSFER_EVENT(s,"MSS_MAXSEG",rc==0?actual:-1);
    }
    if(!s->tune_socket)return CURL_SOCKOPT_OK;
    int n=0;socklen_t len=sizeof(n);
    int rc=getsockopt(fd,SOL_SOCKET,SO_RCVBUF,&n,&len);
    TRANSFER_EVENT(s,"SOCK_RCVBUF_BEFORE",rc==0?n:-1);
    if(rc==0&&n>0&&n<65536){
        n=65536;rc=setsockopt(fd,SOL_SOCKET,SO_RCVBUF,&n,sizeof(n));
        TRANSFER_EVENT(s,"SOCK_RCVBUF_SET",rc);
        if(rc<0)TRANSFER_EVENT(s,"SOCK_RCVBUF_ERRNO",errno);
    }
    len=sizeof(n);n=0;
    rc=getsockopt(fd,SOL_SOCKET,SO_RCVBUF,&n,&len);
    TRANSFER_EVENT(s,"SOCK_RCVBUF_AFTER",rc==0?n:-1);
    return CURL_SOCKOPT_OK; /* optional only; preserve normal connection */
}
static bool begin(VinetHttps *s,const char *url,unsigned timeout,bool compat,bool force_dns) {
    s->retryable=s->handshake_stalled=s->ssl_connect_error=false;
    if(!prepare_resolve(s,url,force_dns)||stopping(s))return false;
    s->easy=curl_easy_init();s->multi=curl_multi_init();
    if(!s->easy||!s->multi)return false;
    s->request=curl_slist_append(NULL,s->receive_stage>=2?"Icy-MetaData: 0":"Icy-MetaData: 1");if(!s->request)return false;
    if(s->receive_stage)TRANSFER_EVENT(s,"REQUEST_ICY",s->receive_stage<2);
    s->aliases=curl_slist_append(NULL,"ICY 200 OK");if(!s->aliases)return false;
#define OPT(k,v) do{CURLcode c=curl_easy_setopt(s->easy,k,v);if(c){TRANSFER_EVENT(s,"SETOPT",c);TRANSFER_EVENT(s,"OPTION",(int)k);return false;}}while(0)
    OPT(CURLOPT_URL,url);OPT(CURLOPT_PROTOCOLS_STR,s->tls?"https":"http");
    OPT(CURLOPT_REDIR_PROTOCOLS_STR,s->tls?"https":"http,https");OPT(CURLOPT_FOLLOWLOCATION,0L);
    /* The second plain-HTTP attempt also accommodates legacy radio servers
       that accept TCP but do not answer HTTP/1.1. Never change TLS policy. */
    bool http10=!s->tls&&force_dns;
    OPT(CURLOPT_HTTP_VERSION,(long)(http10?CURL_HTTP_VERSION_1_0:CURL_HTTP_VERSION_1_1));
    if(!s->tls)TRANSFER_EVENT(s,"REQUEST_VERSION",http10?10:11);
    OPT(CURLOPT_HTTP200ALIASES,s->aliases);
    OPT(CURLOPT_NOSIGNAL,1L);OPT(CURLOPT_CONNECTTIMEOUT_MS,(long)timeout);
    OPT(CURLOPT_USERAGENT,"VI-NET-RADIO/0.4.4");OPT(CURLOPT_HTTPHEADER,s->request);
    if(s->tls){
    OPT(CURLOPT_SSL_VERIFYPEER,1L);OPT(CURLOPT_SSL_VERIFYHOST,2L);
    /* Normal: minimum TLS 1.2, allow TLS 1.3. Compatibility: TLS 1.2
       only, never older protocols and never relax certificate checks. */
    OPT(CURLOPT_SSLVERSION,(long)(CURL_SSLVERSION_TLSv1_2|
          (compat?CURL_SSLVERSION_MAX_TLSv1_2:0)));
    TRANSFER_EVENT(s,"PROFILE",compat?12:13);
    OPT(CURLOPT_SSL_SESSIONID_CACHE,0L);OPT(CURLOPT_CAINFO,NULL);OPT(CURLOPT_CAPATH,NULL);
    OPT(CURLOPT_SSL_CTX_FUNCTION,ssl_ctx);OPT(CURLOPT_SSL_CTX_DATA,s);
    }
    TRANSFER_EVENT(s,"CONNECT_LIMIT_MS",(int)timeout);
    OPT(CURLOPT_WRITEFUNCTION,body_cb);OPT(CURLOPT_WRITEDATA,s);
    OPT(CURLOPT_HEADERFUNCTION,headers_cb);OPT(CURLOPT_HEADERDATA,s);
    OPT(CURLOPT_NOPROGRESS,0L);OPT(CURLOPT_XFERINFOFUNCTION,progress);OPT(CURLOPT_XFERINFODATA,s);
    OPT(CURLOPT_BUFFERSIZE,s->receive_stage&&s->ring.cap>BODY_MAX?16384L:8192L);
    if(s->tune_socket||s->segment_profile){OPT(CURLOPT_SOCKOPTFUNCTION,socket_options);OPT(CURLOPT_SOCKOPTDATA,s);}
    /* proxy support disabled at build time */
    if(s->resolve)OPT(CURLOPT_RESOLVE,s->resolve);
#undef OPT
    CURLMcode m=curl_multi_add_handle(s->multi,s->easy);TRANSFER_EVENT(s,"MULTI_ADD",m);
    s->added=m==CURLM_OK;return s->added;
}
static bool transient_curl(CURLcode c){
    return c==CURLE_OK||c==CURLE_COULDNT_RESOLVE_HOST||c==CURLE_COULDNT_CONNECT||
           c==CURLE_OPERATION_TIMEDOUT||c==CURLE_SEND_ERROR||c==CURLE_RECV_ERROR||
           c==CURLE_GOT_NOTHING||c==CURLE_PARTIAL_FILE;
}
/* The 0.4.8 device trace showed TCP completed but TLS handshake timed
 * out. Keep microsecond precision for phase detection; report ms only
 * for telemetry. Both profiles use the same hostname and trust store. */
static bool log_connect_stages(VinetHttps *s){
    curl_off_t tcp=0,tls=0;
    bool tcp_ok=!curl_easy_getinfo(s->easy,CURLINFO_CONNECT_TIME_T,&tcp);
    bool tls_ok=!curl_easy_getinfo(s->easy,CURLINFO_APPCONNECT_TIME_T,&tls);
    if(tcp_ok)TRANSFER_EVENT(s,"TCP_MS",(int)(tcp/1000>INT_MAX?INT_MAX:tcp/1000));
    if(s->tls&&tls_ok)TRANSFER_EVENT(s,"HANDSHAKE_MS",(int)(tls/1000>INT_MAX?INT_MAX:tls/1000));
    long err=0;
    if(!curl_easy_getinfo(s->easy,CURLINFO_OS_ERRNO,&err))
        TRANSFER_EVENT(s,"SOCKET_ERRNO",(int)err);
#ifdef __vita__
    TRANSFER_EVENT(s,"HEAP_ON_ERROR",mallinfo().uordblks);
#endif
    s->tcp_connected=tcp_ok&&tcp>0;
    return s->tls&&s->tcp_connected&&tls_ok&&tls==0;
}
static int log_tls_version(VinetHttps *s){
    struct curl_tlssessioninfo *info=NULL;
    if(!curl_easy_getinfo(s->easy,CURLINFO_TLS_SSL_PTR,&info)&&info&&
       info->backend==CURLSSLBACKEND_MBEDTLS&&info->internals){
        const char *ver=mbedtls_ssl_get_version(info->internals);
        if(ver){int v=!strcmp(ver,"TLSv1.3")?13:!strcmp(ver,"TLSv1.2")?12:0;TRANSFER_EVENT(s,"NEGOTIATED",v);return v;}
    }
    return 0;
}
static bool step(VinetHttps *s) {
    if(stopping(s))return false;
    int running=0;CURLMcode m=curl_multi_perform(s->multi,&running);
    if(m){TRANSFER_EVENT(s,"MULTI",m);s->done=true;return false;}
    int remain=0;CURLMsg *msg;
    while((msg=curl_multi_info_read(s->multi,&remain))!=NULL)if(msg->msg==CURLMSG_DONE) {
        TRANSFER_EVENT(s,"RESULT",msg->data.result);
        if(msg->data.result!=CURLE_OK&&!stopping(s)){
            bool stalled=log_connect_stages(s);
            s->handshake_stalled=msg->data.result==CURLE_OPERATION_TIMEDOUT&&stalled;
            s->ssl_connect_error=msg->data.result==CURLE_SSL_CONNECT_ERROR;
        }
        s->retryable=transient_curl(msg->data.result);s->done=true;
#ifdef VINET_UI_0619_RELEASE
        if(s->extended&&!stopping(s))TRANSFER_EVENT(s,"COMPRESSED_AT_LOSS",(int)s->ring.len);
#endif
    }
    if(!running)s->done=true;
    return true;
}
static bool wait_io(VinetHttps *s) {
    int nfds=0;
    CURLMcode m=curl_multi_poll(s->multi,NULL,0,100,&nfds);
    if(m){TRANSFER_EVENT(s,"POLL",m);return false;}
    if(s->polls<INT_MAX)s->polls++;
    if(nfds>0&&s->poll_ready<INT_MAX)s->poll_ready++;
    return true;
}
static VinetHttps *open_transport_round(const char *url,const atomic_bool *cancel,
                            void (*sink)(const char *,int),const char **headers,unsigned *header_len,bool *retryable,unsigned round,unsigned type,unsigned stalled_profile,unsigned receive_stage,bool socket_allowed,bool segment_mode,unsigned segment_profile) {
    if(retryable)*retryable=false;
    if(!url||!cancel||!headers||!header_len||vinet_url_type(url,VINET_URL_CAP)!=type)return NULL;
    /* The additional 48 KiB live inside the existing fixed newlib heap,
       not an enlarged BG process budget. Allocation fallback is normal. */
    size_t cap=receive_stage?RECOVERY_BODY:BODY_MAX;
    VinetHttps *s=calloc(1,sizeof(*s)+cap);
    if(!s&&cap!=BODY_MAX){cap=BODY_MAX;s=calloc(1,sizeof(*s)+cap);}
    if(!s){if(sink)sink(type==2?"RADIO_TLS_ALLOC":"RADIO_HTTP_CURL_ALLOC",-1);return NULL;}
    s->cancel=cancel;s->event=sink;s->tls=type==2;
    s->ring=(VinetStreamRing){.data=s->body,.cap=cap};s->receive_stage=receive_stage>2?2:receive_stage;
    s->tune_socket=s->receive_stage>=2&&socket_allowed;
    s->segment_mode=segment_mode;
    s->segment_profile=segment_mode?(segment_profile>2?2:segment_profile):0;
    if(s->receive_stage){TRANSFER_EVENT(s,"RECEIVE_STAGE",(int)s->receive_stage);TRANSFER_EVENT(s,"BODY_CAPACITY",(int)cap);}
    CURLcode code=curl_global_init(CURL_GLOBAL_DEFAULT);TRANSFER_EVENT(s,"GLOBAL",code);
    if(code)goto fail;
    s->global=true;char current[VINET_URL_CAP];memcpy(current,url,strlen(url)+1);
    const uint64_t started=now_ms();
    uint64_t deadline=started+(round>1?RETRY_START_MS:START_MS);
    TRANSFER_EVENT(s,"OPEN_ROUND",(int)round);

    unsigned hop=0;
    /* A short-body stall after verified TLS 1.3 may be transport-specific.
       Try verified TLS 1.2 next time, and vice versa after a TLS 1.2 stall.
       The override is per playback token, not a global trust/profile change. */
    bool recovery=stalled_profile==12||stalled_profile==13;
    bool compat=s->tls&&(recovery?stalled_profile==13:!strcmp(compat_url,url)),alternate_used=false,initial_stall=false,force_dns=false;
    if(s->tls&&recovery)TRANSFER_EVENT(s,"BODY_RECOVERY_PROFILE",compat?12:13);
    while(hop<=REDIRECT_MAX&&!stopping(s)) {
        uint64_t now=now_ms();if(now>=deadline){s->retryable=true;break;}
        s->tls=vinet_url_type(current,VINET_URL_CAP)==2;
        VinetTlsHints *hints=s->tls?&tls_hints:&http_hints;
        char origin[VINET_TLS_ORIGIN_CAP]={0};
        VinetTlsHint *hint=origin_key(current,origin)?vinet_tls_hint_find(hints,origin,now):NULL;
        bool known_modern=hint&&hint->version==13;
        unsigned timeout=(unsigned)(deadline-now);
        unsigned limit=round>1&&!alternate_used?RETRY_CONNECT_MS:CONNECT_MS;
        /* Plain HTTP has no TLS negotiation to wait for. Allow one short
           attempt, then fresh DNS and a longer attempt in the same round. */
        if(!s->tls)limit=force_dns||round>1?CONNECT_MS:5000;
        if(timeout>limit)timeout=limit;
        if(!begin(s,current,timeout,compat,force_dns)){
            if(!s->tls&&s->retryable&&!force_dns&&!stopping(s)&&deadline>now_ms()+2000u){
                force_dns=true;TRANSFER_EVENT(s,"ENDPOINT_FRESH_DNS",1);
                reset_transfer(s);continue;
            }
            goto fail;
        }
        uint64_t header_deadline=deadline;
        if(!s->tls&&now_ms()+limit<header_deadline)header_deadline=now_ms()+limit;
        while(!s->header_done&&!s->done&&!stopping(s)&&now_ms()<header_deadline) {
            if(!step(s))goto fail;
            if(!s->header_done&&!s->done&&!wait_io(s))goto fail;
        }
        if(!s->header_done||stopping(s)||now_ms()>=header_deadline){
            if(!stopping(s)&&now_ms()>=header_deadline){
                /* Keep a concrete terminal result (e.g. cert rejection)
                   terminal, even near the overall deadline. */
                if(!s->done){s->retryable=true;TRANSFER_EVENT(s,"START_TIMEOUT",-1);log_connect_stages(s);}
            }
            /* Try a smaller peer-advertised TCP segment only after a
               connected socket stalls. This is a path-MTU hypothesis,
               not a change to the codec, TLS trust or system settings. */
            if(s->segment_mode&&s->tcp_connected&&s->retryable&&!stopping(s)&&s->segment_profile<2){
                ++s->segment_profile;
                TRANSFER_EVENT(s,"MSS_NEXT_PROFILE",(int)s->segment_profile);
            }
            /* A pinned, previously authenticated address may have stopped
               responding. Try native DNS once, within this same deadline.
               Never repeat on certificate failures or cancelled requests. */
            if(s->endpoint_reused&&(s->retryable||s->handshake_stalled)&&!stopping(s)){
                vinet_tls_hint_forget_address(hints,origin,s->endpoint,now_ms());
                if(!force_dns&&deadline>now_ms()+2000u){
                    force_dns=true;TRANSFER_EVENT(s,"ENDPOINT_FRESH_DNS",1);
                    reset_transfer(s);continue;
                }
            }
            else if(s->endpoint_reused&&!stopping(s)&&!s->retryable){
                /* Authentication/other terminal failures stay terminal;
                   do not keep pinning that IP on future manual attempts. */
                vinet_tls_hint_forget_address(hints,origin,s->endpoint,now_ms());
                TRANSFER_EVENT(s,"ENDPOINT_INVALIDATED",1);
            }
            if(!s->tls&&s->retryable&&!force_dns&&!stopping(s)&&deadline>now_ms()+2000u){
                force_dns=true;TRANSFER_EVENT(s,"ENDPOINT_FRESH_DNS",1);
                reset_transfer(s);continue;
            }
            /* Verified TLS 1.3 already worked on this same origin. On
               its first stalled handshake, return to the producer so
               SceNet, sockets and DNS resources are recreated before
               retry. The ordinary 7 s reconnect interval is retained. */
            if(round==1&&!hop&&!compat&&known_modern&&s->handshake_stalled&&!stopping(s)){
                s->retryable=true;TRANSFER_EVENT(s,"FRESH_RETRY",1);goto fail;
            }
            /* One bounded alternate negotiation, only on a stalled TLS
               handshake (or a generic TLS negotiation error when a
               previously working TLS 1.2 hint may have become stale).
               A certificate/hostname error never enters this branch. */
            if(!alternate_used&&!stopping(s)&&now_ms()<deadline&&
               (s->handshake_stalled||(compat&&s->ssl_connect_error))){
                initial_stall=s->handshake_stalled;alternate_used=true;compat=!compat;
                TRANSFER_EVENT(s,"COMPAT_RETRY",compat?12:13);
                reset_transfer(s);
                continue;
            }
            /* A server may require TLS 1.3. If modern negotiation had
               timed out, a TLS 1.2 protocol failure does not make the
               original temporary failure terminal. Authentication errors
               are a distinct curl result and still fail closed. */
            if(alternate_used&&initial_stall&&compat&&s->ssl_connect_error)s->retryable=true;
            goto fail;
        }
        TRANSFER_EVENT(s,"HTTP_STATUS",(int)s->status);
        int version=s->tls?log_tls_version(s):0;
        s->negotiated=(unsigned)version;
        if(s->status==200) {
            TRANSFER_EVENT(s,"HEADER_WAIT_MS",(int)(now_ms()-started));
            if(origin[0]&&((!s->tls&&s->endpoint[0])||version==12||version==13)){
                vinet_tls_hint_verified(hints,origin,s->endpoint,version,now_ms(),s->endpoint_reused);
                event(s,s->tls?"RADIO_TLS_ENDPOINT_VERIFIED":"RADIO_HTTP_CURL_ENDPOINT_READY",version);
            }
            *headers=s->headers;*header_len=(unsigned)s->hn;
            if(s->tls&&!hop&&!recovery){
                if(compat)memcpy(compat_url,url,strlen(url)+1);
                else if(!strcmp(compat_url,url))compat_url[0]=0;
            }
#ifdef __vita__
            TRANSFER_EVENT(s,"HEAP_CONNECTED",mallinfo().uordblks);
#endif
            return s;
        }
        s->retryable=s->status==408||s->status==429||(s->status>=500&&s->status<=599);
        if(s->status!=301&&s->status!=302&&s->status!=303&&s->status!=307&&s->status!=308)goto fail;
        char *next=NULL;
        if(hop==REDIRECT_MAX||curl_easy_getinfo(s->easy,CURLINFO_REDIRECT_URL,&next)){
            TRANSFER_EVENT(s,"REDIRECT_REJECT",-1);goto fail;
        }
        unsigned next_type=vinet_url_type(next,VINET_URL_CAP);
        if(!next_type||(s->tls&&next_type!=2)){
            TRANSFER_EVENT(s,"REDIRECT_REJECT",-1);goto fail;
        }
        memcpy(current,next,strlen(next)+1);TRANSFER_EVENT(s,"REDIRECT",(int)(++hop));
        reset_transfer(s);
        /* A different redirect target should negotiate normally. Never
           apply the original URL's learned compatibility mode to it. */
        compat=next_type==2&&recovery&&stalled_profile==13;force_dns=false;
    }

fail:
    if(retryable)*retryable=s->retryable&&!stopping(s);
    vinet_https_close(s);return NULL;
}
VinetHttps *vinet_https_open_round(const char *url,const atomic_bool *cancel,
                            void (*sink)(const char *,int),const char **headers,unsigned *header_len,bool *retryable,unsigned round){
    return open_transport_round(url,cancel,sink,headers,header_len,retryable,round,2,0,0,false,false,0);
}
VinetHttps *vinet_http_open_round(const char *url,const atomic_bool *cancel,
                            void (*sink)(const char *,int),const char **headers,unsigned *header_len,bool *retryable,unsigned round){
    return open_transport_round(url,cancel,sink,headers,header_len,retryable,round,1,0,0,false,false,0);
}
VinetHttps *vinet_transport_open_recovery(const char *url,const atomic_bool *cancel,
                            void (*sink)(const char *,int),const char **headers,unsigned *header_len,bool *retryable,unsigned round,unsigned stalled_profile){
    unsigned type=vinet_url_type(url,VINET_URL_CAP);
    if(!type){if(retryable)*retryable=false;return NULL;}
    return open_transport_round(url,cancel,sink,headers,header_len,retryable,round,type,stalled_profile,0,false,false,0);
}
VinetHttps *vinet_transport_open_receive_profile(const char *url,const atomic_bool *cancel,
                            void (*sink)(const char *,int),const char **headers,unsigned *header_len,bool *retryable,
                            unsigned round,unsigned stalled_profile,unsigned receive_stage,bool socket_allowed){
    unsigned type=vinet_url_type(url,VINET_URL_CAP);
    if(!type){if(retryable)*retryable=false;return NULL;}
    return open_transport_round(url,cancel,sink,headers,header_len,retryable,round,type,stalled_profile,receive_stage,socket_allowed,false,0);
}
VinetHttps *vinet_transport_open_segment_profile(const char *url,const atomic_bool *cancel,
                            void (*sink)(const char *,int),const char **headers,unsigned *header_len,bool *retryable,
                            unsigned round,unsigned stalled_profile,unsigned segment_stage){
    unsigned type=vinet_url_type(url,VINET_URL_CAP);
    if(!type){if(retryable)*retryable=false;return NULL;}
    return open_transport_round(url,cancel,sink,headers,header_len,retryable,round,type,stalled_profile,0,false,true,segment_stage);
}
/* Non-consuming diagnostics. No literal address, audio, metadata or TLS bytes
 * are logged, and recv(MSG_PEEK) does not take data away from curl. Called
 * only after a timeout, just before the connection is discarded. */
static void log_receive_stall(VinetHttps *s){
    TRANSFER_EVENT(s,"POLL_COUNT",(int)s->polls);
    TRANSFER_EVENT(s,"POLL_READY",(int)s->poll_ready);
    curl_socket_t fd=CURL_SOCKET_BAD;
    if(!curl_easy_getinfo(s->easy,CURLINFO_ACTIVESOCKET,&fd)&&fd!=CURL_SOCKET_BAD){
        int n=0;socklen_t len=sizeof(n);
        int rc=getsockopt(fd,SOL_SOCKET,SO_RCVBUF,&n,&len);
        TRANSFER_EVENT(s,"STALL_RCVBUF",rc==0?n:-1);
#if defined(MSG_PEEK) && defined(MSG_DONTWAIT)
        unsigned char unused;
        ssize_t got=recv(fd,&unused,1,MSG_PEEK|MSG_DONTWAIT);
        int e=got<0?errno:0;
        TRANSFER_EVENT(s,"STALL_SOCKET_PEEK",(int)got);
        TRANSFER_EVENT(s,"STALL_SOCKET_ERRNO",e);
#endif
    }
    if(s->tls){
        struct curl_tlssessioninfo *info=NULL;
        if(!curl_easy_getinfo(s->easy,CURLINFO_TLS_SSL_PTR,&info)&&info&&
           info->backend==CURLSSLBACKEND_MBEDTLS&&info->internals){
            TRANSFER_EVENT(s,"STALL_TLS_PENDING",(int)mbedtls_ssl_get_bytes_avail(info->internals));
            TRANSFER_EVENT(s,"STALL_TLS_CHECK_PENDING",mbedtls_ssl_check_pending(info->internals));
        }
    }
}
static void mark_early_stall(VinetHttps *s){
    s->early_stall_profile=s->tls?s->negotiated:1;
    if(s->early_stall_profile)TRANSFER_EVENT(s,"EARLY_BODY_STALL",(int)s->early_stall_profile);
}
bool vinet_transport_prefill(VinetHttps *s){
    if(!s||stopping(s))return false;
    if(!s->receive_stage||s->ring.cap<RECOVERY_BODY)return true;
    const uint64_t deadline=now_ms()+PREFILL_MAX_MS;
    uint64_t idle=now_ms()+PREFILL_IDLE_MS;size_t before=s->ring.len;
    while(s->ring.len<RECOVERY_PREFILL&&!s->done&&!stopping(s)){
        if(s->paused)break; /* conservative; normally capacity guarantees room */
        if(!step(s))return false;
        uint64_t now=now_ms();
        if(s->ring.len!=before){before=s->ring.len;idle=now+PREFILL_IDLE_MS;}
        if(s->ring.len>=RECOVERY_PREFILL||s->done)break;
        if(now>=idle){
            TRANSFER_EVENT(s,"PREFILL_STALL",(int)s->ring.len);
            log_receive_stall(s);mark_early_stall(s);
            return false;
        }
        if(now>=deadline)break; /* slow but progressing: allow normal decode */
        if(!wait_io(s))return false;
    }
    TRANSFER_EVENT(s,"PREFILL_BYTES",(int)(s->ring.len));
    return !stopping(s);
}
#ifdef VINET_UI_0619_RELEASE
/* A healthy segment arms one immediate same-endpoint retry. The old
   socket is destroyed before creating a new one, but the caller-owned ring
   and PCM queue survive. No duplicate transport heap or additional thread.
   Native DNS can block; only perform the fast path on a cached address. */
void vinet_transport_enable_fast(VinetHttps *s){
    if(s&&!s->fast_boundary&&!s->done){s->fast_enabled=true;s->fast_used=false;}
}
bool vinet_transport_fast_used(const VinetHttps *s){return s&&s->fast_used;}
static void fast_start(VinetHttps *s){
    if(!s||!s->extended||!s->done||!s->retryable||!s->fast_enabled||s->fast_used||s->fast_boundary||stopping(s)||!s->easy)return;
    char *effective=NULL,url[VINET_URL_CAP];
    if(curl_easy_getinfo(s->easy,CURLINFO_EFFECTIVE_URL,&effective)||!effective||!vinet_url_type(effective,VINET_URL_CAP))return;
    size_t n=strlen(effective);if(n>=sizeof(url))return;memcpy(url,effective,n+1);
#ifdef __vita__
    char origin[VINET_TLS_ORIGIN_CAP]={0};
    VinetTlsHint *hint=origin_key(url,origin)?vinet_tls_hint_find(s->tls?&tls_hints:&http_hints,origin,now_ms()):NULL;
    if(!vinet_tls_hint_address(hint,now_ms())){
        if(!origin[0]||!s->endpoint[0]||s->status!=200||(s->tls&&s->negotiated!=12&&s->negotiated!=13))return;
        /* This exact address served our authenticated/HTTP connection until
           the failure. One trial is safe; the full retry resolves afresh. */
        vinet_tls_hint_verified(s->tls?&tls_hints:&http_hints,origin,s->endpoint,s->negotiated,now_ms(),false);
    }
#endif
    VinetStreamRing saved=s->ring;
    uint64_t received=s->received,delivered=s->delivered;
    bool compat=s->tls&&s->negotiated==12;
    s->fast_used=true;s->fast_enabled=false;
    TRANSFER_EVENT(s,"FAST_BEGIN_BYTES",(int)saved.len);
    reset_transfer(s);
    s->ring=saved;s->received=received;s->delivered=delivered;
    s->old_remaining=saved.len;s->fast_boundary=true;s->fast_deadline=now_ms()+10000u;
    if(!begin(s,url,10000u,compat,false)){
        /* Continue draining the old epoch even on allocation/DNS failure. */
        s->done=true;s->fast_boundary=false;
        TRANSFER_EVENT(s,"FAST_OPEN_FAILED",1);
    }
}
bool vinet_transport_take_reconnected(VinetHttps *s,const char **headers,unsigned *header_len){
    if(!s||!headers||!header_len||!s->fast_boundary||s->old_remaining||stopping(s))return false;
    while(!s->header_done&&!s->done&&!stopping(s)&&now_ms()<s->fast_deadline){
        if(!step(s)||(!s->header_done&&!s->done&&!wait_io(s)))break;
    }
    if(!s->header_done||s->status!=200||stopping(s)||(s->done&&!s->ring.len)){
        TRANSFER_EVENT(s,"FAST_HEADER_FAILED",(int)s->status);
        return false;
    }
    s->fast_boundary=false;
    s->negotiated=s->tls?(unsigned)log_tls_version(s):0;
    *headers=s->headers;*header_len=(unsigned)s->hn;
    TRANSFER_EVENT(s,"FAST_RECOVERED_BYTES",(int)s->ring.len);
    return true;
}
#endif
/* A cooperative read-ahead pump on the same serialized producer, only when
 * PCM back-pressure would otherwise leave the socket unattended. No thread,
 * no extra stack; cap and curl pause semantics bound compressed storage. */
void vinet_transport_pump(VinetHttps *s){
#ifdef VINET_UI_0619_RELEASE
    fast_start(s);
#endif
    if(!s||s->done||stopping(s)||(!s->extended&&(!s->receive_stage||s->ring.cap<RECOVERY_BODY))||
       s->ring.cap-s->ring.len<BODY_MAX)return;
    if(s->paused){
        if(!s->extended)return;
        s->paused=false;s->resumes++;
        CURLcode c=curl_easy_pause(s->easy,CURLPAUSE_CONT);
        if(c){TRANSFER_EVENT(s,"RESUME",c);s->done=true;return;}
    }
    if(!s->paused)(void)step(s);
#ifdef VINET_UI_0619_RELEASE
    fast_start(s);
#endif
}
#ifdef VINET_UI_0615_RELEASE
/* Caller owns the exact-size memblock. Header processing can already have
   received body bytes: move them into the new ring in original order. */
bool vinet_transport_attach_buffer(VinetHttps *s,void *memory,size_t bytes){
    if(!s||!memory||bytes<128u*1024u||s->extended||s->ring.len>bytes)return false;
    size_t n=s->ring.len;
    (void)vinet_ring_read(&s->ring,memory,n);
    s->ring=(VinetStreamRing){.data=memory,.cap=bytes,.len=n};
    s->extended=true;
    TRANSFER_EVENT(s,"COMPRESSED_CAPACITY",(int)bytes);
    return true;
}
unsigned vinet_transport_buffered(const VinetHttps *s){return s?(unsigned)s->ring.len:0;}
uint64_t vinet_transport_received(const VinetHttps *s){return s?s->received:0;}
/* Build a bounded initial reserve without waiting minutes for a live
   server to fill a 2 MiB queue. Faster servers may fill it opportunistically
   while PCM back-pressure is active; all bytes are retained in order. */
void vinet_transport_stream_prefill(VinetHttps *s){
    if(!s||!s->extended)return;
#ifdef VINET_UI_0619_RELEASE
    unsigned kib=(unsigned)(s->ring.cap/1024u);
    unsigned limit=kib<=128?4000u:kib<=256?3000u:kib<=512?5000u:8000u;
    size_t target=kib<=128?s->ring.cap/2:s->ring.cap*3/4;
    uint64_t deadline=now_ms()+limit;
    TRANSFER_EVENT(s,"COMPRESSED_TARGET",(int)target);
    TRANSFER_EVENT(s,"COMPRESSED_PREFILL_LIMIT_MS",(int)limit);
#else
    uint64_t deadline=now_ms()+4000u;
    size_t target=s->ring.cap/2;
    if(target>128u*1024u)target=128u*1024u;
#endif
    while(!stopping(s)&&!s->done&&s->ring.len<target&&now_ms()<deadline){
        vinet_transport_pump(s);
        if(s->done||s->paused||s->ring.len>=target)break;
        if(!wait_io(s))break;
    }
    TRANSFER_EVENT(s,"COMPRESSED_PREFILL",(int)s->ring.len);
}
#endif
unsigned vinet_transport_early_stall_profile(const VinetHttps *s){
    return s?s->early_stall_profile:0;
}
VinetHttps *vinet_https_open_retry(const char *url,const atomic_bool *cancel,
                            void (*sink)(const char *,int),const char **headers,unsigned *header_len,bool *retryable){
    return vinet_https_open_round(url,cancel,sink,headers,header_len,retryable,1);
}
VinetHttps *vinet_https_open(const char *url,const atomic_bool *cancel,
                            void (*sink)(const char *,int),const char **headers,unsigned *header_len){
    return vinet_https_open_retry(url,cancel,sink,headers,header_len,NULL);
}
int vinet_https_read(VinetHttps *s,void *buf,unsigned len) {
    if(!s||!buf||!len)return -1;
    bool early=(!s->tls||s->negotiated)&&s->delivered>0&&s->delivered<EARLY_BYTES;
    uint64_t deadline=now_ms()+(early&&s->tls?EARLY_READ_MS:READ_MS);
    while(!stopping(s)) {
#ifdef VINET_UI_0619_RELEASE
        fast_start(s);
        if(s->fast_boundary){
            if(!s->old_remaining)return 0; /* next epoch must parse fresh ICY/codec */
            if(len>s->old_remaining)len=(unsigned)s->old_remaining;
        }
#endif
        size_t used=s->ring.len;
        if(used){used=vinet_ring_read(&s->ring,buf,len);s->delivered+=used;
#ifdef VINET_UI_0619_RELEASE
            if(s->fast_boundary)s->old_remaining-=used;
#endif
            return (int)used;}
        if(s->done)return 0;
        if(s->paused){s->paused=false;s->resumes++;CURLcode c=curl_easy_pause(s->easy,CURLPAUSE_CONT);
            if(c){TRANSFER_EVENT(s,"RESUME",c);return -1;}}
        if(!step(s))return -1;
        if(s->ring.len>0||s->done)continue;
        if(now_ms()>=deadline){
            TRANSFER_EVENT(s,"READ_TIMEOUT",-1);
            TRANSFER_EVENT(s,"READ_BYTES",(int)(s->delivered>INT_MAX?INT_MAX:s->delivered));
            TRANSFER_EVENT(s,"READ_PAUSES",(int)s->pauses);
            TRANSFER_EVENT(s,"READ_RESUMES",(int)s->resumes);
            log_receive_stall(s);
            if(early)mark_early_stall(s);
            return -1;
        }
        if(!wait_io(s))return -1;
    }
    return -1;
}
