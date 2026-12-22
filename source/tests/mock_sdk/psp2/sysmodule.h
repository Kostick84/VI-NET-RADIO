#ifndef MOCK_SYSMODULE_H
#define MOCK_SYSMODULE_H
#define SCE_SYSMODULE_LOADED 0
#define SCE_SYSMODULE_BG_APP_UTIL 0x34
#define SCE_SYSMODULE_NET 0x01
#define SCE_SYSMODULE_HTTP 0x02
#define SCE_SYSMODULE_SSL 0x03
#define SCE_SYSMODULE_HTTPS 0x04
#define SCE_SYSMODULE_AUDIOCODEC 0x37
#define SCE_SYSMODULE_IME 0x40
int sceSysmoduleIsLoaded(int);
int sceSysmoduleLoadModule(int);
int sceSysmoduleUnloadModule(int);
#endif
