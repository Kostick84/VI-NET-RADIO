#ifndef TEST_MOCK_VITA_H
#define TEST_MOCK_VITA_H
#include <stdint.h>
#include <stddef.h>
typedef int SceUID;
typedef int ScePID;
typedef uint32_t SceUInt32;
typedef unsigned SceSize;
typedef unsigned SceUInt;
typedef int SceBool;
typedef int SceAudioOutPortType;
#define SCE_TRUE 1
#define SCE_FALSE 0
#define SCE_AUDIO_OUT_ERROR_BUSY 0x80260002u
typedef int (*SceKernelThreadEntry)(SceSize,void *);
typedef enum { SCE_AUDIO_VOLUME_FLAG_L_CH=1,SCE_AUDIO_VOLUME_FLAG_R_CH=2 } SceAudioOutChannelFlag;
enum { SCE_AUDIO_MIN_LEN=64,SCE_AUDIO_MAX_LEN=65472,SCE_AUDIO_OUT_PORT_TYPE_MAIN=0,SCE_AUDIO_OUT_PORT_TYPE_BGM=1,
    SCE_AUDIO_OUT_PORT_MASK_BGM=4,SCE_AUDIO_OUT_CONFIG_TYPE_LEN=0,SCE_AUDIO_OUT_CONFIG_TYPE_FREQ=1,SCE_AUDIO_OUT_CONFIG_TYPE_MODE=2,
    SCE_AUDIO_OUT_MODE_STEREO=1,SCE_AUDIO_VOLUME_0DB=32768,
    SCE_KERNEL_CPU_MASK_SYSTEM=0x80000,SCE_KERNEL_POWER_TICK_DISABLE_AUTO_SUSPEND=1 };
SceUID sceKernelCreateThread(const char *,SceKernelThreadEntry,int,SceSize,SceUInt,int,const void *);
int sceKernelStartThread(SceUID,SceSize,void *);
int sceKernelWaitThreadEnd(SceUID,int *,SceUInt *);
int sceKernelDeleteThread(SceUID);
int sceKernelDelayThread(unsigned);
int sceKernelTryReceiveMsgPipe(SceUID,void *,SceSize,int,void *);
typedef int (*SceKernelCallbackFunction)(int,int,int,void *);
int sceKernelCreateCallback(const char *,unsigned,SceKernelCallbackFunction,void *);
int sceKernelDeleteCallback(SceUID);
int sceKernelDelayThreadCB(unsigned);
int sceKernelRegisterProcessTerminationCallback(ScePID,SceUID);
int sceKernelUnregisterProcessTerminationCallback(ScePID,SceUID);
uint64_t sceKernelGetProcessTimeWide(void);
int64_t sceKernelGetSystemTimeWide(void);
SceUID sceKernelGetProcessId(void);
int sceKernelPowerTick(int);
int sceKernelPowerLock(int);
int sceKernelPowerUnlock(int);
SceBool scePowerIsLowBattery(void);
int scePowerRequestDisplayOff(void);
int sceAppMgrAcquireBgmPort(void);
int sceAppMgrReleaseBgmPort(void);
int sceAudioOutOpenPort(int,int,int,int);
int sceAudioOutSetVolume(int,SceAudioOutChannelFlag,int *);
int sceAudioOutOutput(int,const void *);
int sceAudioOutReleasePort(int);
int sceAudioOutGetAdopt(int);
int sceAudioOutSetAdopt_forUser(int,int,int,int);
int sceAudioOutGetPortVolume_forUser(int);
int sceAudioOutSetPortVolume_forUser(int,unsigned,int);
int sceAudioOutGetRestSample(int);
int sceAudioOutGetConfig(int,int);
#endif
