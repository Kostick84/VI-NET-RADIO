#ifndef MOCK_STAT_H
#define MOCK_STAT_H
#include "mock_vita.h"
typedef struct { unsigned st_mode; int64_t st_size; } SceIoStat;
#define SCE_S_ISDIR(m) ((m)==1)
#define SCE_S_ISREG(m) ((m)==2)
int sceIoGetstat(const char*,SceIoStat*);
int sceIoGetstatByFd(SceUID,SceIoStat*);
int sceIoMkdir(const char*,int);
int sceIoRemove(const char*);
int sceIoRename(const char*,const char*);
#endif
