#include "mock_vita.h"
#define SCE_APPMGR_ERROR_NOT_FOUND 0x80802012u
#define SCE_APPMGR_ERROR_NOEXEC 0x8080201Fu
int sceAppMgrGetIdByName(SceUID *,const char *);
int _sceAppMgrGetCurrentBgmState(ScePID *,SceUInt32 *);
typedef struct {
    int size;
    int app_mode;
    unsigned total_user_rw_mem,free_user_rw;
} SceAppMgrBudgetInfo;
int sceAppMgrGetBudgetInfo(SceAppMgrBudgetInfo *);
