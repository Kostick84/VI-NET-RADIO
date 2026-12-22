#ifndef MOCK_SYSMEM_H
#define MOCK_SYSMEM_H
#include "mock_vita.h"
#define SCE_KERNEL_MEMBLOCK_TYPE_USER_RW 1
SceUID sceKernelAllocMemBlock(const char*,int,unsigned,const void*);
int sceKernelGetMemBlockBase(SceUID,void**);
int sceKernelFreeMemBlock(SceUID);
#endif
