#ifndef VINET_DIAGNOSTIC_H
#define VINET_DIAGNOSTIC_H
#include <stdbool.h>
#include <stdint.h>
#ifdef VINET_BG_CLIENT
#include "playlist.h"
#include "stream_info.h"
#ifdef VINET_MANAGER_UI
#include "manager.h"
void diagnostic_manager_view(const VinetManager *m,const VinetSettings *s);
void diagnostic_active_label(const char *label);
#ifdef VINET_UI_061_RELEASE
enum { VINET_TRACK_X=550, VINET_TRACK_Y=211, VINET_TRACK_W=374, VINET_TRACK_H=32 };
void diagnostic_marquee(uint32_t *p,unsigned pitch,uint64_t now,unsigned audio_state,bool redrawn);
#ifdef VINET_UI_064_RELEASE
/* Cache describes ONLY the caller's existing private staging frame.
   Clear valid if its memory is freed, overwritten or recreated. */
typedef struct { unsigned scroll, language, body_rows; bool valid,light; } VinetHelpFrame;
bool diagnostic_prepare_help(uint32_t *p,unsigned pitch,VinetHelpFrame *cache);
#ifdef VINET_UI_065_RELEASE
typedef struct { unsigned language,body_rows; bool valid,light; } VinetImeFrame;
bool diagnostic_prepare_native_ime(uint32_t *p,unsigned pitch,VinetImeFrame *cache,unsigned state);
#endif
#endif
#endif
typedef struct {
    int battery; bool charging; unsigned network;
    uint64_t seconds,traffic;
    unsigned ui_memory; bool memory_known;
#ifdef VINET_UI_0623_RELEASE
    unsigned clock_minute; bool clock_known;
#endif
} VinetUiStatus;
bool diagnostic_system_view(const VinetUiStatus *status);
#endif
bool diagnostic_stream_view(const VinetStreamInfo *info);
void diagnostic_playlist_view(const VinetPlaylist *p,int active,VinetListLoad load);
#endif
enum { VINET_WIDTH = 960, VINET_HEIGHT = 544, VINET_PITCH = 960 };
/* The caller supplies VINET_PITCH * VINET_HEIGHT 32-bit pixels, A8B8G8R8. */
void diagnostic_draw(uint32_t *pixels, bool startup_log_ok);
void diagnostic_draw_system(uint32_t *pixels, unsigned pitch, bool startup_log_ok,
                            unsigned audio_state, unsigned generation);
/* Private packed staging frame to a validated destination pitch. */
bool diagnostic_copy_system(uint32_t *dst,unsigned pitch,const uint32_t *src);
#endif
