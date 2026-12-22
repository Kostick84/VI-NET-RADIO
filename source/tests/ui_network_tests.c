#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "ui_network.h"
#include "net_status.h"
#include <psp2/net/net.h>
#include <psp2/sysmodule.h>
#include <psp2/kernel/sysmem.h>
static bool loaded,net,ctl;
static int device,state,allocs,frees,loads,unloads,netinits,netterms,ctlinits,ctlterms;
static bool external,fail_net,fail_term,fail_alloc,fail_ctl;
static unsigned char pool[128*1024];
bool vinet_log_event(const char *name,int value){(void)name;(void)value;return true;}
int sceSysmoduleIsLoaded(int id){assert(id==SCE_SYSMODULE_NET);return loaded?SCE_SYSMODULE_LOADED:-1;}
int sceSysmoduleLoadModule(int id){assert(id==SCE_SYSMODULE_NET);loaded=true;loads++;return 0;}
int sceSysmoduleUnloadModule(int id){assert(id==SCE_SYSMODULE_NET&&loaded&&!net&&!ctl);loaded=false;unloads++;return 0;}
SceUID sceKernelAllocMemBlock(const char *name,int type,unsigned n,const void *opt){(void)name;(void)opt;assert(type==SCE_KERNEL_MEMBLOCK_TYPE_USER_RW&&n==sizeof(pool));if(fail_alloc)return -1;allocs++;return 42;}
int sceKernelGetMemBlockBase(SceUID uid,void **ptr){assert(uid==42);*ptr=pool;return 0;}
int sceKernelFreeMemBlock(SceUID uid){assert(uid==42);frees++;return 0;}
int sceNetInit(SceNetInitParam *p){assert(loaded&&p->memory==pool&&p->size==(int)sizeof(pool)&&p->flags==0);netinits++;if(fail_net||external)return -1;net=true;return 0;}
int sceNetTerm(void){assert(net);netterms++;if(fail_term)return -1;net=false;return 0;}
int sceNetCtlInit(void){ctlinits++;if(!net||external||fail_ctl)return -1;ctl=true;return 0;}
void sceNetCtlTerm(void){assert(ctl);ctl=false;ctlterms++;}
int sceNetCtlInetGetState(int *out){if(!ctl)return -1;*out=state;return 0;}
int sceNetCtlInetGetInfo(int code,SceNetCtlInfo *out){
    assert(ctl&&state==SCE_NETCTL_STATE_CONNECTED);
    if(code==SCE_NETCTL_INFO_GET_DEVICE){out->device=device;return 0;}
    assert(code==SCE_NETCTL_INFO_GET_SSID);
    if(device==0){strcpy(out->ssid,"wifi");return 0;}return -1;
}
int main(void){
    VinetUiNetwork n=VINET_UI_NETWORK_INIT;
    state=SCE_NETCTL_STATE_CONNECTED;device=0;
    assert(vinet_ui_network_poll(&n,0)==VNET_WIFI);
    assert(allocs==1&&netinits==1&&ctlinits==1&&loads==1);
    state=SCE_NETCTL_STATE_DISCONNECTED;assert(vinet_ui_network_poll(&n,3000000)==VNET_OFF);
    state=SCE_NETCTL_STATE_CONNECTING;assert(vinet_ui_network_poll(&n,6000000)==VNET_CONNECTING);
    state=SCE_NETCTL_STATE_CONNECTED;device=2;assert(vinet_ui_network_poll(&n,9000000)==VNET_MOBILE);
    assert(netinits==1&&ctlinits==1);
    vinet_ui_network_end(&n);assert(frees==1&&netterms==1&&ctlterms==1&&unloads==1);
    assert(vinet_ui_network_poll(&n,12000000)==VNET_MOBILE);
    vinet_ui_network_end(&n);assert(frees==2&&unloads==2);
    /* Existing process context is queried but never shut down by us. */
    external=loaded=net=ctl=true;device=0;
    assert(vinet_ui_network_poll(&n,0)==VNET_WIFI&&!n.net_owned&&!n.ctl_owned&&!n.module_owned);
    vinet_ui_network_end(&n);assert(loaded&&net&&ctl&&netterms==2&&ctlterms==2&&unloads==2&&frees==3);
    external=loaded=net=ctl=false;fail_alloc=true;
    assert(vinet_ui_network_poll(&n,0)==VNET_UNKNOWN);
    int before=netinits;fail_alloc=false;
    assert(vinet_ui_network_poll(&n,3000000)==VNET_UNKNOWN&&netinits==before);
    assert(vinet_ui_network_poll(&n,10000000)==VNET_WIFI&&netinits==before+1);
    vinet_ui_network_end(&n);
    /* If control init fails, hold owned network pool and retry safely. */
    fail_ctl=true;assert(vinet_ui_network_poll(&n,0)==VNET_UNKNOWN&&n.net_owned);
    before=netinits;fail_ctl=false;
    assert(vinet_ui_network_poll(&n,10000000)==VNET_WIFI&&netinits==before);
    fail_term=true;before=frees;vinet_ui_network_end(&n);
    assert(n.poisoned&&frees==before&&net&&loaded);
    assert(vinet_ui_network_poll(&n,20000000)==VNET_UNKNOWN);
    puts("PASS: independent network startup, Wi-Fi/3G/offline transitions, owned cleanup, fallback, bounded retry, termination failure safety.");
}
