/* Optional on-demand quick control loader. No persistent taiHEN config changes. */
#include <psp2/io/fcntl.h>
#include <psp2/io/stat.h>
#include <psp2/kernel/processmgr.h>
#include <psp2/kernel/threadmgr.h>
#include <stdio.h>
#include <string.h>
#define DIR "ux0:data/VINETQUICK/"
#define MOD "vinet_quickcontrol.suprx"
extern int sceAppMgrGetIdByName(SceUID*,const char*);
extern SceUID scStubOpenMsgPipe(const char*);
extern int scStubCloseMsgPipe(SceUID);
typedef struct { size_t size; SceUID pid; size_t args; void* argp; int flags; } TaiModuleArgs;
extern SceUID scStubTaiLoadStartModuleForPidForUser(const char*,TaiModuleArgs*);
static SceUID logfd=-1;
static void record(const char* key,int value){char b[128];int n=snprintf(b,sizeof(b),"%s 0x%08x\n",key,(unsigned)value);if(logfd>=0&&n>0&&n<(int)sizeof(b)){sceIoWrite(logfd,b,n);sceIoSyncByFd(logfd,0);}}
static int copy(const char* from,const char* to){SceUID in=sceIoOpen(from,SCE_O_RDONLY,0);if(in<0)return in;SceUID out=sceIoOpen(to,SCE_O_WRONLY|SCE_O_CREAT|SCE_O_TRUNC,0666);if(out<0){sceIoClose(in);return out;}char b[4096];int r=0,n;while((n=sceIoRead(in,b,sizeof(b)))>0){int w=sceIoWrite(out,b,n);if(w!=n){r=w<0?w:-1;break;}}if(n<0)r=n;sceIoClose(in);sceIoClose(out);if(r<0)sceIoRemove(to);return r;}
static int already(void){SceUID pipe=scStubOpenMsgPipe("VinetQuickControl::Commands");if(pipe<0)return 0;scStubCloseMsgPipe(pipe);return 1;}
int main(void){
    sceIoMkdir(DIR,0777);logfd=sceIoOpen(DIR "quickcontrol-loader.txt",SCE_O_WRONLY|SCE_O_CREAT|SCE_O_TRUNC,0666);
    if(already()){record("ALREADY_LOADED",1);goto done;}
    SceUID previous=scStubOpenMsgPipe("VinetQuickProbe::Loaded");if(previous>=0){scStubCloseMsgPipe(previous);record("REBOOT_REQUIRED_OLD_PROBE",1);goto done;}
    int r=copy("app0:stop.png",DIR "stop.png");record("STOP_TEXTURE_COPY",r);if(r<0)goto done;
    SceUID shell=-1;r=sceAppMgrGetIdByName(&shell,"NPXS19999");record("SHELL_LOOKUP",r);record("SHELL_PID",shell);if(r<0||shell<=0)goto done;
    TaiModuleArgs args={0};args.size=sizeof(args);args.pid=shell;
    /* Load once, on explicit launcher use; never register a boot plugin. */
    r=copy("app0:" MOD,DIR MOD);record("MODULE_COPY",r);if(r<0)goto done;
    SceUID m=scStubTaiLoadStartModuleForPidForUser(DIR MOD,&args);record("LOAD_RESULT",m);
    if(m>=0){sceKernelDelayThread(500000);record("MARKER_CONFIRMED",already());}
    done:if(logfd>=0)sceIoClose(logfd);sceKernelExitProcess(0);return 0;
}
