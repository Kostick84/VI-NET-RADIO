#include "bg_memory_probe.h"
#include "log.h"
#include <psp2/appmgr.h>
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

enum { MIB=1024*1024 };
static int scenario, queries, grows, flushes, target=-1, grow_rc, skipped;
static bool request_logged, rc_logged, before_seen, after_seen;
int sceAppMgrGetBudgetInfo(SceAppMgrBudgetInfo *b)
{
    assert(b->size == sizeof(*b));
    ++queries;
    assert(queries <= 2);
    if ((scenario==3 && queries==1) || (scenario==6 && queries==2)) return -17;
    b->app_mode=2;
    b->total_user_rw_mem = (scenario==4 || (queries==2 && scenario==0)) ? 5*MIB : 4*MIB;
    b->free_user_rw = scenario==5 ? 6*MIB : b->total_user_rw_mem - 3*MIB;
    if (scenario==7 && queries==2) b->total_user_rw_mem = 6*MIB;
    return 0;
}
int sceAppMgrGrowMemory(SceSize size, int killMiniApps)
{
    assert(queries==1 && grows==0 && size==MIB && killMiniApps==0);
    assert(request_logged && flushes==1);
    ++grows;
    return scenario==1 ? -19 : 0;
}
bool vinet_log_event(const char *name, int value)
{
    if (!strcmp(name,"BG_MEM5_GROW_BYTES")) {
        assert(value==MIB); request_logged=true;
    } else if (!strcmp(name,"BG_MEM5_GROW_RC")) {
        grow_rc=value; rc_logged=true;
    } else if (!strcmp(name,"BG_MEM5_TARGET_REACHED")) {
        target=value;
    } else if (!strcmp(name,"BG_MEM5_SKIPPED")) {
        ++skipped;
    } else if (!strcmp(name,"BG_MEM5_TOTAL_BEFORE")) {
        before_seen=true;
    } else if (!strcmp(name,"BG_MEM5_TOTAL_AFTER")) {
        after_seen=true;
    }
    return true;
}
bool vinet_log_flush(void) { ++flushes; return true; }
int main(int argc, char **argv)
{
    assert(argc==2); scenario=atoi(argv[1]);
    vinet_bg_memory_probe();
    vinet_bg_memory_probe(); /* must not grow twice, even after failure */
    if (scenario==3||scenario==4||scenario==5) {
        assert(queries==1 && grows==0 && !request_logged && target==-1);
        assert(skipped==(scenario!=3) && before_seen==(scenario!=3));
    } else {
        assert(queries==2 && grows==1 && rc_logged && before_seen);
        assert(grow_rc==(scenario==1?-19:0) && flushes==2);
        assert(target==(scenario==6?-1:scenario==0?1:0));
        assert(after_seen==(scenario!=6));
    }
    printf("PASS budget scenario %d\n", scenario);
    return 0;
}
