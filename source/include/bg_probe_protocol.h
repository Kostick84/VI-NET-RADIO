#ifndef VINET_BG_PROBE_PROTOCOL_H
#define VINET_BG_PROBE_PROTOCOL_H
#include <stdint.h>
#include <stdbool.h>
#include "audio_probe.h"
#include "radio_url.h"
#include "stream_info.h"
#ifdef VINET_UI_0621_RELEASE
#include "quick_control.h"
#include <stddef.h>
#endif
/* One resident service per UI session. Each Play has its own token.
   expires is a bounded admission deadline for ALL Play messages, and a
   playback deadline for diagnostics only (or an unverified radio owner). */
#define BG_MAGIC 0x564e423fu
#ifdef VINET_UI_066_RELEASE
/* Same request layout/size; distinguish the log mode latched at UI startup.
   Status messages still use BG_MAGIC; never change mode on resident replay. */
#define BG_MAGIC_LOG 0x564e4240u
#ifdef VINET_UI_0622_RELEASE
#define BG_MAGIC_QUICK 0x564e4241u
#define BG_MAGIC_LOG_QUICK 0x564e4242u
#endif
#endif
static inline bool bg_request_magic(uint32_t magic){
    return magic==BG_MAGIC
#ifdef VINET_UI_066_RELEASE
        ||magic==BG_MAGIC_LOG
#ifdef VINET_UI_0622_RELEASE
        ||magic==BG_MAGIC_QUICK||magic==BG_MAGIC_LOG_QUICK
#endif
#endif
        ;
}
#ifdef VINET_UI_0622_RELEASE
static inline bool bg_request_quick(uint32_t magic){return magic==BG_MAGIC_QUICK||magic==BG_MAGIC_LOG_QUICK;}
static inline bool bg_request_log(uint32_t magic){return magic==BG_MAGIC_LOG||magic==BG_MAGIC_LOG_QUICK;}
#endif
#define BG_DURATION_MINUTES 5
#define BG_DURATION_US (BG_DURATION_MINUTES*60ull*1000000ull)
#define BG_IDLE_US 120000000ull
/* Frequent transitions are reported immediately; steady state uses fewer
   card transactions. Keep freshness wider than the heartbeat period. */
#define BG_STATUS_PERIOD_US 1000000ull
#define BG_STATUS_FRESH_US 2500000ull
#define BG_STATUS_LOST_US 8000000ull
#define BG_START_TIMEOUT_US 55000000ull
#define BG_STOP_TIMEOUT_US 20000000ull
#define BG_COMMAND_PERIOD_US 200000u
#define BG_DIR "ux0:/data/VINETRADIO/"
#define BG_REQUEST BG_DIR "bg043-request.bin"
#define BG_STATUS BG_DIR "bg043-status.bin"
typedef struct {
    uint64_t token, expires;
    uint32_t magic, action, owner, source; /* 1=start, 0=stop, 2=exit */
    char url[VINET_URL_CAP]; /* Immutable snapshot for this token. */
#ifdef VINET_UI_0615_RELEASE
    uint32_t buffer_kib,reconnect_seconds;
#endif
} BgRequest;
typedef struct {
    uint64_t token, updated;
    uint32_t magic, state, blocks, owner, resident, network;
    VinetStreamInfo info; /* valid only when matching token is PLAYING */
    uint64_t traffic_bytes;
    uint32_t content_blocks,service_pid;
#ifdef VINET_UI_0615_RELEASE
    uint32_t buffer_oom,reserved;
#endif
#ifdef VINET_UI_0621_RELEASE
    VqDisplay quick_display;
#endif
} BgStatus;
#ifdef VINET_UI_0621_RELEASE
_Static_assert(sizeof(BgRequest)==552 && sizeof(BgStatus)==VQ_STATUS_SIZE && offsetof(BgStatus,quick_display)==VQ_STATUS_PREFIX_SIZE && offsetof(BgStatus,reserved)==VQ_STATUS_CAP_OFFSET,"extended IPC layout");
#elif defined(VINET_UI_0615_RELEASE)
_Static_assert(sizeof(BgRequest)==552 && sizeof(BgStatus)==272,"IPC layout");
#else
_Static_assert(sizeof(BgRequest)==544 && sizeof(BgStatus)==264,"IPC layout");
#endif
static inline bool bg_valid_request(const BgRequest *r,uint64_t now)
{
    return bg_request_magic(r->magic) && r->token && r->owner && r->source<=VINET_SOURCE_LOCAL_AAC &&
           (r->source==VINET_SOURCE_RADIO?(!r->url[0]||vinet_url_type(r->url,sizeof(r->url))!=0):!r->url[0]) &&
#ifdef VINET_UI_0615_RELEASE
           (r->buffer_kib==128||r->buffer_kib==256||r->buffer_kib==512||r->buffer_kib==1024
#ifndef VINET_UI_0617_RELEASE
            ||r->buffer_kib==2048
#endif
            ) &&
           (r->reconnect_seconds==3||r->reconnect_seconds==5||r->reconnect_seconds==10) &&
#endif
           r->action==1 && r->expires>now && r->expires-now<=BG_DURATION_US;
}
static inline bool bg_playback_expired(const BgRequest *r,uint64_t now,bool owner_verified)
{
    return now>=r->expires && (r->source!=VINET_SOURCE_RADIO || !owner_verified);
}
static inline bool bg_valid_status(const BgStatus *s,uint64_t token)
{
    return token && s->magic==BG_MAGIC && s->token==token &&
           s->state<=VINET_AUDIO_BUFFERING && s->resident<=1 && s->network<=VNET_MOBILE;
}
bool bg_read(const char *path,void *p,unsigned n);
bool bg_write(const char *path,const void *p,unsigned n);
#endif
