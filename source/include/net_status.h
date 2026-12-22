#ifndef VINET_NET_STATUS_H
#define VINET_NET_STATUS_H
#include "stream_info.h"
#include <psp2/net/netctl.h>
/* Read only. Device mapping follows SDL_net Vita RefreshInterfaces:
 * 0 wlan0, 1 eth0, 2 phone0 (SDL maintainers, June 2026).
 * A successful active SSID query is stronger evidence of Wi-Fi than
 * an undocumented device ID. Unknown fields never imply mobile. */
static inline unsigned vinet_network_query(int *reported,int *raw_device,int *wifi_evidence){
    int state=-1,rc=sceNetCtlInetGetState(&state);
    *reported=rc<0?rc:state;*raw_device=-999;*wifi_evidence=-999;
    if(rc<0)return VNET_UNKNOWN;
    if(state==SCE_NETCTL_STATE_DISCONNECTED)return VNET_OFF;
    if(state==SCE_NETCTL_STATE_CONNECTING||state==SCE_NETCTL_STATE_FINALIZING)return VNET_CONNECTING;
    if(state!=SCE_NETCTL_STATE_CONNECTED)return VNET_UNKNOWN;
    SceNetCtlInfo d={0};rc=sceNetCtlInetGetInfo(SCE_NETCTL_INFO_GET_DEVICE,&d);
    *raw_device=rc<0?rc:(int)d.device;
    unsigned device=d.device;bool device_valid=rc>=0;
    SceNetCtlInfo ssid={0};int wifi_rc=sceNetCtlInetGetInfo(SCE_NETCTL_INFO_GET_SSID,&ssid);
    *wifi_evidence=wifi_rc<0?wifi_rc:(ssid.ssid[0]?1:0);
    if(wifi_rc>=0&&ssid.ssid[0])return VNET_WIFI;
    if(device_valid&&device==0)return VNET_WIFI;
    if(device_valid&&device==2)return VNET_MOBILE;
    return VNET_ON;
}
#endif
