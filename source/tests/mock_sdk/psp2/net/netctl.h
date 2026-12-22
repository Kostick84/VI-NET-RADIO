#ifndef MOCK_NETCTL_H
#define MOCK_NETCTL_H
#define SCE_NETCTL_STATE_DISCONNECTED 0
#define SCE_NETCTL_STATE_CONNECTING 1
#define SCE_NETCTL_STATE_FINALIZING 2
#define SCE_NETCTL_STATE_CONNECTED 3
#define SCE_NETCTL_INFO_GET_DEVICE 2

#define SCE_NETCTL_INFO_GET_SSID 7
typedef union { unsigned device; char ssid[33]; } SceNetCtlInfo;
int sceNetCtlInetGetInfo(int,SceNetCtlInfo*);
int sceNetCtlInit(void);
void sceNetCtlTerm(void);
int sceNetCtlInetGetState(int*);
#endif
