#ifndef VINET_MANAGER_H
#define VINET_MANAGER_H
#include "groups.h"
#include "settings.h"
enum {VM_MAIN,VM_MENU,VM_EDIT,VM_DELETE,VM_SEARCH,VM_KEYS,VM_STATS,VM_HELP,VM_STATIONS};
enum {VM_UP,VM_DOWN,VM_LEFT,VM_RIGHT,VM_OK,VM_BACK,VM_TRIANGLE,VM_SQUARE,VM_START,VM_L,VM_R,VM_SELECT};
enum {VM_FOCUS_LIST,VM_FOCUS_SETTINGS,VM_FOCUS_SEARCH,VM_FOCUS_STATS,VM_FOCUS_HELP,VM_FOCUS_PLAY,VM_FOCUS_STOP,VM_FOCUS_PREV,VM_FOCUS_NEXT};
enum {VM_MENU_STATIONS,VM_MENU_THEME,VM_MENU_LANGUAGE,VM_MENU_TOUCH,
#ifdef VINET_UI_0623_RELEASE
VM_MENU_CLOCK,
#endif
VM_MENU_BUFFER,VM_MENU_RECONNECT,
#ifdef VINET_UI_0615_RELEASE
VM_MENU_INTERVAL,
#endif
#ifdef VINET_UI_0622_RELEASE
VM_MENU_QUICK,
#endif
#ifdef VINET_UI_066_RELEASE
VM_MENU_LOG,
#endif
VM_MENU_BACK,VM_MENU_COUNT};
#ifdef VINET_UI_0623_RELEASE
enum { VM_MENU_Y=72, VM_MENU_STEP=46, VM_MENU_HEIGHT=40, VM_MENU_VIEW_BOTTOM=459, VM_MENU_SCROLL_STEP=24, VM_MENU_CARD_W=436 };
#elif defined(VINET_UI_0618_RELEASE)
enum { VM_MENU_Y=72, VM_MENU_STEP=38, VM_MENU_HEIGHT=32, VM_MENU_VIEW_BOTTOM=459, VM_MENU_SCROLL_STEP=24 };
#elif defined(VINET_UI_0617_RELEASE)
enum { VM_MENU_Y=72, VM_MENU_STEP=34, VM_MENU_HEIGHT=32 };
#elif defined(VINET_UI_0615_RELEASE)
enum { VM_MENU_Y=80, VM_MENU_STEP=32, VM_MENU_HEIGHT=28 };
#else
enum { VM_MENU_Y=110, VM_MENU_STEP=40, VM_MENU_HEIGHT=36 };
#endif
enum {VM_DROP_NONE,VM_DROP_STATIONS,VM_DROP_LANGUAGE};
/* Keep normal menu geometry. Compact only the expanded list so the seventh
   option and restart notice fit above the existing footer. */
static inline int vinet_menu_step(unsigned drop){
#ifdef VINET_UI_0618_RELEASE
    (void)drop; /* all settings rows have the same size, with a scrollable viewport */
#elif defined(VINET_UI_0615_RELEASE)
    if(drop!=VM_DROP_NONE)return 29;
#elif defined(VINET_UI_067_RELEASE)
    if(drop!=VM_DROP_NONE)return 32; /* reserve a line for the logging explanation */
#elif defined(VINET_UI_066_RELEASE)
    if(drop!=VM_DROP_NONE)return 36;
#else
    (void)drop;
#endif
    return VM_MENU_STEP;
}
static inline int vinet_menu_row_height(unsigned drop){
#ifdef VINET_UI_0618_RELEASE
    (void)drop;return VM_MENU_HEIGHT;
#elif defined(VINET_UI_0617_RELEASE)
    if(drop==VM_DROP_NONE)return VM_MENU_HEIGHT;
#endif
    return vinet_menu_step(drop)-4;
}
enum {VM_CONFIRM_LIST,VM_CONFIRM_HANDLED,VM_CONFIRM_PLAY,VM_CONFIRM_STOP,VM_CONFIRM_PREV,VM_CONFIRM_NEXT};
typedef struct {
    unsigned mode,focus,key_return,page,key_index,search_count,search_top;
    unsigned main_focus,menu_drop,drop_focus,help_scroll;
#ifdef VINET_UI_0618_RELEASE
    unsigned menu_scroll;
#ifdef VINET_UI_0623_RELEASE
    unsigned menu_tap_x; /* x+1 of a touch on a value row, consumed by VM_OK */
#endif
#endif
    VinetSearchHit results[VINET_SEARCH_MAX];
    VinetGroups groups;
    unsigned edit_group;
    unsigned station_zone, station_action, station_group_top, station_top;
    int edit_index;
    bool use_url,native_request,native_active,settings_changed,list_changed,readonly,settings_readonly;
    unsigned caret; bool caret_visible;
#ifdef VINET_UI_0615_RELEASE
    unsigned buffer_selected,buffer_effective;
#endif
    char name[VINET_NAME_CAP],url[VINET_URL_CAP],query[VINET_NAME_CAP],input[VINET_URL_CAP];
#ifdef VINET_UI_066_RELEASE
    bool log_requested,log_active,log_toggle_request;
#ifdef VINET_UI_0622_RELEASE
    bool quick_requested_at_start,quick_active;
#endif
#endif
    VinetNotice notice;
} VinetManager;
#ifdef VINET_UI_0615_RELEASE
/* Offset shared by renderer and hit-testing. Hide network explanations
   while a language dropdown is open (its rows use the extra space). */
static inline int vinet_menu_hint_gap(const VinetManager *m,unsigned row){
#ifdef VINET_UI_0623_RELEASE
    if(row==VM_MENU_BUFFER){
        if(m->buffer_selected>=1024)return 63+8;
        if(m->buffer_effective>=1024)return m->buffer_selected==128?21+8:0;
        return (m->buffer_selected==128?42:21)+8;
    }
    if(row==VM_MENU_RECONNECT||row==VM_MENU_LOG)return 42+8;
    if(row==VM_MENU_QUICK)return (m->quick_requested_at_start&&!m->quick_active?42:21)+8;
    return 0;
#else
    if(m->menu_drop!=VM_DROP_NONE)return 0;
    if(row==VM_MENU_BUFFER)return m->buffer_selected>=1024?60:20;
    if(row==VM_MENU_RECONNECT)return 20;
#ifdef VINET_UI_0622_RELEASE
    if(row==VM_MENU_QUICK)return 20;
#endif
    return 0;
#endif
}
static inline void vinet_manager_buffer_init(VinetManager *m,unsigned kib){m->buffer_selected=m->buffer_effective=kib;}
#ifdef VINET_UI_0618_RELEASE
static inline unsigned vinet_menu_dropdown_for(unsigned row){
#ifdef VINET_UI_0623_RELEASE
    (void)row;return VM_DROP_NONE; /* the two-column UI has direct choices */
#else
    return row==VM_MENU_STATIONS?VM_DROP_STATIONS:row==VM_MENU_LANGUAGE?VM_DROP_LANGUAGE:VM_DROP_NONE;
#endif
}
static inline int vinet_menu_dropdown_count(const VinetManager *m,unsigned row){
    unsigned drop=vinet_menu_dropdown_for(row);
    return drop!=VM_DROP_NONE&&drop==m->menu_drop?(drop==VM_DROP_STATIONS?3:2):0;
}
#ifdef VINET_UI_0623_RELEASE
/* Shared card geometry for drawing, touch and D-pad focus. Two columns, one
   viewport. Only the title/value area is actionable; hints remain read-only. */
static inline unsigned vinet_menu_col(unsigned row){
    return row==VM_MENU_BUFFER||row==VM_MENU_RECONNECT||row==VM_MENU_INTERVAL||row==VM_MENU_LOG;
}
static inline int vinet_menu_card_x(unsigned row){return vinet_menu_col(row)?490:34;}
/* Exact chip widths from the existing 18px atlas, including its 10px
   padding/minimum 26px width; the infinity mask needs 36px. The renderer
   and direct tap handler use the same positions, even after a language change. */
typedef struct { int left; unsigned count; unsigned char widths[5]; } VinetMenuChoices;
static inline VinetMenuChoices vinet_menu_choices(unsigned row,unsigned language){
    VinetMenuChoices v={0};
    bool ru=language==VLANG_RU;
    switch(row){
        case VM_MENU_THEME:v=(VinetMenuChoices){.count=2,.widths={ru?73:48,ru?81:49}};break;
        case VM_MENU_LANGUAGE:v=(VinetMenuChoices){.count=2,.widths={69,77}};break;
        case VM_MENU_BUFFER:v=(VinetMenuChoices){.count=4,.widths={ru?67:69,ru?67:69,ru?67:69,52}};break;
        case VM_MENU_RECONNECT:v=(VinetMenuChoices){.count=5,.widths={26,26,26,30,36}};break;
        case VM_MENU_INTERVAL:v=(VinetMenuChoices){.count=3,.widths={34,34,44}};break;
        default:return v;
    }
    v.left=vinet_menu_card_x(row)+VM_MENU_CARD_W-14-3*((int)v.count-1);
    for(unsigned i=0;i<v.count;i++)v.left-=v.widths[i];
    return v;
}
static inline int vinet_menu_choice_at(unsigned row,unsigned language,int x){
    VinetMenuChoices v=vinet_menu_choices(row,language);
    int left=v.left;
    for(unsigned i=0;i<v.count;i++){
        if(x>=left&&x<left+v.widths[i])return (int)i;
        left+=v.widths[i]+3;
    }
    return -1;
}
static inline unsigned vinet_menu_value_index(unsigned row,const VinetSettings *s){
    switch(row){
        case VM_MENU_THEME:return s->light?1:0;
        case VM_MENU_LANGUAGE:return s->language==VLANG_RU?1:0;
        case VM_MENU_BUFFER:return s->compressed_buffer_kib==128?0:s->compressed_buffer_kib==256?1:s->compressed_buffer_kib==512?2:3;
        case VM_MENU_RECONNECT:return s->reconnect_attempts<0?4:s->reconnect_attempts==0?0:s->reconnect_attempts==3?1:s->reconnect_attempts==5?2:3;
        case VM_MENU_INTERVAL:return s->reconnect_seconds==10?2:s->reconnect_seconds==5?1:0;
        default:return 0;
    }
}
static inline bool vinet_menu_restart_pending(const VinetManager *m,const VinetSettings *s){
    return ((m->buffer_selected>=1024)!=(m->buffer_effective>=1024))
        || (s&&((s->quick_control!=0)!=m->quick_requested_at_start))
        || (m->log_requested!=m->log_active);
}
static inline int vinet_menu_card_height(const VinetManager *m,unsigned row){
    return VM_MENU_HEIGHT+vinet_menu_hint_gap(m,row);
}
static inline int vinet_menu_row_top(const VinetManager *m,unsigned row){
    int top=VM_MENU_Y+6;
    for(unsigned i=0;i<row&&i<VM_MENU_BACK;i++){
        if(vinet_menu_col(i)!=vinet_menu_col(row))continue;
        top+=vinet_menu_card_height(m,i)+6+VM_MENU_STEP*vinet_menu_dropdown_count(m,i);
    }
    if(row==VM_MENU_LOG)top+=10;
    return top;
}
static inline int vinet_menu_content_end(const VinetManager *m){
    int left=vinet_menu_row_top(m,VM_MENU_QUICK)+vinet_menu_card_height(m,VM_MENU_QUICK);
    int right=vinet_menu_row_top(m,VM_MENU_LOG)+vinet_menu_card_height(m,VM_MENU_LOG);
    return (left>right?left:right)+6;
}
#else
static inline int vinet_menu_row_top(const VinetManager *m,unsigned row){
    int top=VM_MENU_Y,step=vinet_menu_step(m->menu_drop);
    for(unsigned i=0;i<row&&i<VM_MENU_BACK;i++){
        if(i==VM_MENU_LOG)top+=m->menu_drop==VM_DROP_NONE?12:4;
        top+=step+vinet_menu_hint_gap(m,i)+step*vinet_menu_dropdown_count(m,i);
    }
    if(row==VM_MENU_LOG)top+=m->menu_drop==VM_DROP_NONE?12:4;
    return top;
}
static inline int vinet_menu_content_end(const VinetManager *m){
    return vinet_menu_row_top(m,VM_MENU_LOG)+VM_MENU_HEIGHT+23
#if defined(VINET_UI_0619_RELEASE) && !defined(VINET_UI_0622_RELEASE)
        +(m->menu_drop==VM_DROP_NONE?48:0)
#endif
        ; /* attached logging hint and system integration note */
}
#endif
static inline int vinet_menu_scroll_max(const VinetManager *m){
    int n=vinet_menu_content_end(m)-VM_MENU_VIEW_BOTTOM;return n>0?n:0;
}
static inline int vinet_menu_scroll_offset(const VinetManager *m){
    int max=vinet_menu_scroll_max(m);return m->menu_scroll>(unsigned)max?max:(int)m->menu_scroll;
}
#endif
#endif
#ifdef VINET_UI_0618_RELEASE
enum {VM_HELP_SCROLL_MAX=458
#ifdef VINET_UI_0623_RELEASE
+176
#endif
,VM_HELP_SCROLL_STEP=24};
#else
enum {VM_HELP_SCROLL_MAX=408,VM_HELP_SCROLL_STEP=24};
#endif
enum {VM_TOUCH_CHANGED=254,VM_TOUCH_NONE=255};
int vinet_manager_touch_scroll_step(const VinetManager *m,int x,int y);
bool vinet_manager_scroll(VinetManager *m,VinetPlaylist *p,int x,int y,int rows);
unsigned vinet_manager_touch(VinetManager *m,VinetPlaylist *p,int x,int y,int dx,int dy);
bool vinet_manager_main_move(VinetManager *m,VinetPlaylist *p,unsigned key);
unsigned vinet_manager_main_confirm(VinetManager *m);
void vinet_manager_key(VinetManager *m,VinetPlaylist *p,VinetSettings *s,unsigned key);
void vinet_manager_input_done(VinetManager *m,VinetPlaylist *p,bool accept,const char *value);
uint32_t vinet_manager_key_char(unsigned page,unsigned index);
unsigned vinet_manager_key_count(unsigned page);
const char *vinet_manager_page_name(unsigned page);
#endif
