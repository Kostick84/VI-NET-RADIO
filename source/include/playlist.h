#ifndef VINET_PLAYLIST_H
#define VINET_PLAYLIST_H
#include "radio_url.h"
#include <stdint.h>
#define VINET_PLAYLIST_MAX 256u
#define VINET_NAME_CAP 96u
#define VINET_PLAYLIST_BYTES (192u*1024u)
#define VINET_PLAYLIST_VISIBLE 11u
#define VINET_PLAYLIST_USER "ux0:/data/VINETRADIO/playlist.m3u"
#define VINET_PLAYLIST_DEFAULT "app0:/default_playlist.m3u"
typedef struct {char name[VINET_NAME_CAP],url[VINET_URL_CAP];unsigned type;} VinetStation;
typedef struct {VinetStation items[VINET_PLAYLIST_MAX];unsigned count,skipped,selected,top,group;} VinetPlaylist;
typedef enum {VINET_LIST_ERROR=0,VINET_LIST_USER,VINET_LIST_SAVED_DEFAULT,VINET_LIST_DEFAULT_ONLY,VINET_LIST_RECOVERED} VinetListLoad;
bool vinet_playlist_parse(VinetPlaylist *p,const char *data,size_t size);
int vinet_playlist_find(const VinetPlaylist *p,const char *url);
void vinet_playlist_select(VinetPlaylist *p,unsigned index);
bool vinet_playlist_move(VinetPlaylist *p,int delta);
VinetListLoad vinet_playlist_load(VinetPlaylist *p);
typedef enum {VINET_EDIT_OK=0,VINET_EDIT_INVALID,VINET_EDIT_DUPLICATE,VINET_EDIT_FULL,VINET_EDIT_READ_ONLY,VINET_EDIT_IO} VinetEditResult;
VinetEditResult vinet_station_make(VinetStation *s,const char *name,const char *url);
bool vinet_playlist_match(const char *name,const char *query);
int vinet_playlist_format(const VinetPlaylist *p,char *data,size_t cap);
VinetEditResult vinet_playlist_update(VinetPlaylist *p,int index,const char *name,const char *url);
VinetEditResult vinet_playlist_delete(VinetPlaylist *p,unsigned index);
#endif
