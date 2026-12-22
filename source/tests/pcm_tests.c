#include "pcm_probe.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
int main(void)
{
    VinetPcm a={0},b={0};
    int16_t x[2*VINET_PCM_FRAMES*2+2],y[2*VINET_PCM_FRAMES*2+2];
    x[0]=x[sizeof(x)/sizeof(*x)-1]=12345;
    y[0]=y[sizeof(y)/sizeof(*y)-1]=12345;
    vinet_pcm_generate(&a,x+1,VINET_PCM_FRAMES*2);
    vinet_pcm_generate(&b,y+1,VINET_PCM_FRAMES);
    vinet_pcm_generate(&b,y+1+VINET_PCM_FRAMES*2,VINET_PCM_FRAMES);
    assert(memcmp(x,y,sizeof(x))==0 && a.phase==b.phase && a.ramp==VINET_PCM_RAMP);
    assert(x[0]==12345 && x[sizeof(x)/sizeof(*x)-1]==12345 && x[1]==0);
    int pos=0,neg=0,peak=0;
    for (unsigned i=0;i<VINET_PCM_FRAMES*2;++i) {
        int v=x[1+i*2];
        assert(v==x[2+i*2] && v>=-VINET_PCM_PEAK && v<=VINET_PCM_PEAK);
        if (v>peak)peak=v;
        if (v>0)++pos;
        if (v<0)++neg;
    }
    assert(pos>0 && neg>0 && peak==VINET_PCM_PEAK);
    puts("PASS: generated stereo PCM, bounded peak, ramp, continuous block phase, guard samples.");
}
