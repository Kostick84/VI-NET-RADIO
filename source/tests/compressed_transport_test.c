#include "https_transport.h"
#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
static unsigned actual,prefill;
static void log_event(const char *label,int value){
    if(strstr(label,"_COMPRESSED_CAPACITY"))actual=(unsigned)value;
    if(strstr(label,"_COMPRESSED_PREFILL"))prefill=(unsigned)value;
}
int main(int argc,char **argv){
    assert(argc==2);
    const unsigned sizes[]={128,256,512,1024,2048};
    const unsigned payload=4u*1024u*1024u+193u;
    for(unsigned i=0;i<5;i++){
        unsigned cap=sizes[i]*1024u,peak=0,total=0;actual=prefill=0;
        atomic_bool cancel=false;const char *headers=NULL;unsigned hn=0;bool retryable=false;
        VinetHttps *s=vinet_transport_open_segment_profile(argv[1],&cancel,log_event,&headers,&hn,&retryable,1,0,0);
        assert(s&&strstr(headers,"icy-metaint: 113"));
        unsigned char *storage=malloc(cap),out[4093];assert(storage);
        assert(vinet_transport_attach_buffer(s,storage,cap)&&actual==cap);
        vinet_transport_stream_prefill(s);
        assert(prefill<=cap);
        for(unsigned j=0;j<500&&vinet_transport_buffered(s)<cap-16384u;j++){
            vinet_transport_pump(s);
            struct timespec t={.tv_nsec=2000000};nanosleep(&t,NULL);
        }
        peak=vinet_transport_buffered(s);assert(peak<=cap&&peak>=cap-16384u);
        for(;;){
            int n=vinet_https_read(s,out,sizeof(out));assert(n>=0);
            if(!n)break;
            for(int j=0;j<n;j++)assert(out[j]==(unsigned char)((total+(unsigned)j)%251u));
            total+=(unsigned)n;assert(total<=payload);
            vinet_transport_pump(s);
            unsigned fill=vinet_transport_buffered(s);assert(fill<=cap);
            if(fill>peak)peak=fill;
        }
        assert(total==payload&&vinet_transport_received(s)==payload);
        atomic_store(&cancel,true);
        assert(vinet_https_read(s,out,sizeof(out))<0);
        vinet_https_close(s);free(storage);
        printf("PASS %s: %u KiB capacity, %u bytes peak; %u ordered bytes, cancellation\n",argv[1],sizes[i],peak,total);
    }
}
