#ifndef VINET_MP3_DECODER_H
#define VINET_MP3_DECODER_H
#include "mp3_stream.h"
#define VINET_MP3_PCM_SAMPLES (1152u*2u)
/* The one network producer owns the persistent Layer III bit reservoir.
   Reset once per connection, never between frames. */
void vinet_mp3_decoder_reset(void);
/* Decode the first validated complete MPEG-1 frame; available may also
   include subsequent bytes. Return samples/channel, 0 for reservoir warmup,
   or -1 for a mismatching/invalid frame. dst must hold 2304 samples. */
int vinet_mp3_decoder_frame(const uint8_t *input,size_t available,
                            const VinetMp3Header *expected,
                            int16_t *dst,size_t sample_capacity);
#endif
