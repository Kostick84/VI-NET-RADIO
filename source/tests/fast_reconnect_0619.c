/* HTTP-only integration test with real host libcurl; TLS stubs abort if used.
 * Firmware TLS backend is covered by package/import checks, not this test. */
#include "https_transport.h"
#include "https_roots.h"
#include <mbedtls/ssl.h>
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
void mbedtls_ssl_conf_ca_cb(mbedtls_ssl_config *c,mbedtls_x509_crt_ca_cb_t f,void *p){(void)c;(void)f;(void)p;abort();}
const char *mbedtls_ssl_get_version(const mbedtls_ssl_context *s){(void)s;abort();}
size_t mbedtls_ssl_get_bytes_avail(const mbedtls_ssl_context *s){(void)s;abort();}
int mbedtls_ssl_check_pending(const mbedtls_ssl_context *s){(void)s;abort();}
int vinet_ca_lookup(void *a,const mbedtls_x509_crt *b,mbedtls_x509_crt **c){(void)a;(void)b;(void)c;abort();}
static int fast_at=-1,recovered=-1;
static void ev(const char *n,int x){
    if(strstr(n,"FAST_BEGIN_BYTES"))fast_at=x;
    if(strstr(n,"FAST_RECOVERED_BYTES"))recovered=x;
}
int main(int argc,char **argv){
    assert(argc==2);
    atomic_bool cancel=false;bool retryable=false;const char *hdr=NULL;unsigned hn=0;
    VinetHttps *s=vinet_http_open_round(argv[1],&cancel,ev,&hdr,&hn,&retryable,1);
    assert(s&&strstr(hdr,"icy-metaint: 113"));
    unsigned char *mem=malloc(128u*1024u),out[4093];assert(mem);
    assert(vinet_transport_attach_buffer(s,mem,128u*1024u));
    vinet_transport_stream_prefill(s);
    vinet_transport_enable_fast(s);
    /* Detect a hard close while the old FIFO still contains playable data. */
    for(unsigned i=0;i<1000&&fast_at<0;i++){
        vinet_transport_pump(s);
        struct timespec t={0,5000000};nanosleep(&t,NULL);
    }
    assert(fast_at>0&&vinet_transport_fast_used(s));
    unsigned total=0;
    for(;;){
        int n=vinet_https_read(s,out,sizeof(out));assert(n>=0);
        if(!n)break;
        for(int i=0;i<n;i++)assert(out[i]=='A');
        total+=(unsigned)n;vinet_transport_pump(s);
    }
    assert(total==81920);
    assert(vinet_transport_take_reconnected(s,&hdr,&hn)&&strstr(hdr,"icy-metaint: 17"));
    assert(recovered>=0);
    total=0;
    for(;;){
        int n=vinet_https_read(s,out,sizeof(out));assert(n>=0);
        if(!n)break;
        for(int i=0;i<n;i++)assert(out[i]=='B');
        total+=(unsigned)n;vinet_transport_pump(s);
    }
    assert(total==49152&&vinet_transport_received(s)==81920+49152);
    atomic_store(&cancel,true);assert(vinet_https_read(s,out,sizeof(out))<0);
    vinet_https_close(s);free(mem);
    printf("PASS: real HTTP hard disconnect; %d old bytes retained, new ICY epoch starts only at FIFO boundary, monotonic byte counters, cancellation.\n",fast_at);
}
