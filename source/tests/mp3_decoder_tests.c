#include "mp3_decoder.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
int main(int argc,char **argv){
    assert(argc==4);
    unsigned want_rate=(unsigned)atoi(argv[2]),want_channels=(unsigned)atoi(argv[3]);
    FILE *f=fopen(argv[1],"rb");assert(f);
    assert(!fseek(f,0,SEEK_END));
    long len=ftell(f);assert(len>1000&&len<2*1024*1024);
    rewind(f);
    uint8_t *input=malloc((size_t)len);assert(input);
    assert(fread(input,1,(size_t)len,f)==(size_t)len);fclose(f);
    size_t off=0,frames=0,samples=0;int peak=0;uint64_t energy=0;
    int16_t pcm[VINET_MP3_PCM_SAMPLES];
    vinet_mp3_decoder_reset();
    for(;off+4<=(size_t)len;){
        VinetMp3Header h;
        assert(vinet_mp3_header(input+off,&h));
        assert(h.rate==want_rate&&h.channels==want_channels);
        assert(h.bytes<=(size_t)len-off);
        /* Bound input to the real producer's maximum. */
        size_t available=(size_t)len-off;if(available>8192)available=8192;
        int n=vinet_mp3_decoder_frame(input+off,available,&h,pcm,VINET_MP3_PCM_SAMPLES);
        assert(n>=0&&n<=1152);
        for(unsigned i=0;i<(unsigned)n*h.channels;i++){
            int v=pcm[i];if(v<0)v=-v;if(v>peak)peak=v;
            energy+=(uint64_t)v*(unsigned)v;
        }
        off+=h.bytes;frames++;samples+=(unsigned)n;
    }
    assert(off==(size_t)len&&frames>20&&samples>=frames*1000&&peak>100&&energy>1000000);
    printf("PASS: real software-decoded original MP3 fixture: %u Hz, %u ch, %zu frames, %zu PCM samples/ch, peak %d\n",
           want_rate,want_channels,frames,samples,peak);
    free(input);
}
