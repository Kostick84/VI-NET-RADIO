#ifndef VINET_PCM_PROBE_H
#define VINET_PCM_PROBE_H
#include <stdint.h>
#include <stddef.h>
/* Give the background service a 42.7 ms block instead of 21.3 ms.
   The already-tested local MAIN/BGM routing diagnostic keeps 1024. */
#ifdef VINET_BG_SERVICE
#define VINET_PCM_FRAMES 2048
#else
#define VINET_PCM_FRAMES 1024
#endif
enum { VINET_PCM_RATE=48000,VINET_PCM_CHANNELS=2,
       VINET_PCM_PEAK=5400,VINET_PCM_RAMP=480 };
typedef struct { uint32_t phase; unsigned ramp; } VinetPcm;
void vinet_pcm_generate(VinetPcm *s,int16_t *samples,size_t frames);
#endif
