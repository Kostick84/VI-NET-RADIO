#include "mp3_stream.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
int main(void){
    VinetMp3Header h={0};
    assert(vinet_mp3_header((uint8_t[]){0xff,0xfb,0x90,0x64},&h));
    assert(h.bytes==417&&h.rate==44100&&h.kbps==128&&h.channels==2);
    assert(vinet_mp3_header((uint8_t[]){0xff,0xfb,0x96,0xc4},&h));
    assert(h.bytes==385&&h.rate==48000&&h.channels==1);
    assert(vinet_mp3_header((uint8_t[]){0xff,0xfa,0xea,0x04},&h));
    assert(h.bytes==1441&&h.rate==32000&&h.kbps==320);
    assert(!vinet_mp3_header((uint8_t[]){0xff,0xf3,0x90,0x64},&h));
    assert(!vinet_mp3_header((uint8_t[]){0xff,0xfb,0x00,0x64},&h));
    assert(!vinet_mp3_header((uint8_t[]){0xff,0xfb,0xfc,0x64},&h));
    int16_t mono[1152],a[4608],b[4608];
    for(unsigned i=0;i<1152;i++)mono[i]=(int16_t)((i%200)*301-30000);
    const unsigned rates[]={32000,44100,48000};
    for(unsigned i=0;i<3;i++){
        VinetResample one={0},two={0};
        size_t n=vinet_resample48(&one,mono,1152,rates[i],1,a,2304);
        size_t m=vinet_resample48(&two,mono,576,rates[i],1,b,1152);
        m+=vinet_resample48(&two,mono+576,576,rates[i],1,b+2*m,1152);
        assert(n==m && n==(1151u*48000u+rates[i]-1)/rates[i]);
        assert(!memcmp(a,b,n*2*sizeof(int16_t)));
        for(size_t j=0;j<n;j++)assert(a[j*2]==a[j*2+1]);
        assert(vinet_resample48(&one,mono,1152,rates[i],1,a,100)==0);
    }
    int16_t stereo[]={32767,-32768,-32768,32767,1000,-1000};
    VinetResample rs={0};
    assert(vinet_resample48(&rs,stereo,3,48000,2,a,6)==2);
    assert(!memcmp(a,stereo,4*sizeof(int16_t)));
    puts("PASS: MPEG-1 Layer III framing, invalid headers, frame padding and channels, streaming resampling at all supported rates, mono duplication, continuity and capacity guard.");
}
