#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "net_status.h"
static int state_rc,state,device_rc,ssid_rc;
static unsigned device;
static const char *ssid="";
int sceNetCtlInetGetState(int *out){*out=state;return state_rc;}
int sceNetCtlInetGetInfo(int code,SceNetCtlInfo *out){
    if(code==SCE_NETCTL_INFO_GET_DEVICE){out->device=device;return device_rc;}
    assert(code==SCE_NETCTL_INFO_GET_SSID);strcpy(out->ssid,ssid);return ssid_rc;
}
int main(void){
    int reported,raw,evidence;
    state=SCE_NETCTL_STATE_CONNECTED;device=31;ssid="wifi";
    assert(vinet_network_query(&reported,&raw,&evidence)==VNET_WIFI&&raw==31&&evidence==1);
    device_rc=-2;assert(vinet_network_query(&reported,&raw,&evidence)==VNET_WIFI&&raw==-2);
    device_rc=0;ssid_rc=-3;device=0;assert(vinet_network_query(&reported,&raw,&evidence)==VNET_WIFI);
    device=2;assert(vinet_network_query(&reported,&raw,&evidence)==VNET_MOBILE);
    device=31;assert(vinet_network_query(&reported,&raw,&evidence)==VNET_ON);
    state=SCE_NETCTL_STATE_DISCONNECTED;assert(vinet_network_query(&reported,&raw,&evidence)==VNET_OFF&&raw==-999);
    state=SCE_NETCTL_STATE_CONNECTING;assert(vinet_network_query(&reported,&raw,&evidence)==VNET_CONNECTING);
    state_rc=-1;assert(vinet_network_query(&reported,&raw,&evidence)==VNET_UNKNOWN);
    puts("PASS: Wi-Fi positive SSID evidence, mobile, unknown, connecting and disconnected classification.");
}
