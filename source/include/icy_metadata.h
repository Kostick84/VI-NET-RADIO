#ifndef VINET_ICY_METADATA_H
#define VINET_ICY_METADATA_H
#include "stream_info.h"
#include <stddef.h>
#define VINET_ICY_MAX_BYTES (255u*16u)
/* A nonempty well-formed metadata block can update StreamTitle, including
   explicit empty title. Missing/malformed title leaves previous unchanged.
   No guessed legacy charset conversion; invalid UTF-8 bytes become '?'. */
bool vinet_icy_title(const uint8_t *data,size_t size,char out[VINET_TITLE_CAP]);
/* Frame-window estimate from compressed audio bytes and source PCM samples. */
typedef struct { uint64_t bytes, samples; unsigned rate; } VinetBitrate;
unsigned vinet_bitrate_add(VinetBitrate *m,unsigned bytes,unsigned samples,unsigned rate);
#endif
