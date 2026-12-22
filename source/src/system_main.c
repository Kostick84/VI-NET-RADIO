#include "diagnostic.h"
#include "audio_probe.h"
#include "lifecycle.h"
#include "log.h"
#include "shared_guard.h"
#include "frame_pacing.h"
#ifdef VINET_BG_CLIENT
#include "playlist.h"
#include "radio_mp3.h"
static VinetPlaylist playlist;
#ifdef VINET_MANAGER_UI
#include "manager.h"
#ifdef VINET_UI_0620_RELEASE
#include "quick_runtime.h"
#include <psp2/kernel/processmgr.h>
#endif
#include "ime_input.h"
#include <psp2/apputil.h>
#include <psp2/system_param.h>
static VinetManager manager;
static VinetSettings settings;
static uint64_t settings_due;
static bool settings_dirty;
static char active_label[VINET_NAME_CAP],active_url[VINET_URL_CAP],pending_label[VINET_NAME_CAP],pending_url[VINET_URL_CAP];
static bool restore_pending;
static int active_group=-1,pending_group=-1;
static unsigned system_language(void){
    int lang=-1;int rc=sceAppUtilSystemParamGetInt(SCE_SYSTEM_PARAM_ID_LANG,&lang);
    if(rc<0){
        SceAppUtilInitParam init={0};SceAppUtilBootParam boot={0};
        int own=sceAppUtilInit(&init,&boot);vinet_log_event("LANG_INIT",own);
        if(own>=0){rc=sceAppUtilSystemParamGetInt(SCE_SYSTEM_PARAM_ID_LANG,&lang);vinet_log_event("LANG_SHUTDOWN",sceAppUtilShutdown());}
    }
    vinet_log_event("SYSTEM_LANGUAGE",rc>=0?lang:rc);
    return rc>=0&&lang==SCE_SYSTEM_PARAM_LANG_RUSSIAN?VLANG_RU:VLANG_EN;
}

static void remember_selection(uint64_t now){
    int i=vinet_groups_selected(&manager.groups,&playlist);
    if(manager.settings_readonly||i<0||manager.groups.open<0)return;
    const char *url=playlist.items[i].url;unsigned group=(unsigned)manager.groups.open;
    if(settings.last_group==group&&!strcmp(settings.last_group_file,vinet_group_file(group))&&!strcmp(settings.last_station_url,url))return;
    settings.last_group=group;strcpy(settings.last_group_file,vinet_group_file(group));strcpy(settings.last_station_url,url);settings_dirty=true;settings_due=now+1200000u;
}
#ifdef VINET_UI_0620_RELEASE
static void quick_capture(unsigned index,uint64_t now){
#ifdef VINET_UI_0622_RELEASE
    if(!manager.quick_active){vq_clear_queue();return;}
#endif
    SceUID pipe=vqOpenPipe(VQ_PIPE);
    if(pipe<0){vq_clear_queue();return;} /* optional plugin absent: no queue write */
    vqClosePipe(pipe);
    bool ok=manager.groups.open>=0&&vq_write_queue(&playlist,(unsigned)manager.groups.open,index,(uint32_t)sceKernelGetProcessId(),now);
    vinet_log_event("UI_QUICK_QUEUE",ok);
}
#endif
static void save_selection(void){
    if(!settings_dirty)return;
    if(manager.settings_readonly){settings_dirty=false;return;}
    bool ok=vinet_settings_save(&settings);vinet_log_event("SETTINGS_SAVE",ok);
    settings_dirty=false;
    if(!ok)manager.notice=VN_SETTINGS_FAIL;
}
#endif
#endif
#include <psp2/appmgr.h>
#include <psp2/ctrl.h>
#if defined(VINET_UI_061_RELEASE) && defined(VINET_MANAGER_UI)
#include <psp2/touch.h>
#include "touch_gesture.h"
#endif
#ifdef VINET_POWER_PROBE
#include <psp2/power.h>
#ifdef VINET_UI_0623_RELEASE
#include <psp2/rtc.h>
#endif
#endif
#include <psp2/sharedfb.h>
#include <psp2/kernel/cpu.h>
#ifdef VINET_UI_068_RELEASE
#include <psp2/kernel/dmac.h>
#endif
#include <psp2/kernel/processmgr.h>
#include <psp2/kernel/threadmgr.h>
#include <psp2/kernel/sysmem.h>
#include <psp2common/defs.h>
#ifdef VINET_UI_060_RELEASE
#include <psp2/sysmodule.h>
#include "net_status.h"
#ifdef VINET_UI_062_RELEASE
#include "ui_network.h"
#endif
#endif
#include <stdbool.h>
#include <stdint.h>
#include <stddef.h>
#include <string.h>

#define WAIT_RETRY_US 150000u
#define DISPLAY_TIMEOUT_US 10000000ull
#define HEARTBEAT_US 10000000ull
#define LOOP_FAST_US 10000u
#define STAGE_BYTES (2u*1024u*1024u)
_Static_assert(VINET_WIDTH*VINET_HEIGHT*sizeof(uint32_t)<=STAGE_BYTES,"staging size");
#define PAIR_REOPEN_AFTER 6u
#define MAX_EVENTS 32u

/* Preserve the validated system boot parameters and memory budget. */
const unsigned int sceUserMainThreadCpuAffinityMask = SCE_KERNEL_CPU_MASK_SYSTEM;
const int sceUserMainThreadPriority = 0x10000100;
const SceSize sceUserMainThreadStackSize = 64 * 1024;
unsigned int _newlib_heap_size_user = 1024 * 1024;

typedef struct {
    SceUID id;
    SceSharedFbInfo map;
    VinetSharedPair pair;
    SceKernelMemBlockInfo blocks[2];
    unsigned attempts;
    bool ready, fatal;
    SceUID stage_id;
    uint32_t *stage;
    bool stage_valid;
#ifdef VINET_UI_064_RELEASE
    VinetHelpFrame help_cache;
#ifdef VINET_UI_065_RELEASE
    VinetImeFrame ime_cache;
#endif
#endif
    unsigned stage_audio,stage_generation;
    uint64_t hold_max_us,copy_max_us,prep_max_us,draw_gap_max_us,last_draw_start_us;
    unsigned slow_frames;
#ifdef VINET_UI_068_RELEASE
    bool dma_disabled,dma_logged,ime_throttled;
    unsigned dma_frames,ime_slow,ime_fast;
    uint64_t last_hold_us;
#endif
} Display;

/* Prepare a complete image in private, ordinary user memory before
   entering the driver's shared framebuffer transaction. 2 MiB fits the
   observed 8 MiB app budget; direct drawing remains a guarded fallback. */
static void init_stage(Display *d)
{
    d->stage_id=sceKernelAllocMemBlock("vinet_stage",SCE_KERNEL_MEMBLOCK_TYPE_USER_RW,STAGE_BYTES,NULL);
    vinet_log_event("STAGING_ALLOC",d->stage_id);
    if(d->stage_id<0)return;
    void *base=NULL;
    int rc=sceKernelGetMemBlockBase(d->stage_id,&base);
    vinet_log_event("STAGING_BASE",rc);
    if(rc<0 || !base){
        vinet_log_event("STAGING_FREE",sceKernelFreeMemBlock(d->stage_id));
        d->stage_id=-1;return;
    }
    d->stage=base;
}
static void free_stage(Display *d)
{
    if(d->stage_id>=0)vinet_log_event("STAGING_FREE",sceKernelFreeMemBlock(d->stage_id));
    d->stage_id=-1;d->stage=NULL;d->stage_valid=false;
#ifdef VINET_UI_064_RELEASE
    d->help_cache.valid=false;
#ifdef VINET_UI_065_RELEASE
    d->ime_cache.valid=false;
#endif
#endif
}

static bool close_display(Display *d)
{
    int rc = 0;
    if (d->id >= 0) {
        rc = sceSharedFbClose(d->id);
        vinet_log_event("SHARED_CLOSE", rc);
    }
    d->id = -1;
    d->ready = false;
    d->last_draw_start_us=0;
    d->pair=(VinetSharedPair){0};
    d->blocks[0]=(SceKernelMemBlockInfo){0};
    d->blocks[1]=(SceKernelMemBlockInfo){0};
    return rc >= 0;
}

/* Record the order and distance even when the structure is rejected. No
   absolute pointers are logged. The pre-Begin structural check does not
   prove these addresses are writable. */
static void log_layout(const SceSharedFbInfo *info, bool layout)
{
    uintptr_t a=(uintptr_t)info->fb_base, b=(uintptr_t)info->fb_base2;
    vinet_log_event("SHARED_LAYOUT_CANDIDATE",layout);
    vinet_log_event("SHARED_MAP_SIZE_BYTES",info->fb_size);
    vinet_log_event("SHARED_WIDTH",info->width);
    vinet_log_event("SHARED_HEIGHT",info->height);
    vinet_log_event("SHARED_STRIDE",info->stride);
    vinet_log_event("SHARED_BOTH_BASES_PRESENT",a && b);
    vinet_log_event("SHARED_BASES_RELATION",b>a ? 1 : b<a ? -1 : 0);
    vinet_log_event("SHARED_BASES_DISTANCE_BYTES",(int)(b>a ? b-a : a-b));
    vinet_log_event("SHARED_BASES_ALIGNMENT",(int)((a|b)&3u));
}

static bool candidate(const SceSharedFbInfo *info)
{
    return vinet_shared_candidate(info->index,(uintptr_t)info->fb_base,
                                  (uintptr_t)info->fb_base2,info->fb_size,
                                  info->width,info->height,info->stride);
}

/* Both index 1 and 2 have occurred in hardware logs. GetInfo merely
   discovers a handshake candidate (not necessarily valid pointers);
   Begin must succeed before any CPU framebuffer write.
   We deliberately allow either index to attempt that handshake. */
static bool try_display(Display *d)
{
    ++d->attempts;
    d->id = sceSharedFbOpen(1);
    if (d->id < 0) {
        if (d->attempts == 1 || d->attempts % 10 == 0)
            vinet_log_event("SHARED_OPEN_WAIT",d->id);
        return false;
    }
    SceSharedFbInfo info={0};
    int rc=sceSharedFbGetInfo(d->id,&info);
    bool valid=rc>=0 && vinet_shared_handshake_candidate(info.index,
                        info.fb_size,info.width,info.height,info.stride);
    if (valid) {
        d->map=info;
        d->ready=true;
        vinet_log_event("SHARED_OPEN_OK",d->id);
        vinet_log_event("SHARED_INITIAL_INDEX",info.index);
        log_layout(&info,candidate(&info));
        return true;
    }
    if (d->attempts==1 || d->attempts%10==0) {
        vinet_log_event("SHARED_INFO_WAIT",rc);
        if (rc>=0) {
            vinet_log_event("SHARED_INDEX_WAIT",info.index);
            log_layout(&info,vinet_shared_layout((uintptr_t)info.fb_base,
                       (uintptr_t)info.fb_base2,info.fb_size,info.width,
                       info.height,info.stride));
        }
    }
    rc=sceSharedFbClose(d->id);
    if (rc<0) { vinet_log_event("SHARED_CLOSE_ERROR",rc); d->fatal=true; }
    d->id=-1;
    return false;
}

/* Query each actual range using documented Sysmem APIs. ByAddr is a fallback
   for a target whose ByRange lookup fails; successful queries still need an
   explicit write bit and full containment. Never write on failed validation. */
static bool validate_write_range(void *ptr,size_t frame,int slot,
                                 SceKernelMemBlockInfo *out,bool detail)
{
    SceKernelMemBlockInfo block={.size=sizeof(block)};
    int rc=sceKernelGetMemBlockInfoByRange(ptr,(SceSize)frame,&block);
    if (detail || rc<0) vinet_log_event(slot ? "RANGE_1_QUERY" : "RANGE_0_QUERY",rc);
    if (rc<0) {
        block=(SceKernelMemBlockInfo){.size=sizeof(block)};
        rc=sceKernelGetMemBlockInfoByAddr(ptr,&block);
        vinet_log_event(slot ? "RANGE_1_ADDR_QUERY" : "RANGE_0_ADDR_QUERY",rc);
    }
    if (rc<0) return false;
    bool writable=(block.access & SCE_KERNEL_MEMORY_ACCESS_W)!=0 &&
                  (block.access & SCE_KERNEL_MEMORY_ACCESS_X)==0;
    bool valid=vinet_shared_range_valid((uintptr_t)ptr,frame,
                      (uintptr_t)block.mappedBase,(size_t)block.mappedSize,writable);
    if (detail || !valid) {
        vinet_log_event(slot ? "RANGE_1_MAPPED_BYTES" : "RANGE_0_MAPPED_BYTES",(int)block.mappedSize);
        vinet_log_event(slot ? "RANGE_1_ACCESS" : "RANGE_0_ACCESS",(int)block.access);
        vinet_log_event(slot ? "RANGE_1_TYPE" : "RANGE_0_TYPE",(int)block.type);
        vinet_log_event(slot ? "RANGE_1_VALID" : "RANGE_0_VALID",valid);
        if (valid) vinet_log_event(slot ? "RANGE_1_OFFSET_BYTES" : "RANGE_0_OFFSET_BYTES",
                                 (int)((uintptr_t)ptr-(uintptr_t)block.mappedBase));
    }
    if (valid) *out=block;
    return valid;
}

typedef enum { FRAME_FAILED=-1, FRAME_WAITING=0, FRAME_DRAWN=1 } FrameResult;
static bool same_block(const SceKernelMemBlockInfo *a,const SceKernelMemBlockInfo *b)
{
    return a->mappedBase==b->mappedBase && a->mappedSize==b->mappedSize &&
           a->type==b->type && a->memoryType==b->memoryType;
}

#ifdef VINET_UI_068_RELEASE
/* The SDK's synchronous DMA memcpy can avoid a long CPU transfer into
   shared CDRAM. Operate ONLY on the verified, packed back slot; no new
   memory allocations or GPU contexts. Read a few scattered pixels after
   the driver returns, and disable DMA for this process on any discrepancy
   or unsupported mapping. Always rewrite the entire frame by CPU on error.
   No assumption that a previous shared slot still contains our pixels. */
static bool copy_dma(Display *d,uint32_t *back,unsigned pitch){
    const size_t pixels=(size_t)VINET_WIDTH*VINET_HEIGHT;
    if(d->dma_disabled||!d->stage||pitch!=VINET_WIDTH||
       (((uintptr_t)back|(uintptr_t)d->stage)&63u))return false;
    /* Freshly change a pixel just before DMA so a stale CPU cache line
       cannot accidentally pass the transfer probe on a static frame.
       Restore that pixel in both images before releasing the back slot. */
    const size_t probe=pixels-1;
    uint32_t saved=d->stage[probe],marker=saved^0x00010101u;
    d->stage[probe]=marker;
    __asm__ volatile("dsb sy" ::: "memory");
    int rc=sceDmacMemcpy(back,d->stage,(SceSize)(pixels*sizeof(uint32_t)));
    __asm__ volatile("dsb sy" ::: "memory");
    d->stage[probe]=saved;
    if(rc>=0){
        /* Include both edges and distributed probes through the actual
           rendered image, not only the uniform background. */
        volatile const uint32_t *out=back;
        bool match=out[0]==d->stage[0]&&out[probe]==marker;
        for(unsigned i=0;match&&i<64;i++){
            size_t pos=(size_t)(i*97u%VINET_HEIGHT)*VINET_WIDTH+(i*137u%VINET_WIDTH);
            match=out[pos]==d->stage[pos];
        }
        if(match){
            back[probe]=saved;
            if(!d->dma_logged){vinet_log_event("FRAME_DMA_ENABLED",1);d->dma_logged=true;}
            ++d->dma_frames;return true;
        }
        rc=-1;
        vinet_log_event("FRAME_DMA_SAMPLE_MISMATCH",1);
    }
    d->dma_disabled=true;vinet_log_event("FRAME_DMA_FALLBACK",rc);
    return false;
}
#endif

/* The device returns a distinct pair at index 2 but sometimes aliases both
   pointers at index 1. Cache the first confirmed pair only for this handle,
   resolve known aliases against it, and recheck BOTH kernel memory mappings
   on every draw. Close/deactivate invalidates the cache. */
static FrameResult present(Display *d,bool log_ok,unsigned audio_state,unsigned generation,bool detail)
{
    bool redrawn=d->stage && (!d->stage_valid || d->stage_audio!=audio_state || d->stage_generation!=generation);
    if(redrawn){
        uint64_t prep_at=sceKernelGetProcessTimeWide();
#ifdef VINET_UI_064_RELEASE
#ifdef VINET_UI_065_RELEASE
        bool help=diagnostic_prepare_help(d->stage,VINET_WIDTH,&d->help_cache);
        if(help)d->ime_cache.valid=false;
        if(!help&&!diagnostic_prepare_native_ime(d->stage,VINET_WIDTH,&d->ime_cache,audio_state))
#else
        if(!diagnostic_prepare_help(d->stage,VINET_WIDTH,&d->help_cache))
#endif
#endif
            diagnostic_draw_system(d->stage,VINET_WIDTH,log_ok,audio_state,generation);
        uint64_t prep_us=sceKernelGetProcessTimeWide()-prep_at;
        if(prep_us>d->prep_max_us)d->prep_max_us=prep_us;
        d->stage_valid=true;d->stage_audio=audio_state;d->stage_generation=generation;
    }
    #ifdef VINET_UI_061_RELEASE
    diagnostic_marquee(d->stage,VINET_WIDTH,sceKernelGetProcessTimeWide(),audio_state,redrawn);
    #endif
    SceSharedFbInfo before={0};
    int rc=sceSharedFbGetInfo(d->id,&before);
    if (rc<0 || !vinet_shared_handshake_candidate(before.index,before.fb_size,
                     before.width,before.height,before.stride) ||
        before.fb_size!=d->map.fb_size || before.stride!=d->map.stride) {
        vinet_log_event("SHARED_PRE_FRAME_INVALID",rc<0 ? rc : -1);
        if (rc>=0) log_layout(&before,candidate(&before));
        return FRAME_FAILED;
    }
    if (detail) vinet_log_event("FRAME_PRE_INDEX",before.index);
    SceSharedFbInfo info={0};
    info.vsync=1;
    if (detail) vinet_log_event("FRAME_BEGIN_CALL",0);
    rc=sceSharedFbBegin(d->id,&info);
    if (detail || rc<0) vinet_log_event("FRAME_BEGIN_RESULT",rc);
    if (rc<0) return FRAME_FAILED;
    uint64_t held_at=sceKernelGetProcessTimeWide();
    if (detail) vinet_log_event("FRAME_BEGIN_INDEX",info.index);
    int slot=vinet_shared_back_slot(info.index);
    bool valid=slot>=0;
    bool both=info.fb_base && info.fb_base2;
    if (!both && ((info.fb_base && info.fb_base!=before.fb_base) ||
        (info.fb_base2 && info.fb_base2!=before.fb_base2)) && !d->pair.first)
        valid=false;
    VinetSharedPair observed={
        (uintptr_t)(info.fb_base ? info.fb_base : before.fb_base),
        (uintptr_t)(info.fb_base2 ? info.fb_base2 : before.fb_base2)
    }, resolved={0};
    if ((info.stride && info.stride!=before.stride) ||
        (info.width && info.width!=before.width) ||
        (info.height && info.height!=before.height) ||
        (info.fb_size && info.fb_size!=before.fb_size))
        valid=false;
    bool geometry=vinet_shared_layout(observed.first,observed.second,
                    before.fb_size,before.width,before.height,before.stride);
    if (detail) {
        vinet_log_event("FRAME_BEGIN_BOTH_POINTERS_RETURNED",both);
        vinet_log_event("FRAME_LAYOUT_AFTER_BEGIN",geometry);
    }
    /* If this very GetInfo snapshot had a distinct pair before Begin
       returned an alias, it may supply a provisional pair. It isn't cached
       until both Sysmem checks pass. Do not derive a pointer by arithmetic. */
    VinetSharedPair provisional=d->pair;
    if (!provisional.first && !geometry && candidate(&before)) {
        provisional=(VinetSharedPair){(uintptr_t)before.fb_base,(uintptr_t)before.fb_base2};
        if (detail) vinet_log_event("FRAME_PRE_PAIR_CANDIDATE",1);
    }
    VinetPairResult pair_result=valid ? vinet_shared_resolve_pair(provisional,
            observed,before.fb_size,before.width,before.height,before.stride,
            &resolved) : VINET_PAIR_INVALID;
    if (detail || pair_result<=VINET_PAIR_WAIT)
        vinet_log_event("FRAME_PAIR_RESOLUTION",pair_result);
    FrameResult result=FRAME_FAILED;
    if (pair_result==VINET_PAIR_WAIT) {
        vinet_log_event("FRAME_WAIT_PAIR",info.index);
        result=FRAME_WAITING;
    } else if (pair_result>VINET_PAIR_WAIT) {
        size_t frame=vinet_shared_frame_bytes(before.width,before.height,before.stride);
        SceKernelMemBlockInfo blocks[2]={{0},{0}};
        bool r0=validate_write_range((void *)resolved.first,frame,0,&blocks[0],detail);
        bool r1=validate_write_range((void *)resolved.second,frame,1,&blocks[1],detail);
        valid=r0 && r1;
        if (valid && d->pair.first &&
            (!same_block(&blocks[0],&d->blocks[0]) || !same_block(&blocks[1],&d->blocks[1]))) {
            vinet_log_event("FRAME_MAPPING_CHANGED",0);
            valid=false;
        }
        if (valid) {
            if (!d->pair.first) vinet_log_event("FRAME_PAIR_CACHED",1);
            else if (!geometry && detail) vinet_log_event("FRAME_ALIAS_REUSES_PAIR",info.index);
            d->pair=resolved;
            d->blocks[0]=blocks[0]; d->blocks[1]=blocks[1];
            if (detail) vinet_log_event("FRAME_BACK_SLOT",slot);
            uint32_t *back=(uint32_t *)(slot==0 ? resolved.first : resolved.second);
            uint64_t copy_at=sceKernelGetProcessTimeWide();
            if(d->stage){
#ifdef VINET_UI_068_RELEASE
                if(!copy_dma(d,back,(unsigned)before.stride))
#endif
                    diagnostic_copy_system(back,(unsigned)before.stride,d->stage);
            }
            else diagnostic_draw_system(back,(unsigned)before.stride,log_ok,audio_state,generation);
#ifdef VINET_UI_065_RELEASE
            /* Complete prior CPU stores before releasing the shared frame.
               This does not change the shell's mapping or swap policy. */
            __asm__ volatile("dsb sy" ::: "memory");
#else
            __asm__ volatile("dmb ish" ::: "memory");
#endif
            uint64_t copy_us=sceKernelGetProcessTimeWide()-copy_at;
            if(copy_us>d->copy_max_us)d->copy_max_us=copy_us;
            if (detail) vinet_log_event("FRAME_CPU_DRAW_OK",0);
            result=FRAME_DRAWN;
        }
    } else vinet_log_event("FRAME_INDEX_OR_MAP_INVALID",info.index);
    if (result!=FRAME_DRAWN) vinet_log_event("FRAME_WRITE_REFUSED",0);
    rc=sceSharedFbEnd(d->id);
    uint64_t held_us=sceKernelGetProcessTimeWide()-held_at;
    if(held_us>d->hold_max_us)d->hold_max_us=held_us;
#ifdef VINET_UI_068_RELEASE
    d->last_hold_us=held_us;
#endif
    if(held_us>20000u)++d->slow_frames;
    if (detail || rc<0 || result!=FRAME_DRAWN) vinet_log_event("FRAME_END_RESULT",rc);
    return rc>=0 ? result : FRAME_FAILED;
}

static void handle_event(VinetLifecycle *life, int e, bool app_queue)
{
    vinet_log_event(app_queue ? "APP_EVENT" : "SYSTEM_EVENT", e);
    switch(e) {
    case SCE_APPMGR_SYSTEMEVENT_ON_ACTIVATE:
        vinet_lifecycle_event(life,VINET_ACTIVATE);
        vinet_log_event("ACTIVATE",0);
        break;
    case SCE_APPMGR_SYSTEMEVENT_ON_DEACTIVATE:
        vinet_lifecycle_event(life,VINET_DEACTIVATE);
        vinet_log_event("DEACTIVATE",0);
        break;
    case SCE_APPMGR_SYSTEMEVENT_ON_RESUME:
        vinet_lifecycle_event(life,VINET_RESUME);
        vinet_log_event("RESUME",0);
        break;
    case SCE_APPMGR_SYSTEMEVENT_REQUEST_QUIT:
        vinet_lifecycle_event(life,VINET_QUIT);
        vinet_log_event("QUIT_EVENT",0);
        break;
    }
}

/* AppMgr's queue-count API lets us drain only pending events, bounded to avoid
   monopolizing the system core. Suppress all input and rendering if state is
   unknown or the system overlay covers us. */
static bool poll_lifecycle(VinetLifecycle *life)
{
    SceAppMgrAppState s = {0};
    int rc = _sceAppMgrGetAppState(&s,sizeof(s),PSP2_SDK_VERSION);
    if (rc < 0) {
        if (life->state_known) vinet_log_event("APP_STATE_ERROR",rc);
        vinet_lifecycle_observe(life,false,true);
        return false;
    }
    if (!life->state_known || life->overlay != !!s.isSystemUiOverlaid)
        vinet_log_event("SYSTEM_UI_OVERLAY",!!s.isSystemUiOverlaid);
    if (s.systemEventNum > MAX_EVENTS || s.appEventNum > MAX_EVENTS)
        vinet_log_event("EVENT_BACKLOG",1);
    /* Run system events first, then application events. In each queue preserve
       order. If events arrive while draining, the next iteration handles them. */
    bool ok = true;
    for (unsigned i=0; i<s.systemEventNum && i<MAX_EVENTS; ++i) {
        SceAppMgrSystemEvent e={0};
        rc=sceAppMgrReceiveSystemEvent(&e);
        if (rc < 0) { vinet_log_event("SYSTEM_EVENT_ERROR",rc); ok=false; break; }
        handle_event(life,e.systemEvent,false);
    }
    for (unsigned i=0; i<s.appEventNum && i<MAX_EVENTS; ++i) {
        SceAppMgrEvent e={0};
        rc=_sceAppMgrReceiveEvent(&e);
        if (rc < 0) { vinet_log_event("APP_EVENT_ERROR",rc); ok=false; break; }
        handle_event(life,e.event,true);
    }
    /* Check overlay/queues again before allowing a frame or controller read. */
    SceAppMgrAppState after={0};
    rc = _sceAppMgrGetAppState(&after,sizeof(after),PSP2_SDK_VERSION);
    bool drained=ok && rc>=0 && !after.systemEventNum && !after.appEventNum;
    vinet_lifecycle_observe(life,drained,rc<0 || !!after.isSystemUiOverlaid);
    return true;
}

#if defined(VINET_UI_060_RELEASE) && defined(VINET_MANAGER_UI)
#ifdef VINET_UI_062_RELEASE
static VinetUiNetwork ui_net=VINET_UI_NETWORK_INIT;
static void ui_net_end(void){vinet_ui_network_end(&ui_net);}
#else
static bool ui_net_loaded,ui_net_owned,ui_net_module_owned;
static void ui_net_init(void){
    int rc=sceSysmoduleIsLoaded(SCE_SYSMODULE_NET);
    if(rc==SCE_SYSMODULE_LOADED){ui_net_loaded=true;}
    else {rc=sceSysmoduleLoadModule(SCE_SYSMODULE_NET);ui_net_loaded=rc>=0;ui_net_module_owned=ui_net_loaded;}
    vinet_log_event("UI_NET_MODULE",rc);
    if(ui_net_loaded){rc=sceNetCtlInit();ui_net_owned=rc>=0;vinet_log_event("UI_NETCTL_INIT",rc);}
}
static void ui_net_end(void){
    if(ui_net_owned){sceNetCtlTerm();ui_net_owned=false;}
    if(ui_net_module_owned){sceSysmoduleUnloadModule(SCE_SYSMODULE_NET);ui_net_module_owned=false;}ui_net_loaded=false;
}
#endif
static VinetUiStatus sample_ui_status(void){
#ifndef VINET_UI_062_RELEASE
    static int last_device=-999,last_state=-999,last_wifi=-999;
#endif
    VinetUiStatus v={.battery=-1,.network=VNET_UNKNOWN};
    int level=scePowerGetBatteryLifePercent();if(level>=0&&level<=100)v.battery=level;
    v.charging=scePowerIsBatteryCharging()>0;
#ifdef VINET_UI_062_RELEASE
    v.network=vinet_ui_network_poll(&ui_net,sceKernelGetProcessTimeWide());
#else
    if(ui_net_loaded){
        int state,device,wifi;
        v.network=vinet_network_query(&state,&device,&wifi);
        if(state!=last_state){vinet_log_event("UI_NETWORK_STATE",state);last_state=state;}
        if(device!=last_device){vinet_log_event("UI_NETWORK_DEVICE",device);last_device=device;}
        if(wifi!=last_wifi){vinet_log_event("UI_NETWORK_WIFI_EVIDENCE",wifi);last_wifi=wifi;}
    }
    /* Only use the live service as fallback when the UI cannot identify
       the interface. An explicit disconnected state is authoritative. */
    unsigned service_net=vinet_audio_network_kind();
    if(v.network==VNET_UNKNOWN||(v.network==VNET_ON&&(service_net==VNET_WIFI||service_net==VNET_MOBILE)))v.network=service_net==VNET_UNKNOWN?v.network:service_net;
#endif
#ifdef VINET_UI_066_RELEASE
    static int logged_battery=-2,logged_charge=-1;
    if(logged_battery!=v.battery){logged_battery=v.battery;vinet_log_event("UI_BATTERY_PERCENT",v.battery);}
    if(logged_charge!=(int)v.charging){logged_charge=v.charging;vinet_log_event("UI_BATTERY_CHARGING",v.charging);}
#endif
#ifdef VINET_UI_0623_RELEASE
    /* Reuse the existing foreground status poll; no additional timer/thread.
       The local RTC reflects the console timezone and 24-hour time. */
    if(settings.show_clock){
        SceDateTime local={0};
        if(sceRtcGetCurrentClockLocalTime(&local)>=0&&local.hour<24&&local.minute<60){
            v.clock_minute=60u*local.hour+local.minute;v.clock_known=true;
        }
    }
#endif
    v.seconds=vinet_audio_played_seconds();
    v.traffic=vinet_audio_received_bytes();
    if(manager.mode==VM_STATS){
        SceAppMgrBudgetInfo b={.size=sizeof(b)};
        if(sceAppMgrGetBudgetInfo(&b)==0&&b.total_user_rw_mem>=b.free_user_rw){
            v.ui_memory=b.total_user_rw_mem-b.free_user_rw;v.memory_known=true;
        }
    }
    return v;
}
#endif
#if defined(VINET_UI_061_RELEASE) && defined(VINET_MANAGER_UI)
static bool touch_initialized,touch_owned,touch_available;
static int touch_min_x,touch_min_y,touch_max_x,touch_max_y;
static VinetGesture touch_gesture;
static void touch_reset(void){vinet_gesture_reset(&touch_gesture);}
static void touch_init(void){
    if(touch_initialized)return;
    touch_initialized=true;
    SceTouchPanelInfo panel={0};int rc=sceTouchGetPanelInfo(SCE_TOUCH_PORT_FRONT,&panel);
    vinet_log_event("TOUCH_PANEL_INFO",rc);
    if(rc<0||panel.maxDispX<=panel.minDispX||panel.maxDispY<=panel.minDispY)return;
    touch_min_x=panel.minDispX;touch_min_y=panel.minDispY;touch_max_x=panel.maxDispX;touch_max_y=panel.maxDispY;
    SceTouchSamplingState previous=SCE_TOUCH_SAMPLING_STATE_STOP;
    rc=sceTouchGetSamplingState(SCE_TOUCH_PORT_FRONT,&previous);
    vinet_log_event("TOUCH_SAMPLING_STATE",rc<0?rc:(int)previous);
    if(rc<0)return;
    if(previous!=SCE_TOUCH_SAMPLING_STATE_START){
        rc=sceTouchSetSamplingState(SCE_TOUCH_PORT_FRONT,SCE_TOUCH_SAMPLING_STATE_START);
        vinet_log_event("TOUCH_SAMPLING_START",rc);
        if(rc<0)return;
        touch_owned=true;
    }
    touch_available=true;
}
static void touch_end(void){
    if(touch_owned){vinet_log_event("TOUCH_SAMPLING_RESTORE",sceTouchSetSamplingState(SCE_TOUCH_PORT_FRONT,SCE_TOUCH_SAMPLING_STATE_STOP));touch_owned=false;}
    touch_available=false;touch_reset();
}
static unsigned touch_poll(void){
    if(!settings.touch_enabled){touch_reset();return VM_TOUCH_NONE;}
    touch_init();if(!touch_available)return VM_TOUCH_NONE;
    SceTouchData data={0};int rc=sceTouchPeek(SCE_TOUCH_PORT_FRONT,&data,1);
    static int last_error;
    if(rc<=0){if(rc<0&&last_error!=rc){vinet_log_event("TOUCH_PEEK_ERROR",rc);last_error=rc;}if(rc<0)touch_reset();return VM_TOUCH_NONE;}
    int x=0,y=0;
    if(data.reportNum==1){
        int raw_x=data.report[0].x,raw_y=data.report[0].y;
        if(raw_x<touch_min_x)raw_x=touch_min_x;
        if(raw_x>touch_max_x)raw_x=touch_max_x;
        if(raw_y<touch_min_y)raw_y=touch_min_y;
        if(raw_y>touch_max_y)raw_y=touch_max_y;
        x=(raw_x-touch_min_x)*VINET_WIDTH/(touch_max_x-touch_min_x+1);
        y=(raw_y-touch_min_y)*VINET_HEIGHT/(touch_max_y-touch_min_y+1);
    }
    int step=vinet_manager_touch_scroll_step(&manager,x,y);
    if(!data.reportNum&&touch_gesture.down&&touch_gesture.dragged)vinet_log_event("UI_TOUCH_SCROLL_ROWS",touch_gesture.rows);
    VinetGestureEvent event=vinet_gesture_sample(&touch_gesture,data.reportNum,data.reportNum==1?data.report[0].id:0,x,y,step);
    if(event.kind==VGEST_SCROLL){
        bool changed=vinet_manager_scroll(&manager,&playlist,event.x,event.y,event.rows);
        return changed?VM_TOUCH_CHANGED:VM_TOUCH_NONE;
    }
    if(event.kind==VGEST_TAP)return vinet_manager_touch(&manager,&playlist,event.x,event.y,0,0);
    return VM_TOUCH_NONE;
}
#endif
int main(void)
{
    Display display={.id=-1,.stage_id=-1};
#ifdef VINET_BG_CLIENT
#if defined(VINET_UI_0612_RELEASE)
    #if defined(VINET_RELEASE_100)
    const char *start_label="START VI-NET RADIO 1.0.0";
    #elif defined(VINET_UI_0623_RELEASE)
    const char *start_label="START VI-NET RADIO 0.6.23 beta";
    #elif defined(VINET_UI_0622_RELEASE)
    const char *start_label="START VI-NET RADIO 0.6.22 beta";
#elif defined(VINET_UI_0621_RELEASE)
    const char *start_label="START VI-NET RADIO 0.6.21 beta";
#elif defined(VINET_UI_0620_RELEASE)
    const char *start_label="START VI-NET RADIO 0.6.20 beta";
    #elif defined(VINET_UI_0619_RELEASE)
    const char *start_label="START VI-NET RADIO 0.6.19 beta";
    #elif defined(VINET_UI_0618_RELEASE)
    const char *start_label="START VI-NET RADIO 0.6.18 beta";
    #elif defined(VINET_UI_0617_RELEASE)
    const char *start_label="START VI-NET RADIO 0.6.17 beta";
    #elif defined(VINET_MEM5_EXPERIMENT)
    const char *start_label="START VI-NET RADIO 0.6.16 beta (5 MiB budget probe)";
    #else
    const char *start_label="START VI-NET RADIO 0.6.15 beta";
    #endif
#elif defined(VINET_UI_0611_RELEASE)
    const char *start_label="START VI-NET RADIO 0.6.11 compressed receive recovery";
#elif defined(VINET_UI_0610_RELEASE)
    const char *start_label="START VI-NET RADIO 0.6.10 early body recovery";
#elif defined(VINET_UI_069_RELEASE)
    const char *start_label="START VI-NET RADIO 0.6.9 HTTP recovery";
#elif defined(VINET_UI_068_RELEASE)
    const char *start_label="START VI-NET RADIO 0.6.8 frame and TLS recovery";
#elif defined(VINET_UI_067_RELEASE)
    const char *start_label="START VI-NET RADIO 0.6.7 UI advisories";
#elif defined(VINET_UI_066_RELEASE)
    const char *start_label="START VI-NET RADIO 0.6.6 logging settings";
#elif defined(VINET_UI_065_RELEASE)
    const char *start_label="START VI-NET RADIO 0.6.5 frame transfer and native IME";
#elif defined(VINET_UI_064_RELEASE)
    const char *start_label="START VI-NET RADIO 0.6.4 quiet mode and incremental help";
#elif defined(VINET_UI_063_RELEASE)
    const char *start_label="START VI-NET RADIO 0.6.3 M3U catalog and playback settings";
#elif defined(VINET_UI_062_RELEASE)
    const char *start_label="START VI-NET RADIO 0.6.2 UI and independent network status";
#elif defined(VINET_UI_061_RELEASE)
    const char *start_label="START VI-NET RADIO 0.6.1 UI refinement";
#elif defined(VINET_UI_060_RELEASE)
    const char *start_label="START VI-NET RADIO 0.6.0 player controls";
#elif defined(VINET_TLS_RECOVERY_RELEASE)
    const char *start_label="START VI-NET RADIO 0.5.2 TLS recovery";
#elif defined(VINET_IME_LIVE_RELEASE)
    const char *start_label="START VI-NET RADIO 0.5.1 live IME";
#elif defined(VINET_MANAGER_UI)
    const char *start_label="START VI-NET RADIO 0.5.0 groups and settings";
#elif defined(VINET_REPEAT_ADOPT_PROBE)
    const char *start_label="START VI-NET RADIO 0.4.14 owner-exit BGM recovery";
#elif defined(VINET_LOCAL_ADOPT_PROBE)
    const char *start_label="START VI-NET RADIO 0.4.12 local BGM adoption probe";
#elif defined(VINET_BGM_RECOVERY_PROBE)
    const char *start_label="START VI-NET RADIO 0.4.11 BGM adoption probe";
#elif defined(VINET_POWER_PROBE)
    const char *start_label="START VI-NET RADIO 0.4.10 power probe";
#else
    const char *start_label="START VI-NET RADIO 0.4.9 network recovery probe";
#endif
#else
    const char *start_label="START VI-NET RADIO 0.2.8 BGM routing probe";
#endif
    bool log_ok = vinet_log_init() && vinet_log_event(start_label, 0);
    vinet_log_event("SESSION_PID",sceKernelGetProcessId());
#ifdef VINET_UI_066_RELEASE
    if(vinet_log_session_enabled()){
        uint64_t wall=(uint64_t)sceKernelGetSystemTimeWide();
        vinet_log_event("SESSION_SYSTEM_US_LO",(int)(uint32_t)wall);
        vinet_log_event("SESSION_SYSTEM_US_HI",(int)(uint32_t)(wall>>32));
    }
#endif
    vinet_log_event("THREAD_PRIORITY",sceKernelGetThreadCurrentPriority());
    vinet_log_event("THREAD_AFFINITY",sceKernelGetThreadCpuAffinityMask(0));
    SceAppMgrBudgetInfo info={.size=sizeof(info)};
    int rc=sceAppMgrGetBudgetInfo(&info);
    vinet_log_event("SYSTEM_BUDGET_QUERY",rc);
    if (rc != 0) {
        vinet_log_event("NOT_SYSTEM_MODE_OR_DENIED",rc);
        goto fail;
    }
    vinet_log_event("APP_MODE",info.app_mode);
    vinet_log_event("USER_RW_TOTAL_BYTES",(int)info.total_user_rw_mem);
    vinet_log_event("USER_RW_FREE_BYTES",(int)info.free_user_rw);
    vinet_log_event("CDRAM_TOTAL_BYTES",(int)info.total_cdram_mem);
    vinet_log_event("CDRAM_FREE_BYTES",(int)info.free_cdram_mem);
    vinet_log_event("PHYCONT_TOTAL_BYTES",(int)info.total_phycont_mem);

    VinetLifecycle life={.active=true};
    init_stage(&display);
    vinet_log_event("STAGING_ENABLED",display.stage!=NULL);
    SceAppMgrBudgetInfo after_stage={.size=sizeof(after_stage)};
    if(sceAppMgrGetBudgetInfo(&after_stage)==0)
        vinet_log_event("USER_RW_FREE_AFTER_STAGE",(int)after_stage.free_user_rw);
    vinet_audio_init();
#ifdef VINET_BG_CLIENT
#ifdef VINET_MANAGER_UI
    vinet_groups_init(&manager.groups,&playlist);
    VinetListLoad list_load=VINET_LIST_USER;
    for(unsigned k=0;k<VG_COUNT;k++){
#ifdef VINET_UI_068_RELEASE
        if(k==VG_DFM){
            vinet_log_event("GROUP_DFM_COUNT",manager.groups.count[k]);
            vinet_log_event("GROUP_DFM_LOAD",manager.groups.load[k]);
            continue;
        }
#endif
        vinet_log_event(k==VG_RUSSIAN?"GROUP_RUSSIAN_COUNT":k==VG_RECORD?"GROUP_RECORD_COUNT":"GROUP_CUSTOM_COUNT",manager.groups.count[k]);
        vinet_log_event(k==VG_RUSSIAN?"GROUP_RUSSIAN_LOAD":k==VG_RECORD?"GROUP_RECORD_LOAD":"GROUP_CUSTOM_LOAD",manager.groups.load[k]);
    }
#ifdef VINET_UI_066_RELEASE
    manager.log_requested=manager.log_active=vinet_log_session_enabled();
#endif
    manager.settings_readonly=!vinet_settings_load(&settings);
    vinet_log_event("SETTINGS_LOAD",!manager.settings_readonly);
#ifdef VINET_UI_0622_RELEASE
    manager.quick_requested_at_start=settings.quick_control!=0;
    manager.quick_active=manager.quick_requested_at_start&&vinet_quick_load();
    vinet_audio_quick_policy(manager.quick_active);
    vinet_log_event("UI_QUICK_REQUESTED",manager.quick_requested_at_start);
    vinet_log_event("UI_QUICK_ACTIVE",manager.quick_active);
#endif
#ifdef VINET_UI_0615_RELEASE
    vinet_manager_buffer_init(&manager,settings.compressed_buffer_kib);
    vinet_audio_buffer_policy(manager.buffer_effective,settings.reconnect_seconds);
#endif
    if(settings.language==VLANG_AUTO){settings.language=system_language();settings_dirty=!manager.settings_readonly;settings_due=0;}
#ifdef VINET_UI_066_RELEASE
    vinet_log_event("CONFIG_LANGUAGE",settings.language);
    vinet_log_event("CONFIG_LIGHT_THEME",settings.light);
    vinet_log_event("CONFIG_TOUCH_ENABLED",settings.touch_enabled);
    vinet_log_event("CONFIG_BUFFER_KIB",settings.compressed_buffer_kib);
    vinet_log_event("CONFIG_RECONNECT_ATTEMPTS",settings.reconnect_attempts);
    vinet_log_event("CONFIG_LAST_GROUP",settings.last_group);
    vinet_log_event("CONFIG_LOG_SESSION",manager.log_active);
#endif
    if(settings.last_group_file[0]){int k=vinet_group_find_file(settings.last_group_file);settings.last_group=k>=0?(unsigned)k:VINET_GROUP_MAX;}
    if(settings.last_station_url[0]&&settings.last_group<vinet_group_count()){manager.groups.focus=vinet_group_position(settings.last_group);manager.groups.top=manager.groups.focus>=VINET_PLAYLIST_VISIBLE?manager.groups.focus-VINET_PLAYLIST_VISIBLE+1:0;restore_pending=true;}
    vinet_log_event("GROUP_CATALOG_COUNT",vinet_group_count());
    for(unsigned k=VG_COUNT;k<vinet_group_count();k++){vinet_log_event("EXTERNAL_GROUP_COUNT",manager.groups.count[k]);vinet_log_event("EXTERNAL_GROUP_SKIPPED",manager.groups.skipped[k]);}
    if(!manager.settings_readonly&&vinet_settings_new_file())settings_dirty=true;
    diagnostic_manager_view(&manager,&settings);
#ifdef VINET_UI_060_RELEASE
#ifdef VINET_UI_062_RELEASE
    VinetUiStatus initial_status=sample_ui_status();diagnostic_system_view(&initial_status);
#else
    ui_net_init();
#endif
    uint64_t ui_status_at=0;unsigned ui_last_mode=VM_MAIN;
#endif
#else
    VinetListLoad list_load=vinet_playlist_load(&playlist);
    vinet_log_event("PLAYLIST_LOAD",list_load);
    vinet_log_event("PLAYLIST_COUNT",playlist.count);
    vinet_log_event("PLAYLIST_SKIPPED",playlist.skipped);
    int fallback=vinet_playlist_find(&playlist,VINET_RADIO_DEFAULT_URL);
    if(fallback>=0)vinet_playlist_select(&playlist,(unsigned)fallback);
#endif
    diagnostic_playlist_view(&playlist,-1,list_load);
    int active_station=-1,nav_direction=0;
    uint64_t nav_repeat_at=0;
#endif
    unsigned hb=0,frames_pending=2;
    unsigned generation_seen=0;
    uint64_t now=sceKernelGetProcessTimeWide();
    uint64_t display_start=now,retry_at=now,heartbeat_at=now+HEARTBEAT_US,refresh_at=now;
    uint64_t refresh_us=VINET_FRAME_15_US, last_proc=now;
    uint64_t audio_poll_max_us=0;
#ifdef VINET_UI_0620_RELEASE
    unsigned quick_last_mode=VM_MAIN;
#endif
    uint64_t last_wall=(uint64_t)sceKernelGetSystemTimeWide();
    uint64_t last_hb_wall=last_wall;
    unsigned last_hb_draw=0, last_loop_blocks=vinet_audio_blocks();
    vinet_log_event("FRAME_TARGET_FPS",vinet_frame_fps(refresh_us));
    unsigned state_errors=0,frame_failures=0,pair_waits=0,draw_count=0;
    bool previous_allow=false,buttons_armed=false,quiet_refresh=false;

    while (!life.quit) {
        now=sceKernelGetProcessTimeWide();
        /* Process time may exclude suspension. Compare against a second
           monotonic clock before any logging or frame work. */
        uint64_t wall=(uint64_t)sceKernelGetSystemTimeWide();
        uint64_t dw=wall-last_wall, dp=now-last_proc;
        unsigned blocks=vinet_audio_blocks();
        if (dw>500000u || dp>500000u) {
            vinet_log_event("LOOP_GAP_WALL_MS",(int)(dw/1000u));
            vinet_log_event("LOOP_GAP_PROCESS_MS",(int)(dp/1000u));
            vinet_log_event("LOOP_GAP_AUDIO_BLOCKS",(int)(blocks-last_loop_blocks));
        }
        last_wall=wall; last_proc=now; last_loop_blocks=blocks;
        uint64_t poll_started=sceKernelGetProcessTimeWide();
        vinet_audio_drain_log();
        uint64_t poll_us=sceKernelGetProcessTimeWide()-poll_started;
        if(poll_us>audio_poll_max_us)audio_poll_max_us=poll_us;
        VinetAudioState current_audio=vinet_audio_state();
#ifdef VINET_UI_0620_RELEASE
        if(manager.mode==VM_STATIONS && quick_last_mode!=VM_STATIONS)vq_clear_queue();
        quick_last_mode=manager.mode;
#endif
#ifdef VINET_BG_CLIENT
        int active=vinet_playlist_find(&playlist,vinet_audio_station_url());
#ifdef VINET_MANAGER_UI
        if(manager.groups.open<0)active=-1;
        list_load=manager.groups.open>=0?manager.groups.load[manager.groups.open]:VINET_LIST_USER;
#endif
#ifdef VINET_MANAGER_UI
        const char *playing_url=vinet_audio_station_url();
        if(strcmp(active_url,playing_url)){strcpy(active_url,playing_url);active_label[0]=0;active_group=-1;
            if(playing_url[0]&&!strcmp(pending_url,playing_url)){strcpy(active_label,pending_label);active_group=pending_group;}
#ifdef VINET_UI_0620_RELEASE
            const VqUpdate *qu=vinet_audio_quick_update();
            if(qu&&qu->group<vinet_group_count()&&!strcmp(qu->station.url,playing_url)&&qu->station.name[0]){
                strcpy(active_label,qu->station.name);active_group=(int)qu->group;
                if(manager.groups.open==active_group&&active>=0){vinet_groups_select(&manager.groups,&playlist,(unsigned)active_group,(unsigned)active);remember_selection(now);}
                else if(!manager.settings_readonly){settings.last_group=qu->group;strcpy(settings.last_group_file,vinet_group_file(qu->group));strcpy(settings.last_station_url,playing_url);settings_dirty=true;settings_due=now+1200000u;}
                vinet_log_event("UI_QUICK_SYNC",active_group);
            }
#endif
            display.stage_valid=false;}
        if(active>=0&&!active_label[0]){strcpy(active_label,playlist.items[active].name);active_group=manager.groups.open;display.stage_valid=false;}
        if(active_group>=0&&manager.groups.open!=active_group)active=-1;
        diagnostic_active_label(active_label);
#endif
        if(active!=active_station){active_station=active;display.stage_valid=false;}
        diagnostic_playlist_view(&playlist,active_station,list_load);
        if(diagnostic_stream_view(vinet_audio_stream_info()))display.stage_valid=false;
#endif
        if (!poll_lifecycle(&life)) {
            if (++state_errors == 1) vinet_log_event("STATE_QUERY_UNAVAILABLE",0);
            if (state_errors>=40) {
                vinet_log_event("STATE_QUERY_TIMEOUT",0);
                close_display(&display);
                goto fail;
            }
        } else state_errors=0;
        if (life.quit) break;
        bool allow=vinet_lifecycle_can_present(&life);
#ifdef VINET_MANAGER_UI
        if(vinet_ime_active()){
            if(!life.active){vinet_ime_cancel();manager.native_active=false;manager.notice=VN_IME_CLOSED;display.stage_valid=false;}
            else {
                static unsigned prev_ime_buttons;static bool prev_ime_touch;static uint64_t blink_anchor;
                SceCtrlData ip={0};sceCtrlPeekBufferPositive(0,&ip,1);unsigned edge=ip.buttons&~prev_ime_buttons;prev_ime_buttons=ip.buttons;
                unsigned old=vinet_ime_caret();
                if(edge&SCE_CTRL_LTRIGGER)vinet_ime_move(-1);
                if(edge&SCE_CTRL_RTRIGGER)vinet_ime_move(1);
                if(settings.touch_enabled){touch_init();if(touch_available){SceTouchData td={0};if(sceTouchPeek(SCE_TOUCH_PORT_FRONT,&td,1)>0){bool down=td.reportNum==1;if(down&&!prev_ime_touch){int x=(td.report[0].x-touch_min_x)*VINET_WIDTH/(touch_max_x-touch_min_x+1),y=(td.report[0].y-touch_min_y)*VINET_HEIGHT/(touch_max_y-touch_min_y+1);if(x>=38&&x<922&&y>=107&&y<149){extern unsigned diagnostic_caret_hit(const char*,unsigned,int);vinet_ime_set(diagnostic_caret_hit(manager.input,old,x));blink_anchor=now;}}prev_ime_touch=down;}}}
                char entered[VINET_URL_CAP];int done=vinet_ime_poll(entered,manager.use_url?VINET_URL_CAP:VINET_NAME_CAP);
#ifdef VINET_UI_066_RELEASE
                if(done!=VINET_IME_PENDING)vinet_log_event("UI_IME_POLL_RESULT",done);
#endif
                if(manager.caret!=vinet_ime_caret()||done==VINET_IME_CHANGED){manager.caret=vinet_ime_caret();blink_anchor=now;display.stage_valid=false;}
                bool visible=((now-blink_anchor)/500000u)%2==0;if(visible!=manager.caret_visible){manager.caret_visible=visible;display.stage_valid=false;}
                if(done==VINET_IME_CHANGED){
                    /* Update the application's own edit field while the OS
                       keyboard is open, not the saved station until Enter. */
                    strcpy(manager.input,entered);manager.notice=VN_NONE;
                    display.stage_valid=false;
                }else if(done==VINET_IME_PREVIEW_LIMIT){
                    manager.notice=VN_TEXT_LONG;display.stage_valid=false;
                }else if(done==VINET_IME_ACCEPT||done==VINET_IME_CANCEL){
                    manager.native_active=false;
                    vinet_manager_input_done(&manager,&playlist,done==VINET_IME_ACCEPT,done==VINET_IME_ACCEPT?entered:NULL);
                    display.stage_valid=false;buttons_armed=false;
                }else if(done==VINET_IME_LIMIT||done==VINET_IME_ERROR){
                    manager.native_active=false;manager.notice=done==VINET_IME_LIMIT?VN_TEXT_LONG:VN_IME_ERROR;
                    display.stage_valid=false;buttons_armed=false;
                }
            }
        }
#ifdef VINET_UI_060_RELEASE
        if(allow&&(now>=ui_status_at||manager.mode!=ui_last_mode||!previous_allow)){
            VinetUiStatus v=sample_ui_status();
            if(diagnostic_system_view(&v))display.stage_valid=false;
            ui_last_mode=manager.mode;
            ui_status_at=now+(manager.mode==VM_STATS?1000000u:3000000u);
        }
#endif
        if(allow&&!vinet_ime_active()&&settings_dirty&&now>=settings_due){save_selection();display.stage_valid=false;}
#endif
        #if defined(VINET_UI_061_RELEASE) && defined(VINET_MANAGER_UI)
        if(!allow||vinet_ime_active())touch_reset();
#ifdef VINET_UI_062_RELEASE
        if(!life.active&&(ui_net.loaded||ui_net.pool>=0))ui_net_end();
#endif
        #endif
        if (!allow) {
            if (previous_allow) {
                vinet_log_event("UI_PAUSED",0);
#ifdef VINET_BGM_RECOVERY_PROBE
                vinet_log_event("UI_PAUSED_WALL_MS",(int)((uint64_t)sceKernelGetSystemTimeWide()/1000ull));
#endif
                if (!close_display(&display)) goto fail;
                /* The staging buffer is private. Release it whenever a
                   foreground-loss event is actually delivered. No kernel
                   or process-priority overrides. */
                if(display.stage){free_stage(&display);vinet_log_event("STAGING_RELEASE_INACTIVE",0);}
            }
            buttons_armed=false;
#ifdef VINET_BG_CLIENT
            nav_direction=0;nav_repeat_at=0;
#endif
        } else {
            if (!previous_allow || life.generation!=generation_seen) {
                if (!close_display(&display)) goto fail;
                if(!display.stage){init_stage(&display);vinet_log_event("STAGING_RESTORE",display.stage!=NULL);}
                display.attempts=0;
                frame_failures=0;
                pair_waits=0;
                quiet_refresh=false;
                frames_pending=2;
                display_start=now;
                retry_at=now;
                refresh_at=now;
                generation_seen=life.generation;
                buttons_armed=false;
                vinet_log_event("UI_ACTIVE",(int)generation_seen);
#ifdef VINET_BGM_RECOVERY_PROBE
                vinet_log_event("UI_ACTIVE_WALL_MS",(int)((uint64_t)sceKernelGetSystemTimeWide()/1000ull));
#endif
            }
            if (!display.ready && now>=retry_at) {
                if (!try_display(&display)) {
                    if (display.fatal) goto fail;
                    retry_at=now+WAIT_RETRY_US;
                    if (now-display_start>=DISPLAY_TIMEOUT_US) {
                        vinet_log_event("SHARED_HANDOVER_TIMEOUT",0);
                        goto fail;
                    }
                } else {
                    frames_pending=2;
                    quiet_refresh=false;
                    refresh_at=now;
                }
            }
            /* The state snapshot changes on the next regular frame. No
               extra bursts of frames or verbose trace at Play/Stop. */
            if (display.ready && !frames_pending && now>=refresh_at) {
                frames_pending=1;
                quiet_refresh=true;
                display_start=now;
                retry_at=now;
            }
            if (display.ready && frames_pending && now>=retry_at && now>=refresh_at) {
                uint64_t frame_started=sceKernelGetProcessTimeWide();
                FrameResult r=present(&display,log_ok,(unsigned)current_audio|
#ifdef VINET_UI_0615_RELEASE
                    (vinet_audio_buffer_oom()?8192u:0u)|
#endif
                    (vinet_audio_main_test()?256u:0u)|(vinet_audio_source()==VINET_SOURCE_LOCAL_MP3?1024u:0u)|
#ifdef VINET_BG_CLIENT
                    (vinet_audio_source()==VINET_SOURCE_LOCAL_AAC?2048u:0u)|
#ifndef VINET_MANAGER_UI
                    (!strcmp(vinet_audio_station_url(),VINET_RADIO_TEST_AAC_URL)?4096u:0u)|
#endif
#endif
                    (refresh_us==VINET_FRAME_20_US?512u:0u),generation_seen,!quiet_refresh && pair_waits==0);
                if (r==FRAME_FAILED) {
                    if (!close_display(&display)) goto fail;
                    retry_at=now+WAIT_RETRY_US;
                    if (++frame_failures>=3) {
                        vinet_log_event("FRAME_RETRY_LIMIT",0);
                        goto fail;
                    }
                } else if (r==FRAME_WAITING) {
                    /* Missing initial pair is not a fatal frame failure.
                       Allow SDK a few iterations, then reopen with a delay. */
                    retry_at=now+WAIT_RETRY_US;
                    if (++pair_waits>=PAIR_REOPEN_AFTER) {
                        pair_waits=0;
                        if (!close_display(&display)) goto fail;
                    }
                } else {
                    --frames_pending;
                    ++draw_count;
                    if(display.last_draw_start_us){
                        uint64_t gap=frame_started-display.last_draw_start_us;
                        if(gap>display.draw_gap_max_us)display.draw_gap_max_us=gap;
                    }
                    display.last_draw_start_us=frame_started;
                    pair_waits=0;
                    frame_failures=0;
                    uint64_t period=refresh_us;
#if defined(VINET_UI_068_RELEASE) && defined(VINET_MANAGER_UI)
                    /* Keep 15 fps normally. Only yield a little more time to
                       the native keyboard when sustained contention occurs.
                       Restore the regular cadence immediately on close. */
                    if(vinet_ime_active()){
                        if(display.last_hold_us>30000u){
                            display.ime_fast=0;
                            if(display.ime_slow<3)++display.ime_slow;
                            if(display.ime_slow>=3&&!display.ime_throttled){
                                display.ime_throttled=true;vinet_log_event("FRAME_IME_TARGET_FPS",12);
                            }
                        }else{
                            display.ime_slow=0;
                            if(display.ime_fast<8)++display.ime_fast;
                            if(display.ime_fast>=8&&display.ime_throttled){
                                display.ime_throttled=false;vinet_log_event("FRAME_IME_TARGET_FPS",15);
                            }
                        }
                        if(display.ime_throttled)period=83333ull;
                    }else{
                        if(display.ime_throttled)vinet_log_event("FRAME_IME_TARGET_FPS",15);
                        display.ime_throttled=false;display.ime_slow=display.ime_fast=0;
                    }
#endif
                    refresh_at=vinet_frame_next(frame_started,sceKernelGetProcessTimeWide(),period);
                    if (!frames_pending) {
                        if (!quiet_refresh) vinet_log_event("SCREEN_READY",0);
                        quiet_refresh=false;
                    }
                }
                if (frames_pending && now-display_start>=DISPLAY_TIMEOUT_US) {
                    vinet_log_event("FRAME_PAIR_TIMEOUT",0);
                    close_display(&display);
                    goto fail;
                }
            }
            if (display.ready && display.pair.first
#ifdef VINET_MANAGER_UI
                && !vinet_ime_active()
#endif
            ) {
                SceCtrlData pad={0};
                rc=sceCtrlPeekBufferPositive(0,&pad,1);
                if (rc>0) {
#if defined(VINET_UI_061_RELEASE) && defined(VINET_MANAGER_UI)
                    const unsigned ui_keys=SCE_CTRL_UP|SCE_CTRL_DOWN|SCE_CTRL_LEFT|SCE_CTRL_RIGHT|SCE_CTRL_CROSS|SCE_CTRL_CIRCLE|SCE_CTRL_TRIANGLE|SCE_CTRL_SQUARE|SCE_CTRL_START|SCE_CTRL_LTRIGGER|SCE_CTRL_RTRIGGER|SCE_CTRL_SELECT;
                    if(pad.buttons&ui_keys)touch_reset();
                    else if(buttons_armed){
                        unsigned touch=touch_poll();
                        if(touch==VM_TOUCH_CHANGED){display.stage_valid=false;remember_selection(now);}
                        else if(touch!=VM_TOUCH_NONE){
                            static const unsigned touch_masks[]={SCE_CTRL_UP,SCE_CTRL_DOWN,SCE_CTRL_LEFT,SCE_CTRL_RIGHT,SCE_CTRL_CROSS,SCE_CTRL_CIRCLE,SCE_CTRL_TRIANGLE,SCE_CTRL_SQUARE,SCE_CTRL_START,SCE_CTRL_LTRIGGER,SCE_CTRL_RTRIGGER,SCE_CTRL_SELECT};
                            if(touch<sizeof(touch_masks)/sizeof(touch_masks[0])){pad.buttons=touch_masks[touch];display.stage_valid=false;vinet_log_event("UI_TOUCH_ACTION",touch);}
                        }
                    }
#endif
#ifdef VINET_MANAGER_UI
                    if(manager.mode!=VM_MAIN){
                        static const unsigned masks[]={SCE_CTRL_UP,SCE_CTRL_DOWN,SCE_CTRL_LEFT,SCE_CTRL_RIGHT,SCE_CTRL_CROSS,SCE_CTRL_CIRCLE,SCE_CTRL_TRIANGLE,SCE_CTRL_SQUARE,SCE_CTRL_START,SCE_CTRL_LTRIGGER,SCE_CTRL_RTRIGGER,SCE_CTRL_SELECT};
                        unsigned k=0;while(k<sizeof(masks)/sizeof(masks[0])&&!(pad.buttons&masks[k]))k++;
                        if(k==sizeof(masks)/sizeof(masks[0]))buttons_armed=true;
                        else if(buttons_armed){
                            buttons_armed=false;
                            if(k==VM_SQUARE&&manager.mode!=VM_KEYS)vinet_log_event("SQUARE_STOP_REQUEST",vinet_audio_stop());
                            else vinet_manager_key(&manager,&playlist,&settings,k);
#ifdef VINET_UI_066_RELEASE
                            if(manager.log_toggle_request){
                                manager.log_toggle_request=false;
                                bool next=!manager.log_requested;
                                if(vinet_log_set_requested(next)){
                                    manager.log_requested=next;
                                    manager.notice=next==manager.log_active?VN_LOG_UNCHANGED:next?VN_LOG_RESTART:VN_LOG_DISABLE_RESTART;
                                    vinet_log_event("CONFIG_LOG_NEXT_SESSION",next);
                                }else manager.notice=VN_LOG_SAVE_FAILED;
                            }
                            vinet_log_event("UI_MENU_MODE",(int)manager.mode);
#endif
                            if(manager.native_request){manager.native_request=false;manager.native_active=vinet_ime_begin(manager.input,manager.use_url);if(!manager.native_active)manager.notice=VN_IME_UNAVAILABLE;}
                            if(manager.list_changed){manager.list_changed=false;list_load=VINET_LIST_USER;vinet_log_event("PLAYLIST_EDIT_SAVED",playlist.count);remember_selection(now);}
                            else if(manager.mode==VM_MAIN)remember_selection(now);
                            if(manager.settings_changed){manager.settings_changed=false;settings_dirty=false;
#ifdef VINET_UI_0623_RELEASE
                                ui_status_at=0;
#endif
                                vinet_log_event("UI_CONFIG_SAVED",settings.language);
#ifdef VINET_UI_0615_RELEASE
                                vinet_audio_buffer_policy(manager.buffer_effective,settings.reconnect_seconds);
                                vinet_log_event("CONFIG_BUFFER_EFFECTIVE_KIB",manager.buffer_effective);
                                vinet_log_event("CONFIG_RECONNECT_SECONDS",settings.reconnect_seconds);
#endif
#ifdef VINET_UI_066_RELEASE
                                vinet_log_event("CONFIG_LIGHT_THEME",settings.light);
                                vinet_log_event("CONFIG_TOUCH_ENABLED",settings.touch_enabled);
                                vinet_log_event("CONFIG_BUFFER_KIB",settings.compressed_buffer_kib);
                                vinet_log_event("CONFIG_RECONNECT_ATTEMPTS",settings.reconnect_attempts);
#endif
                            }
                            display.stage_valid=false;
                        }
                    } else
#endif
                    {
#ifdef VINET_BG_CLIENT
                    int dir=(pad.buttons&SCE_CTRL_UP)?-1:(pad.buttons&SCE_CTRL_DOWN)?1:0;
#ifdef VINET_MANAGER_UI
                    if(pad.buttons&SCE_CTRL_LEFT)dir=-2;else if(pad.buttons&SCE_CTRL_RIGHT)dir=2;
#endif
                    if(!dir){nav_direction=0;nav_repeat_at=0;}
                    else if(buttons_armed&&(dir!=nav_direction||((dir==1||dir==-1)&&now>=nav_repeat_at))){
                        nav_repeat_at=now+(dir==nav_direction?125000u:350000u);
                        nav_direction=dir;
                        if(
#ifdef VINET_MANAGER_UI
                            vinet_manager_main_move(&manager,&playlist,dir==-2?VM_LEFT:dir==2?VM_RIGHT:dir<0?VM_UP:VM_DOWN)
#else
                            vinet_playlist_move(&playlist,dir)
#endif
                        ){
                            display.stage_valid=false;
#ifdef VINET_MANAGER_UI
                            remember_selection(now);
#endif
                        }
                    }
#endif
                    unsigned keys=pad.buttons & (SCE_CTRL_CROSS | SCE_CTRL_SQUARE | SCE_CTRL_TRIANGLE | SCE_CTRL_CIRCLE
#ifdef VINET_BG_CLIENT
                        | SCE_CTRL_SELECT
#ifndef VINET_MANAGER_UI
                        | SCE_CTRL_RTRIGGER | SCE_CTRL_LTRIGGER
#endif
#if defined(VINET_MANAGER_UI) || (defined(VINET_POWER_PROBE) && !defined(VINET_REPEAT_ADOPT_PROBE))
                        | SCE_CTRL_START
#endif
#endif
                    );
                    if (!keys) buttons_armed=true;
                    else if (buttons_armed) {
                        buttons_armed=false;
                        uint64_t action_at=sceKernelGetProcessTimeWide();
                        #ifdef VINET_MANAGER_UI
                        if(keys&SCE_CTRL_SELECT){vinet_manager_key(&manager,&playlist,&settings,VM_SELECT);display.stage_valid=false;}
                        else if(keys&SCE_CTRL_TRIANGLE){vinet_manager_key(&manager,&playlist,&settings,VM_TRIANGLE);display.stage_valid=false;}
                        else if((keys&SCE_CTRL_START)&&(current_audio==VINET_AUDIO_PLAYING||current_audio==VINET_AUDIO_STARTING||current_audio==VINET_AUDIO_BUFFERING||current_audio==VINET_AUDIO_RECONNECTING||current_audio==VINET_AUDIO_STOPPING)){vinet_log_event("START_STOP_REQUEST",vinet_audio_stop());}
                        else
#endif
                        if (keys & SCE_CTRL_SQUARE) {
                            bool ok=vinet_audio_stop();
                            vinet_log_event("SQUARE_STOP_REQUEST",ok);
                        }
#ifndef VINET_MANAGER_UI
                        else if (keys & SCE_CTRL_TRIANGLE) {
                            bool ok=vinet_audio_play_profile(true);
                            vinet_log_event("TRIANGLE_TEST_REQUEST",ok);
                        #ifdef VINET_BG_CLIENT
#if defined(VINET_POWER_PROBE) && !defined(VINET_REPEAT_ADOPT_PROBE)
                        } else if (keys & SCE_CTRL_START) {
                            if(vinet_audio_state()==VINET_AUDIO_PLAYING){
                                if(scePowerIsLowBattery()==0){
#ifdef VINET_BGM_RECOVERY_PROBE
                                    vinet_log_event("SCREEN_OFF_WALL_MS",(int)((uint64_t)sceKernelGetSystemTimeWide()/1000ull));
#endif
                                    int off=scePowerRequestDisplayOff();
                                    vinet_log_event("SCREEN_OFF_REQUEST",off);
                                }else vinet_log_event("SCREEN_OFF_LOW_BATTERY",1);
                            }else vinet_log_event("SCREEN_OFF_NOT_PLAYING",0);
#endif
                        } else if (keys & SCE_CTRL_SELECT) {
                            bool ok=vinet_audio_play_url(VINET_RADIO_TEST_AAC_URL);
                            vinet_log_event("SELECT_RECORD_AAC_TEST",ok);
                        } else if (keys & SCE_CTRL_LTRIGGER) {
                            bool ok=vinet_audio_play_source(VINET_SOURCE_LOCAL_AAC);
                            vinet_log_event("L_LOCAL_AAC_REQUEST",ok);
                        } else if (keys & SCE_CTRL_RTRIGGER) {
                            bool ok=vinet_audio_play_source(VINET_SOURCE_LOCAL_MP3);
                            vinet_log_event("R_LOCAL_MP3_REQUEST",ok);
#endif
                        }
#endif
                        else if (keys & SCE_CTRL_CIRCLE) {
#ifdef VINET_MANAGER_UI
                            manager.main_focus=VM_FOCUS_LIST;display.stage_valid=false;
                            if(manager.groups.open>=0){vinet_groups_close(&manager.groups,&playlist);}
#else
                            refresh_us=vinet_frame_toggle(refresh_us);
                            vinet_log_event("FRAME_TARGET_FPS",vinet_frame_fps(refresh_us));
#endif
                        } else if (keys & (SCE_CTRL_CROSS
#ifdef VINET_MANAGER_UI
                            | SCE_CTRL_START
#endif
                        )) {
                            #ifdef VINET_BG_CLIENT
                            bool ok=false;
#ifdef VINET_MANAGER_UI
                            unsigned action=(keys&SCE_CTRL_START)?VM_CONFIRM_LIST:vinet_manager_main_confirm(&manager);
                            if(action==VM_CONFIRM_HANDLED){
                                if(manager.native_request){manager.native_request=false;manager.native_active=vinet_ime_begin(manager.input,manager.use_url);if(!manager.native_active)manager.notice=VN_IME_UNAVAILABLE;}
                                display.stage_valid=false;
                            }else if(action==VM_CONFIRM_STOP){
#ifdef VINET_UI_069_RELEASE
                                vinet_log_event("UI_FOCUS_STOP_CONFIRM",0);
#endif
                                ok=vinet_audio_stop();display.stage_valid=false;}
#ifdef VINET_UI_0619_RELEASE
                            else if(action==VM_CONFIRM_PREV||action==VM_CONFIRM_NEXT){
                                VinetAudioState a=vinet_audio_state();
                                /* While switching, use the pending station as the anchor; otherwise
                                   use the station owned by the playback token, never cursor focus. */
                                const char *anchor=active_url;int group=active_group;
                                if(a==VINET_AUDIO_STOPPING&&pending_url[0]){anchor=pending_url;group=pending_group;}
                                if(a!=VINET_AUDIO_STOPPED&&a!=VINET_AUDIO_ERROR&&anchor[0]&&group>=0&&(unsigned)group<vinet_group_count()){
                                    if(manager.groups.open!=group)vinet_groups_open(&manager.groups,&playlist,(unsigned)group);
                                    int i=vinet_playlist_find(&playlist,anchor);
                                    if(i>=0){
                                        int target=i+(action==VM_CONFIRM_NEXT?1:-1);
                                        if(target>=0&&target<(int)playlist.count&&playlist.items[target].type){
                                            if(vinet_groups_select(&manager.groups,&playlist,(unsigned)group,(unsigned)target)){
                                                ok=vinet_audio_play_url(playlist.items[target].url);
                                                if(ok){strcpy(pending_url,playlist.items[target].url);strcpy(pending_label,playlist.items[target].name);pending_group=group;remember_selection(now);
#ifdef VINET_UI_0620_RELEASE
                                                    quick_capture((unsigned)target,wall);
#endif
                                                }
                                            }
                                        }
                                    }
                                }
                                display.stage_valid=false;vinet_log_event("UI_STATION_STEP",ok);
                            }
#endif
                            else if(action==VM_CONFIRM_LIST&&vinet_groups_toggle_header(&manager.groups,&playlist)){
                                display.stage_valid=false;manager.notice=VN_NONE;
                                vinet_log_event("GROUP_OPEN",manager.groups.open);
                                if(manager.groups.open>=0){
                                    if(manager.groups.load[manager.groups.open]==VINET_LIST_ERROR)manager.notice=VN_GROUP_READ;
                                    if(restore_pending&&(unsigned)manager.groups.open==settings.last_group){
                                        restore_pending=false;int i=vinet_playlist_find(&playlist,settings.last_station_url);
                                        if(i>=0)vinet_groups_select(&manager.groups,&playlist,settings.last_group,(unsigned)i);
                                    }
                                }
                            }else
#endif
                            if(playlist.count&&playlist.items[playlist.selected].type!=0
#ifdef VINET_MANAGER_UI
                                &&vinet_groups_selected(&manager.groups,&playlist)>=0
#endif
                            ){
                                ok=vinet_audio_play_url(playlist.items[playlist.selected].url);
#ifdef VINET_MANAGER_UI
                                if(ok){strcpy(pending_url,playlist.items[playlist.selected].url);strcpy(pending_label,playlist.items[playlist.selected].name);pending_group=manager.groups.open;
                                    if(!strcmp(pending_url,active_url)){strcpy(active_label,pending_label);active_group=pending_group;display.stage_valid=false;}
                                    remember_selection(now);
#ifdef VINET_UI_0620_RELEASE
                                    quick_capture(playlist.selected,wall);
#endif
                                }
#endif
                                vinet_log_event("X_STATION_INDEX",(int)playlist.selected+1);
                            }else vinet_log_event("X_STATION_UNSUPPORTED",0);
#else
                            bool ok=vinet_audio_play();
#endif
                            vinet_log_event("X_PLAY_REQUEST",ok);
                        }
                        vinet_log_event("CONTROL_ACTION_US",(int)(sceKernelGetProcessTimeWide()-action_at));
                    }
                    }
                }
            }
        }
        previous_allow=allow;
        now=sceKernelGetProcessTimeWide();
        if (now>=heartbeat_at) {
            ++hb;
            vinet_log_event(!life.active ? "HEARTBEAT_BACKGROUND" :
                            allow ? "HEARTBEAT_FOREGROUND" :
                                    "HEARTBEAT_UI_SUPPRESSED",(int)hb);
            vinet_log_event("HEARTBEAT_DRAW_COUNT",(int)draw_count);
            vinet_log_event("HEARTBEAT_AUDIO_STATE",vinet_audio_state());
            vinet_log_event("HEARTBEAT_AUDIO_BLOCKS",(int)vinet_audio_blocks());
            uint64_t hw=(uint64_t)sceKernelGetSystemTimeWide();
            uint64_t elapsed=hw-last_hb_wall;
            if(elapsed) vinet_log_event("HEARTBEAT_FPS_X1000",(int)((uint64_t)(draw_count-last_hb_draw)*1000000000u/elapsed));
            last_hb_wall=hw; last_hb_draw=draw_count;
            vinet_log_event("FRAME_HOLD_MAX_US",(int)display.hold_max_us);
            vinet_log_event("FRAME_COPY_MAX_US",(int)display.copy_max_us);
#ifdef VINET_UI_068_RELEASE
            vinet_log_event("FRAME_DMA_TOTAL",(int)display.dma_frames);
            vinet_log_event("FRAME_DMA_DISABLED",display.dma_disabled);
#endif
            vinet_log_event("FRAME_HOLD_OVER_20MS",(int)display.slow_frames);
            vinet_log_event("FRAME_PREP_MAX_US",(int)display.prep_max_us);
            vinet_log_event("FRAME_DRAW_GAP_MAX_US",(int)display.draw_gap_max_us);
            vinet_log_event("AUDIO_POLL_MAX_US",(int)audio_poll_max_us);
            display.prep_max_us=display.draw_gap_max_us=audio_poll_max_us=0;
            display.hold_max_us=display.copy_max_us=0;display.slow_frames=0;
            heartbeat_at=now+HEARTBEAT_US;
        }
        /* No rendering/polling controller when inactive; sleep between checks. */
        unsigned sleep_us=allow?LOOP_FAST_US:250000u;
#ifdef VINET_MANAGER_UI
        /* Process native keyboard events promptly even if the system
           temporarily owns the display. Do not bypass framebuffer guards. */
        if(vinet_ime_active()&&sleep_us>30000u)sleep_us=30000u;
#endif
        if(allow && display.ready && refresh_at>now && refresh_at-now<sleep_us)
            sleep_us=(unsigned)(refresh_at-now);
        sceKernelDelayThread(sleep_us?sleep_us:1000u);
    }
    #ifdef VINET_MANAGER_UI
    vinet_ime_cancel();save_selection();
#ifdef VINET_UI_060_RELEASE
    ui_net_end();
#if defined(VINET_UI_061_RELEASE) && defined(VINET_MANAGER_UI)
    touch_end();
#endif
#endif
#endif
    if (!close_display(&display)) goto fail;
    free_stage(&display);
    if (!vinet_audio_shutdown()) {
        vinet_log_event("EXIT_AUDIO_JOIN_ERROR",0);
        vinet_log_shutdown();
        sceKernelExitProcess(1);
        return 1;
    }
    vinet_log_event("EXIT_NORMAL",0);
    vinet_log_shutdown();
    sceKernelExitProcess(0);
    return 0;
fail:
#if defined(VINET_UI_060_RELEASE) && defined(VINET_MANAGER_UI)
    ui_net_end();
#if defined(VINET_UI_061_RELEASE) && defined(VINET_MANAGER_UI)
    touch_end();
#endif
#endif
#ifdef VINET_MANAGER_UI
    vinet_ime_cancel();
#endif
    free_stage(&display);
    vinet_audio_shutdown();
    vinet_log_event("EXIT_ERROR",-1);
    vinet_log_shutdown();
    sceKernelExitProcess(1);
    return 1;
}
