#include "mp3_decoder.h"
#include <limits.h>
#include <string.h>
/* Vendor the unmodified upstream CC0 minimp3.h and LICENSE.
   Use scalar MP3-only implementation for the first hardware test. */
#define MINIMP3_ONLY_MP3
#define MINIMP3_NO_SIMD
#define MINIMP3_IMPLEMENTATION
#include "minimp3.h"
static mp3dec_t decoder;
_Static_assert(MINIMP3_MAX_SAMPLES_PER_FRAME==VINET_MP3_PCM_SAMPLES,
               "Unexpected minimum MP3 PCM capacity");
void vinet_mp3_decoder_reset(void)
{
    memset(&decoder,0,sizeof(decoder));
    mp3dec_init(&decoder);
}
int vinet_mp3_decoder_frame(const uint8_t *input,size_t available,
                            const VinetMp3Header *expected,
                            int16_t *dst,size_t sample_capacity)
{
    if(!input||!expected||!dst||sample_capacity<VINET_MP3_PCM_SAMPLES||
       available<4||available>(size_t)INT_MAX) return -1;
    VinetMp3Header actual;
    if(!vinet_mp3_header(input,&actual)||actual.bytes!=expected->bytes||
       actual.rate!=expected->rate||actual.channels!=expected->channels||
       actual.bytes>available) return -1;
    mp3dec_frame_info_t info={0};
    /* Producer has already identified the exact complete frame. Do not
       include a partial next header: minimp3 may otherwise seek/resync
       and reset its Layer III bit reservoir at a network chunk boundary. */
    int samples=mp3dec_decode_frame(&decoder,input,(int)expected->bytes,dst,&info);
    if(info.frame_offset!=0||info.frame_bytes!=(int)expected->bytes||
       info.hz!=(int)expected->rate||info.channels!=(int)expected->channels||
       info.layer!=3||samples<0||samples>1152) return -1;
    return samples;
}
