#include "bg_memory_probe.h"
#include "log.h"
#include <psp2/appmgr.h>

/* Export is in the VitaSDK 3.60 NID database (0x842FCE8C).
   The SDK header lacks its declaration. Signature from GrapheneCt/DMR.
   It is documented for MAIN/game memory, not for this gdd service:
   only a new USER_RW budget reading can establish success on hardware.
   killMiniApps is deliberately zero; no plugin or fallback mode is used. */
extern int sceAppMgrGrowMemory(SceSize size, int killMiniApps);

enum { OLD_BUDGET = 4 * 1024 * 1024, TARGET_BUDGET = 5 * 1024 * 1024 };

void vinet_bg_memory_probe(void)
{
    static bool started;
    if (started) return;
    started = true;
    SceAppMgrBudgetInfo before = {.size = sizeof(before)};
    int rc = sceAppMgrGetBudgetInfo(&before);
    vinet_log_event("BG_MEM5_QUERY_BEFORE", rc);
    if (rc < 0) return;
    vinet_log_event("BG_MEM5_MODE_BEFORE", before.app_mode);
    vinet_log_event("BG_MEM5_TOTAL_BEFORE", (int)before.total_user_rw_mem);
    vinet_log_event("BG_MEM5_FREE_BEFORE", (int)before.free_user_rw);
    if (before.total_user_rw_mem != OLD_BUDGET ||
        before.free_user_rw > before.total_user_rw_mem) {
        vinet_log_event("BG_MEM5_SKIPPED", (int)before.total_user_rw_mem);
        vinet_log_flush();
        return;
    }

    /* Request precisely one extra MiB, never close other mini-apps.
       Persist the request marker before entering the undocumented API. */
    vinet_log_event("BG_MEM5_GROW_BYTES", TARGET_BUDGET - OLD_BUDGET);
    vinet_log_flush();
    rc = sceAppMgrGrowMemory(TARGET_BUDGET - OLD_BUDGET, 0);
    vinet_log_event("BG_MEM5_GROW_RC", rc);

    SceAppMgrBudgetInfo after = {.size = sizeof(after)};
    rc = sceAppMgrGetBudgetInfo(&after);
    vinet_log_event("BG_MEM5_QUERY_AFTER", rc);
    if (rc >= 0) {
        vinet_log_event("BG_MEM5_MODE_AFTER", after.app_mode);
        vinet_log_event("BG_MEM5_TOTAL_AFTER", (int)after.total_user_rw_mem);
        vinet_log_event("BG_MEM5_FREE_AFTER", (int)after.free_user_rw);
        vinet_log_event("BG_MEM5_TARGET_REACHED",
                        after.total_user_rw_mem == TARGET_BUDGET &&
                        after.free_user_rw <= after.total_user_rw_mem);
    }
    vinet_log_flush();
}
