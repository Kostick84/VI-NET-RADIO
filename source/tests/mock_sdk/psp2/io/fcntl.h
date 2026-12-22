#ifndef MOCK_FCNTL_H
#define MOCK_FCNTL_H
#include "mock_vita.h"
typedef int SceSSize;
#define SCE_SEEK_SET 0
#define SCE_O_RDONLY 0
#define SCE_O_WRONLY 1
#define SCE_O_CREAT 2
#define SCE_O_APPEND 4
#define SCE_O_EXCL 8
SceUID sceIoOpen(const char*,int,int);
SceSSize sceIoWrite(SceUID,const void*,SceSize);
SceSSize sceIoRead(SceUID,void*,SceSize);
int sceIoClose(SceUID);
int64_t sceIoLseek(SceUID,int64_t,int);
#endif
