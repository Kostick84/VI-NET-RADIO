#ifndef VINET_GROUPS_H
#define VINET_GROUPS_H
#include "playlist.h"
/* Stable IDs are never translated or used as file names. */
enum { VG_RUSSIAN, VG_RECORD, VG_CUSTOM,
#ifdef VINET_UI_068_RELEASE
    VG_DFM,
#endif
    VG_COUNT };
/* Keep historical group IDs stable; list DFM before Custom visually. */
static inline unsigned vinet_group_position(unsigned k){
#ifdef VINET_UI_068_RELEASE
    if(k==VG_CUSTOM)return VG_DFM;
    if(k==VG_DFM)return VG_CUSTOM;
#endif
    return k;
}
static inline unsigned vinet_group_at_position(unsigned k){return vinet_group_position(k);}
#ifdef VINET_UI_068_RELEASE
#define VINET_GROUP_MAX 17u /* preserve 13 external group slots */
#else
#define VINET_GROUP_MAX 16u
#endif
#define VINET_GROUP_FILE_CAP 256u
#define VINET_SEARCH_MAX 768u
#define VINET_GROUP_DIR "ux0:/data/VINETRADIO/"
unsigned vinet_group_count(void);
const char *vinet_group_file(unsigned group);
const char *vinet_group_external_name(unsigned group);
int vinet_group_find_file(const char *file);
#define VINET_RECORD_USER "ux0:/data/VINETRADIO/record_radio.m3u"
#define VINET_RECORD_DEFAULT "app0:/record_radio.m3u"
#ifdef VINET_UI_068_RELEASE
#define VINET_DFM_FILE "DFM RADIO.m3u"
#define VINET_DFM_USER VINET_GROUP_DIR VINET_DFM_FILE
#define VINET_DFM_DEFAULT "app0:/dfm_radio.m3u"
#endif
#define VINET_CUSTOM_USER "ux0:/data/VINETRADIO/custom.m3u"
#ifdef VINET_UI_0612_RELEASE
#define VINET_CUSTOM_DEFAULT "app0:/custom_default.m3u"
#endif
typedef struct {unsigned count[VINET_GROUP_MAX],skipped[VINET_GROUP_MAX]; VinetListLoad load[VINET_GROUP_MAX]; int open; unsigned focus,top;} VinetGroups;
typedef struct {unsigned group,index; char name[VINET_NAME_CAP];} VinetSearchHit;
VinetListLoad vinet_playlist_load_group(VinetPlaylist *p,unsigned group);
unsigned vinet_playlist_search_all(const char *query,VinetSearchHit *out,unsigned cap);
void vinet_groups_init(VinetGroups *g,VinetPlaylist *p);
unsigned vinet_groups_rows(const VinetGroups *g,const VinetPlaylist *p);
/* index < 0 represents a group header. */
bool vinet_groups_row(const VinetGroups *g,const VinetPlaylist *p,unsigned row,unsigned *group,int *index);
bool vinet_groups_scroll(VinetGroups *g,VinetPlaylist *p,int rows);
bool vinet_groups_move(VinetGroups *g,VinetPlaylist *p,int delta);
bool vinet_groups_open(VinetGroups *g,VinetPlaylist *p,unsigned group);
void vinet_groups_close(VinetGroups *g,VinetPlaylist *p);
bool vinet_groups_toggle_header(VinetGroups *g,VinetPlaylist *p);
bool vinet_groups_select(VinetGroups *g,VinetPlaylist *p,unsigned group,unsigned index);
void vinet_groups_refresh(VinetGroups *g,VinetPlaylist *p);
int vinet_groups_selected(const VinetGroups *g,const VinetPlaylist *p);
#endif
