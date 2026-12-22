#include "mp3_stream.h"
bool vinet_mp3_header(const uint8_t p[4],VinetMp3Header *h)
{
    static const unsigned rates[]={44100,48000,32000};
    static const unsigned kbps[]={0,32,40,48,56,64,80,96,112,128,160,192,224,256,320,0};
    if(!p||!h||p[0]!=0xff||(p[1]&0xfe)!=0xfa)return false; /* sync + MPEG1 + Layer III */
    unsigned ri=(p[2]>>2)&3u,bi=p[2]>>4;
    if(ri>=3 || !kbps[bi])return false;
    unsigned rate=rates[ri],len=144000u*kbps[bi]/rate+((p[2]>>1)&1u);
    if(len<24 || len>1441)return false;
    *h=(VinetMp3Header){.bytes=len,.rate=rate,.channels=(p[3]>>6)==3?1u:2u,.kbps=kbps[bi]};
    return true;
}
size_t vinet_resample48(VinetResample *s,const int16_t *src,size_t frames,
                       unsigned rate,unsigned channels,int16_t *dst,size_t cap)
{
    if(!s||!src||!dst||(rate!=32000&&rate!=44100&&rate!=48000)||
       (channels!=1&&channels!=2)||frames>cap/2||s->phase>=48000)return 0;
    size_t n=0;
    for(size_t i=0;i<frames;i++){
        int16_t l=src[i*channels],r=src[i*channels+(channels==2)];
        if(!s->valid){s->valid=true;s->l=l;s->r=r;continue;}
        while(s->phase<48000){
            unsigned f=s->phase;
            dst[2*n]=(int16_t)(((int32_t)s->l*(int32_t)(48000-f)+(int32_t)l*(int32_t)f)/48000);
            dst[2*n+1]=(int16_t)(((int32_t)s->r*(int32_t)(48000-f)+(int32_t)r*(int32_t)f)/48000);
            n++;s->phase+=rate;
        }
        s->phase-=48000;s->l=l;s->r=r;
    }
    return n;
}
