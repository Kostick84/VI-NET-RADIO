#ifndef MOCK_AUDIODEC_H
#define MOCK_AUDIODEC_H
/* Behavioral test declarations, not ARM ABI. */
#include <stdint.h>
#define SCE_AUDIODEC_TYPE_AAC 0x1005u
typedef struct {uint32_t size,totalStreams;} SceAudiodecInitStreamParam;
typedef union {uint32_t size;SceAudiodecInitStreamParam aac;} SceAudiodecInitParam;
typedef struct {uint32_t size,isAdts,ch,samplingRate,isSbr;} SceAudiodecInfoAac;
typedef union {uint32_t size;SceAudiodecInfoAac aac;} SceAudiodecInfo;
typedef struct {uint32_t size;int handle;uint8_t *pEs;uint32_t inputEsSize,maxEsSize;void *pPcm;uint32_t outputPcmSize,maxPcmSize,wordLength;SceAudiodecInfo *pInfo;} SceAudiodecCtrl;
int sceAudiodecInitLibrary(unsigned,SceAudiodecInitParam *);
int sceAudiodecTermLibrary(unsigned);
int sceAudiodecCreateDecoder(SceAudiodecCtrl *,unsigned);
int sceAudiodecDeleteDecoder(SceAudiodecCtrl *);
int sceAudiodecDecode(SceAudiodecCtrl *);
#endif
