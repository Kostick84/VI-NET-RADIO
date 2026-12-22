#include "store.h"
#include <psp2/io/fcntl.h>
#include <psp2/io/stat.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
/* Vita errno ENOENT. Any other stat error is NOT permission to overwrite. */
static int exists(const char *path){
    SceIoStat st={0};int r=sceIoGetstat(path,&st);
    if(r>=0)return SCE_S_ISREG(st.st_mode)?1:-1;
    return (uint32_t)r==0x80010002u?0:-1;
}
static bool paths(const char *path,char tmp[128],char bak[128]){
    int a=snprintf(tmp,128,"%s.tmp",path),b=snprintf(bak,128,"%s.bak",path);
    return a>0&&a<128&&b>0&&b<128;
}
static int read_one(const char *path,char *data,size_t cap){
    SceUID fd=sceIoOpen(path,SCE_O_RDONLY,0);
    if(fd<0)return exists(path)==0?-1:-2;
    SceIoStat st={0};size_t used=0;bool ok=sceIoGetstatByFd(fd,&st)>=0&&SCE_S_ISREG(st.st_mode)&&st.st_size>=0&&(uint64_t)st.st_size<cap;
    while(ok&&used<(size_t)st.st_size){
        int n=sceIoRead(fd,data+used,(unsigned)((size_t)st.st_size-used));
        if(n<=0||(size_t)n>(size_t)st.st_size-used){ok=false;break;}used+=(size_t)n;
    }
    if(sceIoClose(fd)<0)ok=false;
    if(!ok)return -2;
    data[used]=0;return (int)used;
}
int vinet_store_read(const char *path,char *data,size_t cap,bool *recovered){
    if(recovered)*recovered=false;
    if(!path||!data||!cap)return -2;
    int n=read_one(path,data,cap);
    if(n!=-1)return n;
    char tmp[128],bak[128];if(!paths(path,tmp,bak))return -2;
    n=read_one(bak,data,cap);
    if(n>=0&&recovered)*recovered=true;
    return n;
}
bool vinet_store_replace(const char *path,const char *data,size_t len){
    char tmp[128],bak[128];if(!path||!data||!paths(path,tmp,bak))return false;
    int original=exists(path),backup=exists(bak),staged=exists(tmp);
    if(original<0||backup<0||staged<0)return false;
    if(staged&&sceIoRemove(tmp)<0)return false;
    SceUID fd=sceIoOpen(tmp,SCE_O_WRONLY|SCE_O_CREAT|SCE_O_EXCL,0666);
    if(fd<0)return false;
    size_t pos=0;bool ok=true;
    while(pos<len){
        int w=sceIoWrite(fd,data+pos,(unsigned)(len-pos));
        if(w<=0||(size_t)w>len-pos){ok=false;break;}pos+=(size_t)w;
    }
    if(sceIoClose(fd)<0)ok=false;
    if(!ok){sceIoRemove(tmp);return false;}
    /* Keep last committed file as .bak. A missing main after interruption
       is read from .bak; never remove a backup when main is missing. */
    if(original){
        if(backup&&sceIoRemove(bak)<0){sceIoRemove(tmp);return false;}
        if(sceIoRename(path,bak)<0){sceIoRemove(tmp);return false;}
    }
    if(sceIoRename(tmp,path)<0){
        if(original)(void)sceIoRename(bak,path);
        sceIoRemove(tmp);return false;
    }
    return true;
}
