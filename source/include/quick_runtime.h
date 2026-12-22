#ifndef VINET_QUICK_RUNTIME_H
#define VINET_QUICK_RUNTIME_H
#include "quick_control.h"
#include <psp2/types.h>
SceUID vqOpenPipe(const char* name);
int vqClosePipe(SceUID id);
#ifdef VINET_BG_CLIENT
#include "playlist.h"
bool vq_write_queue(const VinetPlaylist *playlist,unsigned group,unsigned index,uint32_t owner,uint64_t revision);
void vq_clear_queue(void);
const VqUpdate *vinet_audio_quick_update(void);
#ifdef VINET_UI_0622_RELEASE
void vinet_audio_quick_policy(bool enabled);
bool vinet_quick_load(void);
#endif
#endif
bool vq_read_neighbor(uint32_t owner,const char *url,uint32_t action,VqStation *station,uint32_t *group);
bool vq_read_current(uint32_t owner,const char *url,VqStation *station,uint32_t *group);
#endif
