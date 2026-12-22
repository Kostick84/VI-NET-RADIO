#include "diagnostic.h"
#include "frame_pacing.h"
#include <assert.h>
#include <stdlib.h>
#include <stdio.h>
#include <string.h>
int main(void)
{
    size_t pixels=VINET_WIDTH*VINET_HEIGHT;
    uint32_t *stage=malloc(pixels*sizeof(*stage));
    uint32_t *packed=malloc((pixels+2)*sizeof(*packed));
    const unsigned pitch=1024;
    uint32_t *padded=malloc(((size_t)pitch*VINET_HEIGHT+2)*sizeof(*padded));
    assert(stage&&packed&&padded);
    diagnostic_draw_system(stage,VINET_WIDTH,true,2,1);
    packed[0]=packed[pixels+1]=0xdeadbeefu;
    assert(diagnostic_copy_system(packed+1,VINET_WIDTH,stage));
    assert(!memcmp(stage,packed+1,pixels*sizeof(*stage)));
    assert(packed[0]==0xdeadbeefu&&packed[pixels+1]==0xdeadbeefu);
    for(size_t i=0;i<(size_t)pitch*VINET_HEIGHT+2;++i)padded[i]=0xdeadbeefu;
    assert(diagnostic_copy_system(padded+1,pitch,stage));
    for(size_t y=0;y<VINET_HEIGHT;++y){
        assert(!memcmp(padded+1+y*pitch,stage+y*VINET_WIDTH,VINET_WIDTH*sizeof(*stage)));
        for(unsigned x=VINET_WIDTH;x<pitch;++x)assert(padded[1+y*pitch+x]==0xdeadbeefu);
    }
    assert(padded[0]==0xdeadbeefu&&padded[(size_t)pitch*VINET_HEIGHT+1]==0xdeadbeefu);
    assert(!diagnostic_copy_system(padded,959,stage));
    assert(!diagnostic_copy_system(padded,2049,stage));
    assert(!diagnostic_copy_system(NULL,VINET_WIDTH,stage));
    assert(vinet_frame_next(1000,1100,VINET_FRAME_20_US)==51000);
    assert(vinet_frame_next(1000,51000,VINET_FRAME_20_US)==101000);
    assert(vinet_frame_next(1000,501000,VINET_FRAME_20_US)==551000);
    assert(vinet_frame_next(1000,1001,VINET_FRAME_15_US)==67667);
    assert(vinet_frame_next(1000,67667,VINET_FRAME_15_US)==134334);
    assert(vinet_frame_next(1000,501000,VINET_FRAME_15_US)==567667);
    assert(vinet_frame_toggle(VINET_FRAME_15_US)==VINET_FRAME_20_US);
    assert(vinet_frame_toggle(VINET_FRAME_20_US)==VINET_FRAME_15_US);
    assert(vinet_frame_fps(VINET_FRAME_15_US)==15 && vinet_frame_fps(VINET_FRAME_20_US)==20);
#ifdef VINET_BG_CLIENT
    static VinetPlaylist p;
    p.count=32;p.selected=12;p.top=8;
    for(unsigned i=0;i<p.count;i++){snprintf(p.items[i].name,sizeof(p.items[i].name),"Example station %u",i);p.items[i].type=i==17?2:1;}
    diagnostic_playlist_view(&p,12,VINET_LIST_USER);
    diagnostic_draw_system(stage,VINET_WIDTH,true,2,1);
    assert(diagnostic_copy_system(padded+1,pitch,stage));
    for(unsigned y=0;y<VINET_HEIGHT;y++)assert(!memcmp(padded+1+y*pitch,stage+y*VINET_WIDTH,VINET_WIDTH*sizeof(*stage)));
    p.selected=17;p.top=12;
    diagnostic_draw_system(stage,VINET_WIDTH,true,2,1);
    assert(diagnostic_copy_system(padded+1,pitch,stage));
    diagnostic_playlist_view(NULL,-1,VINET_LIST_ERROR);
    VinetStreamInfo info={.codec=VINET_CODEC_AAC,.sample_rate=44100,.bitrate_kbps=96,.channels=2,.title="Артист - Песня"};
    assert(diagnostic_stream_view(&info));
    assert(!diagnostic_stream_view(&info));
    diagnostic_draw_system(stage,VINET_WIDTH,true,2,1);
    assert(diagnostic_copy_system(padded+1,pitch,stage));
    memset(&info,0,sizeof(info));
    assert(diagnostic_stream_view(&info));
#endif
    free(stage);free(packed);free(padded);
    puts("PASS: packed staging copy, padded pitch unchanged, guard pixels preserved, invalid pitches refused, 15/20FPS scheduling and no catch-up burst after stalls.");
}
