#include "bg_probe_protocol.h"
#include <psp2/io/fcntl.h>
#include <psp2/io/stat.h>
/* A simultaneous reader may see a short record, never accept one.
   Writers own fixed separate files; no shared descriptor or append. */
bool bg_read(const char *path,void *p,unsigned n)
{
    SceUID fd=sceIoOpen(path,SCE_O_RDONLY,0);
    if(fd<0)return false;
    SceIoStat st={0};
    bool ok=sceIoGetstatByFd(fd,&st)==0 && SCE_S_ISREG(st.st_mode) &&
        st.st_size==n && sceIoRead(fd,p,n)==(int)n;
    return sceIoClose(fd)==0 && ok;
}
bool bg_write(const char *path,const void *p,unsigned n)
{
    SceIoStat st={0};
    if(sceIoGetstat(path,&st)>=0 && !SCE_S_ISREG(st.st_mode))return false;
    SceUID fd=sceIoOpen(path,SCE_O_WRONLY|SCE_O_CREAT|SCE_O_TRUNC,0666);
    if(fd<0)return false;
    bool ok=sceIoWrite(fd,p,n)==(int)n;
    return sceIoClose(fd)==0 && ok;
}
