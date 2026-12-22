#include "aac_stream.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
int main(void){
    uint8_t h[]={0xff,0xf1,0x50,0x80,0x02,0x9f,0xfc};
    VinetAdts a={0};assert(vinet_adts_header(h,7,&a)&&a.bytes==20&&a.rate==44100&&a.channels==2&&a.object_type==2&&a.blocks==1&&vinet_adts_supported(&a));
    assert(!vinet_adts_header(h,6,&a));h[1]=0xf3;assert(!vinet_adts_header(h,7,&a));h[1]=0xf1;
    h[2]=0x58;assert(vinet_adts_header(h,7,&a)&&a.rate==24000&&vinet_adts_supported(&a));h[2]=0x50;
    h[6]|=1;assert(vinet_adts_header(h,7,&a)&&a.blocks==2&&!vinet_adts_supported(&a));
    /* Rate conversion uses output format, incl. low rates and downsampling. */
    static int16_t audio[512],dst[4608];
    for(unsigned i=0;i<512;i++)audio[i]=1000;
    for(unsigned rate=8000;rate<=96000;rate*=2){
        VinetAacResample rs={0};
        size_t n=vinet_aac_resample48(&rs,audio,256,rate,2,dst,2304);
        assert(n>0&&n<=1536);
        for(size_t i=0;i<n*2;i++)assert(dst[i]==1000);
    }
    FILE *f=fopen("assets/system/diagnostic.aac","rb");assert(f);unsigned frames=0,bytes=0;
    while(fread(h,1,7,f)==7){
        assert(vinet_adts_header(h,7,&a)&&vinet_adts_supported(&a)&&a.rate==44100&&a.channels==2);
        assert(fseek(f,(long)a.bytes-7,SEEK_CUR)==0);bytes+=a.bytes;frames++;
    }
    assert(feof(f)&&!ferror(f));fclose(f);assert(frames>500&&bytes>100000);
    printf("PASS: bounded ADTS header, supported LC, low core rate accepted for SBR, multi-block rejected, %u frames of real packaged AAC fixture (%u bytes).\n",frames,bytes);
}
