#include "aac_stream.h"
bool vinet_adts_header(const uint8_t *p,size_t n,VinetAdts *h){
    static const unsigned rates[]={96000,88200,64000,48000,44100,32000,24000,22050,16000,12000,11025,8000,7350};
    if(!p||!h||n<7||p[0]!=0xff||(p[1]&0xf6)!=0xf0)return false;
    unsigned idx=(p[2]>>2)&15;
    if(idx>=sizeof(rates)/sizeof(rates[0]))return false;
    unsigned head=(p[1]&1)?7:9;
    unsigned bytes=((unsigned)(p[3]&3)<<11)|((unsigned)p[4]<<3)|(p[5]>>5);
    if(bytes<=head||bytes>8191)return false;
    *h=(VinetAdts){.bytes=bytes,.header_bytes=head,.rate=rates[idx],
        .channels=((p[2]&1)<<2)|(p[3]>>6),.object_type=(p[2]>>6)+1u,.blocks=(p[6]&3)+1u};
    return true;
}
/* LC ADTS core may carry implicit SBR/PS, which is detected by FFmpeg.
   Reject PCE/multichannel and multi-block frames in this diagnostic. */
bool vinet_adts_supported(const VinetAdts *h){
    return h&&h->object_type==2&&h->blocks==1&&(h->channels==1||h->channels==2)&&
        h->rate>=7350&&h->rate<=96000&&h->bytes>h->header_bytes&&h->bytes<=8191;
}
size_t vinet_aac_resample48(VinetAacResample *s,const int16_t *src,size_t frames,
                             unsigned rate,unsigned ch,int16_t *dst,size_t cap){
    if(!s||!src||!dst||rate<7350||rate>96000||(ch!=1&&ch!=2)||
       frames>2048||s->phase>=rate||
       ((uint64_t)frames*48000u+rate-1u)/rate>cap)return 0;
    size_t n=0;
    for(size_t i=0;i<frames;i++){
        int16_t l=src[i*ch],r=src[i*ch+(ch==2)];
        if(!s->valid){s->valid=true;s->l=l;s->r=r;continue;}
        while(s->phase<48000){
            unsigned f=s->phase;
            if(n==cap)return 0; /* conservative capacity check above */
            dst[2*n]=(int16_t)(((int32_t)s->l*(int32_t)(48000-f)+(int32_t)l*(int32_t)f)/48000);
            dst[2*n+1]=(int16_t)(((int32_t)s->r*(int32_t)(48000-f)+(int32_t)r*(int32_t)f)/48000);
            n++;s->phase+=rate;
        }
        s->phase-=48000;s->l=l;s->r=r;
    }
    return n;
}
