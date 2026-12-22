#ifndef VINET_AAC_STREAM_H
#define VINET_AAC_STREAM_H
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
typedef struct {unsigned bytes,header_bytes,rate,channels,object_type,blocks;} VinetAdts;
bool vinet_adts_header(const uint8_t *p,size_t n,VinetAdts *h);
bool vinet_adts_supported(const VinetAdts *h);
/* AAC-only resampler; handles actual decoder rate, not the ADTS core rate.
   Streaming state configured per decoded format. */
typedef struct { unsigned phase; int16_t l,r; bool valid; } VinetAacResample;
size_t vinet_aac_resample48(VinetAacResample *s,const int16_t *src,size_t frames,
                             unsigned rate,unsigned channels,int16_t *dst,size_t cap);
#endif
