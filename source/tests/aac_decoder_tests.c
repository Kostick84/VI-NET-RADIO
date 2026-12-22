#include "aac_decoder.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <malloc.h>
static int opens,closes;
static void event(const char *name,int value){
    if(!strcmp(name,"AAC_SW_OPEN")){assert(value==0);opens++;}
    if(!strcmp(name,"AAC_SW_CLOSE"))closes++;
    if(value<0)fprintf(stderr,"%s: %d\n",name,value);
}
int main(int argc,char **argv){
    assert(argc==4);
    unsigned rate=(unsigned)atoi(argv[2]),channels=(unsigned)atoi(argv[3]);
    static uint8_t input[8191];static int16_t pcm[VINET_AAC_PCM_SAMPLES];
    static int16_t out[2304*2];
    for(unsigned attempt=0;attempt<3;attempt++){
        FILE *file=fopen(argv[1],"rb");assert(file);
        unsigned count=0,frames=0;int peak=0;
        VinetAdts h;VinetAacResample rs={0};
        while(fread(input,1,7,file)==7){
            assert(vinet_adts_header(input,7,&h)&&vinet_adts_supported(&h));
            assert(fread(input+7,1,h.bytes-7,file)==h.bytes-7);
            if(!count)assert(vinet_aac_open(&h,event));
            VinetAacOutput fmt;
            int n=vinet_aac_frame(input,h.bytes,&h,pcm,VINET_AAC_PCM_SAMPLES,&fmt);
            assert(n>=0);
            if(n){
                assert(fmt.rate==rate&&fmt.channels==channels);
                for(int i=0;i<n*(int)channels;i++){int v=pcm[i];if(v<0)v=-v;if(v>peak)peak=v;}
                for(unsigned off=0;off<(unsigned)n;){
                    unsigned chunk=(unsigned)n-off;if(chunk>256)chunk=256;
                    size_t m=vinet_aac_resample48(&rs,pcm+off*channels,chunk,rate,channels,out,2304);
                    assert(m>0&&m<=2304);off+=chunk;frames+=(unsigned)m;
                }
            }
            count++;
        }
        assert(feof(file)&&!ferror(file));fclose(file);
        assert(count>3&&peak>100&&frames>3000);
        assert(vinet_aac_close());
        printf("PASS: actual FFmpeg AAC %u Hz / %u ch, %u ADTS frames -> %u PCM frames; peak=%d; reopen=%u\n",rate,channels,count,frames,peak,attempt);
    }
    assert(opens==3&&closes==3);
}
