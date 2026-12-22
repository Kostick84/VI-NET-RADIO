#include "ui_network.h"
#include "net_status.h"
#include "log.h"
#include <psp2/net/net.h>
#include <psp2/sysmodule.h>
#include <psp2/kernel/sysmem.h>

#define UI_NET_POOL_BYTES (128u*1024u)
#define UI_NET_RETRY_US 10000000ull

/* This process has its own SceNet context. No sockets, DNS, HTTP,
   connection attempts, station metadata or audio-service state are used. */
static void try_init(VinetUiNetwork *n){
    if(n->poisoned)return;
    if(!n->loaded){
        int rc=sceSysmoduleIsLoaded(SCE_SYSMODULE_NET);
        if(rc==SCE_SYSMODULE_LOADED)n->loaded=true;
        else{
            rc=sceSysmoduleLoadModule(SCE_SYSMODULE_NET);
            n->loaded=rc>=0;n->module_owned=n->loaded;
        }
        vinet_log_event("UI_NET_MODULE",rc);
    }
    if(!n->loaded)return;
    if(!n->net_owned&&n->pool<0){
        int pool=sceKernelAllocMemBlock("vinet_ui_net",SCE_KERNEL_MEMBLOCK_TYPE_USER_RW,UI_NET_POOL_BYTES,NULL);
        vinet_log_event("UI_NET_POOL",pool);
        if(pool>=0){
            void *base=NULL;
            int rc=sceKernelGetMemBlockBase(pool,&base);
            if(rc>=0&&base){
                SceNetInitParam init={.memory=base,.size=UI_NET_POOL_BYTES,.flags=0};
                rc=sceNetInit(&init);
                vinet_log_event("UI_NET_INIT",rc);
                if(rc>=0){n->net_owned=true;n->pool=pool;}
            }else vinet_log_event("UI_NET_POOL_BASE",rc);
            if(!n->net_owned){
                rc=sceKernelFreeMemBlock(pool);
                vinet_log_event("UI_NET_POOL_UNUSED_FREE",rc);
                if(rc<0){n->pool=pool;n->poisoned=true;return;}
            }
        }
    }
    /* A pre-existing system context can still answer if our init returned
       an already-initialized/error result; never terminate a foreign context. */
    if(!n->ctl_owned){
        int rc=sceNetCtlInit();
        n->ctl_owned=rc>=0;
        vinet_log_event("UI_NETCTL_INIT",rc);
    }
}
unsigned vinet_ui_network_poll(VinetUiNetwork *n,uint64_t now){
    if(n->poisoned)return VNET_UNKNOWN;
    if((!n->loaded||n->last_kind==(int)VNET_UNKNOWN||n->last_kind==-999)&&now>=n->retry_at){
        try_init(n);n->retry_at=now+UI_NET_RETRY_US;
    }
    int state=-999,device=-999,wifi=-999;
    unsigned kind=n->loaded?vinet_network_query(&state,&device,&wifi):VNET_UNKNOWN;
    if(state!=n->last_state){vinet_log_event("UI_NETWORK_STATE",state);n->last_state=state;}
    if(device!=n->last_device){vinet_log_event("UI_NETWORK_DEVICE",device);n->last_device=device;}
    if(wifi!=n->last_wifi){vinet_log_event("UI_NETWORK_WIFI_EVIDENCE",wifi);n->last_wifi=wifi;}
    if((int)kind!=n->last_kind){vinet_log_event("UI_NETWORK_KIND",kind);n->last_kind=(int)kind;}
    return kind;
}
void vinet_ui_network_end(VinetUiNetwork *n){
    if(n->poisoned)return;
    if(n->ctl_owned){sceNetCtlTerm();n->ctl_owned=false;}
    if(n->net_owned){
        int rc=sceNetTerm();vinet_log_event("UI_NET_TERM",rc);
        if(rc<0){n->poisoned=true;return;}
        n->net_owned=false;
    }
    if(n->pool>=0){
        int rc=sceKernelFreeMemBlock(n->pool);vinet_log_event("UI_NET_POOL_FREE",rc);
        if(rc<0){n->poisoned=true;return;}
        n->pool=-1;
    }
    if(n->module_owned){
        int rc=sceSysmoduleUnloadModule(SCE_SYSMODULE_NET);vinet_log_event("UI_NET_UNLOAD",rc);
        if(rc<0){n->poisoned=true;return;}
    }
    *n=(VinetUiNetwork)VINET_UI_NETWORK_INIT;
}
