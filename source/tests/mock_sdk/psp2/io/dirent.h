#ifndef MOCK_DIRENT_H
#define MOCK_DIRENT_H
#include "stat.h"
typedef struct { SceIoStat d_stat; char d_name[256]; } SceIoDirent;
SceUID sceIoDopen(const char *);
int sceIoDread(SceUID,SceIoDirent *);
int sceIoDclose(SceUID);
#endif
