/* On-demand loader for the existing optional Quick Control 0.3 SceShell module.
 * No taiHEN config changes. Called only at app startup with opt-in enabled.
 * Same tested loading sequence as quickcontrol/loader.c, without process exit. */
#include "quick_runtime.h"
#include "log.h"
#include <psp2/io/fcntl.h>
#include <psp2/io/stat.h>
#include <psp2/kernel/threadmgr.h>
#include <psp2/appmgr.h>
#include <stddef.h>
#define DIR "ux0:data/VINETQUICK/"
#define MOD "vinet_quickcontrol.suprx"
typedef struct { size_t size; SceUID pid; size_t args; void* argp; int flags; } TaiModuleArgs;
extern SceUID scStubTaiLoadStartModuleForPidForUser(const char*,TaiModuleArgs*);
static bool marker(const char *name){
    SceUID pipe=vqOpenPipe(name);if(pipe<0)return false;vqClosePipe(pipe);return true;
}
static bool copy_file(const char *from,const char *to){
    SceUID in=sceIoOpen(from,SCE_O_RDONLY,0);if(in<0)return false;
    SceUID out=sceIoOpen(to,SCE_O_WRONLY|SCE_O_CREAT|SCE_O_TRUNC,0666);
    if(out<0){sceIoClose(in);return false;}
    char data[4096];int n;bool ok=true;
    while((n=sceIoRead(in,data,sizeof(data)))>0)if(sceIoWrite(out,data,n)!=n){ok=false;break;}
    if(n<0)ok=false;
    sceIoClose(in);if(sceIoClose(out)<0)ok=false;
    if(!ok)sceIoRemove(to);
    return ok;
}
bool vinet_quick_load(void){
    if(marker(VQ_PIPE)){vinet_log_event("QUICK_ALREADY_LOADED",1);return true;}
    if(marker("VinetQuickProbe::Loaded")){vinet_log_event("QUICK_OLD_PROBE_REBOOT",1);return false;}
    sceIoMkdir(DIR,0777);
    if(!copy_file("app0:stop.png",DIR "stop.png")||!copy_file("app0:" MOD,DIR MOD)){
        vinet_log_event("QUICK_COPY_FAIL",1);return false;
    }
    SceUID shell=-1;int rc=sceAppMgrGetIdByName(&shell,"NPXS19999");
    vinet_log_event("QUICK_SHELL_LOOKUP",rc);
    if(rc<0||shell<=0)return false;
    TaiModuleArgs args={0};args.size=sizeof(args);args.pid=shell;
    SceUID mod=scStubTaiLoadStartModuleForPidForUser(DIR MOD,&args);
    vinet_log_event("QUICK_LOAD_RESULT",mod);if(mod<0)return false;
    for(int i=0;i<5;i++){if(marker(VQ_PIPE))return true;sceKernelDelayThread(100000);}
    bool ok=marker(VQ_PIPE);vinet_log_event("QUICK_MARKER",ok);return ok;
}
