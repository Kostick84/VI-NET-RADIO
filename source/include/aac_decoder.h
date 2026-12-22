#ifndef VINET_AAC_DECODER_H
#define VINET_AAC_DECODER_H
#include "aac_stream.h"
#define VINET_AAC_PCM_SAMPLES 4096u
typedef struct { unsigned rate, channels; } VinetAacOutput;
/* The single radio producer owns all FFmpeg calls; no concurrent use.
   Close is mandatory after every open attempt, including failures. */
bool vinet_aac_open(const VinetAdts *format,void (*event)(const char *,int));
int vinet_aac_frame(const uint8_t *frame,size_t available,const VinetAdts *format,
                    int16_t *dst,size_t cap,VinetAacOutput *output);
bool vinet_aac_close(void);
#endif
