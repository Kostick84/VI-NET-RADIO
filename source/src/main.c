#include "diagnostic.h"
#include "log.h"
#include <psp2/ctrl.h>
#include <psp2/display.h>
#include <psp2/kernel/processmgr.h>
#include <psp2/kernel/sysmem.h>
#include <psp2/kernel/threadmgr.h>
#include <stdbool.h>
#include <stdint.h>

enum { FB_BYTES = 2 * 1024 * 1024 };
_Static_assert(VINET_PITCH * VINET_HEIGHT * sizeof(uint32_t) <= FB_BYTES,
               "Framebuffer does not fit the aligned allocation");

int main(void)
{
    bool log_ok = vinet_log_init() &&
                  vinet_log_event("START VI-NET RADIO 0.1.0 normal safe", 0);
    SceUID mem = sceKernelAllocMemBlock("VINET diagnostic pixels",
                                      SCE_KERNEL_MEMBLOCK_TYPE_USER_CDRAM_RW,
                                      FB_BYTES, NULL);
    vinet_log_event("FRAMEBUFFER_ALLOC_2MIB", mem);
    if (mem < 0) goto fail;

    void *base = NULL;
    int rc = sceKernelGetMemBlockBase(mem, &base);
    vinet_log_event("FRAMEBUFFER_BASE", rc);
    if (rc < 0 || !base) {
        vinet_log_event("FRAMEBUFFER_FREE", sceKernelFreeMemBlock(mem));
        goto fail;
    }
    diagnostic_draw((uint32_t *)base, log_ok);
    SceDisplayFrameBuf fb = {
        .size = sizeof(fb), .base = base, .pitch = VINET_PITCH,
        .pixelformat = SCE_DISPLAY_PIXELFORMAT_A8B8G8R8,
        .width = VINET_WIDTH, .height = VINET_HEIGHT
    };
    rc = sceDisplaySetFrameBuf(&fb, SCE_DISPLAY_SETBUF_NEXTFRAME);
    vinet_log_event("DISPLAY_SET", rc);
    if (rc < 0) {
        vinet_log_event("FRAMEBUFFER_FREE", sceKernelFreeMemBlock(mem));
        goto fail;
    }
    /* Scanout owns this buffer until process exit. We do not free a buffer
       still submitted to the display; the OS reclaims process memory. */
    vinet_log_event("READY_WAIT_X", 0);
    bool cross_released = false;
    unsigned consecutive_errors = 0;
    bool first_sample = true;
    while (true) {
        SceCtrlData pad = {0};
        rc = sceCtrlPeekBufferPositive(0, &pad, 1);
        if (rc > 0) {
            if (first_sample) {
                vinet_log_event("CTRL_FIRST_SAMPLE", rc);
                first_sample = false;
            }
            consecutive_errors = 0;
            if (!(pad.buttons & SCE_CTRL_CROSS)) cross_released = true;
            else if (cross_released) {
                vinet_log_event("X_EXIT_REQUEST", 0);
                break;
            }
        } else if (rc < 0) {
            if (consecutive_errors == 0) vinet_log_event("CTRL_ERROR", rc);
            if (++consecutive_errors >= 100) {
                vinet_log_event("CTRL_ABORT_AFTER_100_ERRORS", rc);
                goto fail_submitted;
            }
        }
        /* No graphics work or busy waiting after the one static submission. */
        sceKernelDelayThread(50000);
    }

    vinet_log_event("EXIT_NORMAL", 0);
    sceKernelExitProcess(0);
    return 0;

fail_submitted:
    /* As above: keep scanout memory live until the OS ends this process. */
fail:
    vinet_log_event("EXIT_ERROR", -1);
    sceKernelExitProcess(1);
    return 1;
}
