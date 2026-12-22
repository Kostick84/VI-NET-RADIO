#ifndef VINET_MP3_STREAM_H
#define VINET_MP3_STREAM_H
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
typedef struct { unsigned bytes, rate, channels, kbps; } VinetMp3Header;
/* First diagnostic supports MPEG-1 Layer III (32/44.1/48 kHz), not free format. */
bool vinet_mp3_header(const uint8_t p[4],VinetMp3Header *h);
typedef struct { unsigned phase; int16_t l,r; bool valid; } VinetResample;
/* Streaming linear conversion to 48 kHz stereo. Caller supplies >= 2*frames
   stereo output frames (covers all three MPEG-1 rates). */
size_t vinet_resample48(VinetResample *s,const int16_t *src,size_t frames,
                       unsigned rate,unsigned channels,int16_t *dst,size_t capacity);
#endif
