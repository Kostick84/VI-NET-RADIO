#include "manager.h"
#include "utf8.h"
#include <string.h>
static const VinetNotice errors[]={VN_SAVED,VN_INVALID,VN_DUPLICATE,VN_FULL,VN_READONLY,VN_IO};
static const char *const pages[]={
    "abcdefghijklmnopqrstuvwxyz0123456789.-_:/?&= ",
    "ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789.-_:/?&= ",
    "абвгдеёжзийклмнопрстуфхцчшщъыьэюя ",
    "АБВГДЕЁЖЗИЙКЛМНОПРСТУФХЦЧШЩЪЫЬЭЮЯ ",
    "0123456789:/?&=.%_-+~!$'()*;,[]# "
};
const char *vinet_manager_page_name(unsigned p){static const char *const n[]={"abc","ABC","РУС малые","РУС большие","123 / SYMBOLS"};return n[p%5];}
unsigned vinet_manager_key_count(unsigned p){
    const char *s=pages[p%5];unsigned n=0;
    for(size_t i=0,l=strlen(s);i<l;n++){uint32_t cp;i+=vinet_utf8_next((const uint8_t*)s+i,l-i,&cp);}return n;
}
uint32_t vinet_manager_key_char(unsigned p,unsigned index){
    const char *s=pages[p%5];size_t l=strlen(s);
    for(size_t i=0;i<l;){uint32_t cp;i+=vinet_utf8_next((const uint8_t*)s+i,l-i,&cp);if(!index--)return cp;}return 0;
}
static void search(VinetManager *m,const VinetPlaylist *p){
    (void)p;m->search_top=m->focus=0;
    m->search_count=vinet_playlist_search_all(m->query,m->results,VINET_SEARCH_MAX);
}
static void keys(VinetManager *m,unsigned parent,const char *value,bool url,bool native){
    m->mode=VM_KEYS;m->key_return=parent;m->use_url=url;m->key_index=0;m->page=0;strcpy(m->input,value);
    m->native_request=native;m->native_active=false;
}
void vinet_manager_input_done(VinetManager *m,VinetPlaylist *p,bool accept,const char *value){
    if(m->mode!=VM_KEYS)return;
    size_t cap=m->use_url?VINET_URL_CAP:VINET_NAME_CAP;
    if(accept&&value){
        size_t n=0;while(n<cap&&value[n])n++;
        if(n==cap){m->notice=VN_TEXT_LONG;return;}
        char *dest=m->key_return==VM_SEARCH?m->query:m->use_url?m->url:m->name;
        memcpy(dest,value,n+1);
    }
    m->mode=m->key_return;m->native_request=false;m->native_active=false;
    if(m->mode==VM_SEARCH)search(m,p);
}
static void append(VinetManager *m){
    uint32_t c=vinet_manager_key_char(m->page,m->key_index);if(!c)return;
    size_t n=strlen(m->input),k=c<128?1:c<2048?2:3,cap=m->use_url?VINET_URL_CAP:VINET_NAME_CAP;
    if(n+k>=cap){m->notice=VN_TEXT_LONG;return;}
    if(k==1)m->input[n]=(char)c;
    else if(k==2){m->input[n]=(char)(0xc0|(c>>6));m->input[n+1]=(char)(0x80|(c&63));}
    else {m->input[n]=(char)(0xe0|(c>>12));m->input[n+1]=(char)(0x80|((c>>6)&63));m->input[n+2]=(char)(0x80|(c&63));}
    m->input[n+k]=0;
}
static void backspace(char *s){size_t n=strlen(s);if(n){do{--n;}while(n&&((unsigned char)s[n]&0xc0)==0x80);s[n]=0;}}
static void move(unsigned *v,unsigned max,unsigned key){
    if(key==VM_UP&&*v)(*v)--;
    if(key==VM_DOWN&&*v+1<max)(*v)++;
}
static void open_menu(VinetManager *m){
    m->mode=VM_MENU;m->focus=VM_MENU_STATIONS;m->menu_drop=VM_DROP_NONE;m->drop_focus=0;
#ifdef VINET_UI_0618_RELEASE
    m->menu_scroll=0;
#endif
}
static void leave_menu(VinetManager *m){
    m->mode=VM_MAIN;m->menu_drop=VM_DROP_NONE;m->main_focus=VM_FOCUS_LIST;
}
bool vinet_manager_main_move(VinetManager *m,VinetPlaylist *p,unsigned key){
    unsigned previous=m->main_focus;
    if(previous==VM_FOCUS_LIST){
        if(key==VM_UP){if(vinet_groups_move(&m->groups,p,-1))return true;m->main_focus=VM_FOCUS_SETTINGS;}
        else if(key==VM_DOWN)return vinet_groups_move(&m->groups,p,1);
        else if(key==VM_LEFT)m->main_focus=VM_FOCUS_SETTINGS;
        else if(key==VM_RIGHT)m->main_focus=VM_FOCUS_PLAY;
    }else if(previous>=VM_FOCUS_SETTINGS&&previous<=VM_FOCUS_HELP){
        if(key==VM_LEFT&&previous>VM_FOCUS_SETTINGS)m->main_focus--;
        else if(key==VM_RIGHT&&previous<VM_FOCUS_HELP)m->main_focus++;
        else if(key==VM_RIGHT&&previous==VM_FOCUS_HELP)m->main_focus=VM_FOCUS_PLAY;
        else if(key==VM_DOWN)m->main_focus=VM_FOCUS_LIST;
    }else{
#ifdef VINET_UI_0619_RELEASE
        if(key==VM_LEFT)m->main_focus=previous==VM_FOCUS_STOP?VM_FOCUS_PLAY:previous==VM_FOCUS_NEXT?VM_FOCUS_PREV:VM_FOCUS_LIST;
        else if(key==VM_RIGHT&&previous==VM_FOCUS_PLAY)m->main_focus=VM_FOCUS_STOP;
        else if(key==VM_RIGHT&&previous==VM_FOCUS_PREV)m->main_focus=VM_FOCUS_NEXT;
        else if(key==VM_UP)m->main_focus=previous==VM_FOCUS_PREV?VM_FOCUS_PLAY:previous==VM_FOCUS_NEXT?VM_FOCUS_STOP:VM_FOCUS_HELP;
        else if(key==VM_DOWN)m->main_focus=previous==VM_FOCUS_PLAY?VM_FOCUS_PREV:previous==VM_FOCUS_STOP?VM_FOCUS_NEXT:VM_FOCUS_LIST;
#else
        if(key==VM_LEFT)m->main_focus=previous==VM_FOCUS_STOP?VM_FOCUS_PLAY:VM_FOCUS_LIST;
        else if(key==VM_RIGHT&&previous==VM_FOCUS_PLAY)m->main_focus=VM_FOCUS_STOP;
        else if(key==VM_UP)m->main_focus=VM_FOCUS_HELP;
        else if(key==VM_DOWN)m->main_focus=VM_FOCUS_LIST;
#endif
    }
    return previous!=m->main_focus;
}
unsigned vinet_manager_main_confirm(VinetManager *m){
    m->notice=VN_NONE;
    switch(m->main_focus){
        case VM_FOCUS_SETTINGS:open_menu(m);return VM_CONFIRM_HANDLED;
        case VM_FOCUS_SEARCH:keys(m,VM_SEARCH,m->query,false,true);return VM_CONFIRM_HANDLED;
        case VM_FOCUS_STATS:m->mode=VM_STATS;return VM_CONFIRM_HANDLED;
        case VM_FOCUS_HELP:m->mode=VM_HELP;m->help_scroll=0;return VM_CONFIRM_HANDLED;
        case VM_FOCUS_PLAY:return VM_CONFIRM_PLAY;
        case VM_FOCUS_STOP:return VM_CONFIRM_STOP;
#ifdef VINET_UI_0619_RELEASE
        case VM_FOCUS_PREV:return VM_CONFIRM_PREV;
        case VM_FOCUS_NEXT:return VM_CONFIRM_NEXT;
#endif
        default:return VM_CONFIRM_LIST;
    }
}
static void station_command(VinetManager *m,VinetPlaylist *p,unsigned action){
    int selected=vinet_groups_selected(&m->groups,p);
    if(action!=0&&(selected<0||m->groups.open<0)){m->notice=VN_NO_STATION;return;}
    if(action!=0&&(p->group>=VG_COUNT||p->skipped||m->groups.load[m->groups.open]==VINET_LIST_ERROR)){m->notice=VN_READONLY;return;}
    m->edit_index=action==0?-1:selected;m->edit_group=action==0?(m->groups.open>=0&&(unsigned)m->groups.open<VG_COUNT?(unsigned)m->groups.open:VG_CUSTOM):(unsigned)m->groups.open;
    if(action==2){m->mode=VM_DELETE;m->focus=0;return;}
    m->mode=VM_EDIT;m->focus=0;
    if(action==0){m->name[0]=0;strcpy(m->url,"https://");}
    else {strcpy(m->name,p->items[selected].name);strcpy(m->url,p->items[selected].url);}
}
static void return_station_menu(VinetManager *m){
    m->mode=VM_STATIONS;m->station_zone=0;m->menu_drop=VM_DROP_NONE;
}
static void station_pick(VinetManager *m,VinetPlaylist *p,unsigned i){
    if(!p->count||m->groups.open<0)return;
    if(i>=p->count)i=p->count-1;
    vinet_groups_select(&m->groups,p,(unsigned)m->groups.open,i);
    if(i<m->station_top)m->station_top=i;
    if(i>=m->station_top+8)m->station_top=i-7;
}
static void station_group(VinetManager *m,VinetPlaylist *p,unsigned pos){
    if(pos>=vinet_group_count())return;
    if(m->groups.open==(int)vinet_group_at_position(pos))return;
    vinet_groups_open(&m->groups,p,vinet_group_at_position(pos));m->station_top=0;
    if(pos<m->station_group_top)m->station_group_top=pos;
    if(pos>=m->station_group_top+8)m->station_group_top=pos-7;
    station_pick(m,p,0);
}
static void station_open(VinetManager *m,VinetPlaylist *p){
    unsigned pos=m->groups.open<0?0:vinet_group_position((unsigned)m->groups.open);
    m->mode=VM_STATIONS;m->menu_drop=VM_DROP_NONE;m->station_zone=1;m->station_action=0;m->station_group_top=0;
    m->station_top=0;
    if(m->groups.open==(int)vinet_group_at_position(pos)){station_pick(m,p,p->selected);if(pos>=8)m->station_group_top=pos-7;}else station_group(m,p,pos);
}
#ifdef VINET_UI_0618_RELEASE
#ifdef VINET_UI_0623_RELEASE
static void menu_apply_choice(VinetManager *m,VinetSettings *s,unsigned row,unsigned value){
    VinetMenuChoices choices=vinet_menu_choices(row,s->language);
    if(value>=choices.count||value==vinet_menu_value_index(row,s))return;
    if(m->settings_readonly){m->notice=VN_SETTINGS_RO;return;}
    VinetSettings next=*s;
    switch(row){
        case VM_MENU_THEME:next.light=value;break;
        case VM_MENU_LANGUAGE:next.language=value?VLANG_RU:VLANG_EN;break;
        case VM_MENU_BUFFER:{static const unsigned values[]={128,256,512,1024};next.compressed_buffer_kib=values[value];break;}
        case VM_MENU_RECONNECT:{static const int values[]={0,3,5,10,-1};next.reconnect_attempts=values[value];break;}
        case VM_MENU_INTERVAL:{static const unsigned values[]={3,5,10};next.reconnect_seconds=values[value];break;}
        default:return;
    }
    if(!vinet_settings_save(&next)){m->notice=VN_IO;return;}
    if(row==VM_MENU_BUFFER){
        if(!m->buffer_effective)vinet_manager_buffer_init(m,s->compressed_buffer_kib);
        m->buffer_selected=next.compressed_buffer_kib;
        if(m->buffer_selected<1024&&m->buffer_effective<1024)
            m->buffer_effective=m->buffer_selected;
    }
    *s=next;m->settings_changed=true;
    m->notice=row==VM_MENU_THEME?VN_THEME:row==VM_MENU_LANGUAGE?VN_LANGUAGE:row==VM_MENU_BUFFER?VN_NONE:VN_NEXT_PLAY;
}
static bool menu_grid_move(VinetManager *m,unsigned key){
    if(key!=VM_UP&&key!=VM_DOWN&&key!=VM_LEFT&&key!=VM_RIGHT)return false;
    unsigned cur=m->focus;
    if(cur==VM_MENU_BACK){
        if(key==VM_UP)m->focus=VM_MENU_QUICK;
        return true;
    }
    unsigned col=vinet_menu_col(cur);
    if(key==VM_UP||key==VM_DOWN){
        if(key==VM_UP){for(int i=(int)cur-1;i>=0;i--)if(vinet_menu_col((unsigned)i)==col){m->focus=(unsigned)i;return true;}}
        else {for(unsigned i=cur+1;i<VM_MENU_BACK;i++)if(vinet_menu_col(i)==col){m->focus=i;return true;}m->focus=VM_MENU_BACK;}
    }else if((key==VM_LEFT&&col)||(key==VM_RIGHT&&!col)){
        int y=vinet_menu_row_top(m,cur)+VM_MENU_HEIGHT/2,best=9999;
        for(unsigned i=0;i<VM_MENU_BACK;i++)if(vinet_menu_col(i)!=col){
            int d=vinet_menu_row_top(m,i)+VM_MENU_HEIGHT/2-y;if(d<0)d=-d;
            if(d<best){best=d;m->focus=i;}
        }
    }
    return true;
}
#endif
static void menu_reveal_focus(VinetManager *m){
    int max=vinet_menu_scroll_max(m),scroll=vinet_menu_scroll_offset(m);
    if(m->focus==VM_MENU_BACK){m->menu_scroll=(unsigned)max;return;}
    unsigned row=m->focus;
    if(m->menu_drop!=VM_DROP_NONE)row=m->menu_drop==VM_DROP_STATIONS?VM_MENU_STATIONS:VM_MENU_LANGUAGE;
    int top=vinet_menu_row_top(m,row);
    if(m->menu_drop!=VM_DROP_NONE)top+=(1+(int)m->drop_focus)*vinet_menu_step(m->menu_drop);
    int end=top+VM_MENU_HEIGHT+(m->menu_drop==VM_DROP_NONE?vinet_menu_hint_gap(m,row):0);
#ifdef VINET_UI_0623_RELEASE
    if(m->menu_drop==VM_DROP_NONE)end=top+vinet_menu_card_height(m,row);
#else
    if(row==VM_MENU_LOG)end+=23;
#endif
    if(top-scroll<VM_MENU_Y)scroll=top-VM_MENU_Y;
    if(end-scroll>VM_MENU_VIEW_BOTTOM)scroll=end-VM_MENU_VIEW_BOTTOM;
    if(scroll<0)scroll=0;
    if(scroll>max)scroll=max;
    m->menu_scroll=(unsigned)scroll;
}
static void manager_key_impl(VinetManager *m,VinetPlaylist *p,VinetSettings *s,unsigned key){
#else
void vinet_manager_key(VinetManager *m,VinetPlaylist *p,VinetSettings *s,unsigned key){
#endif
    m->notice=VN_NONE;
#ifdef VINET_UI_0623_RELEASE
    unsigned menu_tap_x=m->menu_tap_x;m->menu_tap_x=0;
#endif
    if(m->mode==VM_MAIN){if(key==VM_SELECT)open_menu(m);else if(key==VM_TRIANGLE)m->mode=VM_STATS;return;}
    if(m->mode==VM_STATS){if(key==VM_BACK||key==VM_TRIANGLE)m->mode=VM_MAIN;else if(key==VM_SELECT)open_menu(m);return;}
    if(m->mode==VM_HELP){
        if(key==VM_BACK||key==VM_OK)m->mode=VM_MAIN;
        else if(key==VM_SELECT)open_menu(m);else if(key==VM_TRIANGLE)m->mode=VM_STATS;
        else if(key==VM_UP||key==VM_DOWN)vinet_manager_scroll(m,p,50,100,key==VM_UP?-1:1);
        return;
    }
    if(m->mode==VM_KEYS){
        unsigned n=vinet_manager_key_count(m->page),i=m->key_index;
        if(key==VM_LEFT&&i)i--;
        if(key==VM_RIGHT&&i+1<n)i++;
        if(key==VM_UP&&i>=10)i-=10;
        if(key==VM_DOWN&&i+10<n)i+=10;
        if(key==VM_L||key==VM_R){m->page=(m->page+(key==VM_L?4:1))%5;i=0;}
        m->key_index=i;
        if(key==VM_OK)append(m);
        if(key==VM_SQUARE)backspace(m->input);
        if(key==VM_TRIANGLE){m->input[0]=0;}
        if(key==VM_START)vinet_manager_input_done(m,p,true,m->input);
        if(key==VM_BACK)vinet_manager_input_done(m,p,false,NULL);
        return;
    }
    if(m->mode==VM_STATIONS){
        if(key==VM_BACK){m->mode=VM_MENU;m->focus=VM_MENU_STATIONS;return;}
        if(m->station_zone==0){
            if(key==VM_LEFT&&m->station_action)m->station_action--;
            if(key==VM_RIGHT&&m->station_action<2)m->station_action++;
            if(key==VM_DOWN)m->station_zone=m->station_action==0?1:2;
            if(key==VM_OK)station_command(m,p,m->station_action);
        }else if(m->station_zone==1){
            unsigned pos=vinet_group_position((unsigned)m->groups.open);
            if(key==VM_UP){if(pos)station_group(m,p,pos-1);else m->station_zone=0;}
            if(key==VM_DOWN&&pos+1<vinet_group_count())station_group(m,p,pos+1);
            if(key==VM_RIGHT||key==VM_OK)m->station_zone=2;
        }else{
            if(key==VM_LEFT)m->station_zone=1;
            if(key==VM_UP){if(p->selected)station_pick(m,p,p->selected-1);else m->station_zone=0;}
            if(key==VM_DOWN&&p->selected+1<p->count)station_pick(m,p,p->selected+1);
            if(key==VM_OK){m->station_zone=0;m->station_action=1;}
        }return;
    }
    if(m->mode==VM_MENU){
        if(key==VM_SELECT){leave_menu(m);return;}
        if(m->menu_drop!=VM_DROP_NONE){
            if(key==VM_BACK||key==VM_LEFT){m->menu_drop=VM_DROP_NONE;return;}
            move(&m->drop_focus,m->menu_drop==VM_DROP_STATIONS?3:2,key);
            if(key!=VM_OK)return;
            if(m->menu_drop==VM_DROP_STATIONS){station_command(m,p,m->drop_focus);return;}
            if(m->settings_readonly){m->notice=VN_SETTINGS_RO;return;}
            VinetSettings next=*s;next.language=m->drop_focus==0?VLANG_RU:VLANG_EN;
            if(vinet_settings_save(&next)){*s=next;m->settings_changed=true;m->notice=VN_LANGUAGE;m->menu_drop=VM_DROP_NONE;}
            else m->notice=VN_IO;
            return;
        }
#ifdef VINET_UI_0623_RELEASE
        if(menu_grid_move(m,key))return;
        VinetMenuChoices choices=vinet_menu_choices(m->focus,s->language);
        if(choices.count&&(key==VM_OK||key==VM_L||key==VM_R)){
            if(key==VM_OK&&menu_tap_x){
                int value=vinet_menu_choice_at(m->focus,s->language,(int)menu_tap_x-1);
                if(value>=0)menu_apply_choice(m,s,m->focus,(unsigned)value);
                /* A tap on the label or a gap only focuses the card. */
            }else{
                unsigned i=vinet_menu_value_index(m->focus,s);
                menu_apply_choice(m,s,m->focus,(i+(key==VM_L?choices.count-1:1))%choices.count);
            }
            return;
        }
#else
        move(&m->focus,VM_MENU_COUNT,key);
#endif
        if(key==VM_BACK){leave_menu(m);return;}
        if((m->focus==VM_MENU_BUFFER||m->focus==VM_MENU_RECONNECT
#ifdef VINET_UI_0615_RELEASE
            ||m->focus==VM_MENU_INTERVAL
#endif
            )&&(key==VM_OK||key==VM_RIGHT||key==VM_LEFT)){
            if(m->settings_readonly){m->notice=VN_SETTINGS_RO;return;}
            VinetSettings next=*s;
            if(m->focus==VM_MENU_BUFFER){
#ifdef VINET_UI_0615_RELEASE
#ifdef VINET_UI_0617_RELEASE
                const unsigned values[]={128,256,512,1024};
#else
                const unsigned values[]={128,256,512,1024,2048};
#endif
                const unsigned count=sizeof(values)/sizeof(values[0]);unsigned i=0;
                for(unsigned j=0;j<count;j++)if(next.compressed_buffer_kib==values[j])i=j;
                next.compressed_buffer_kib=values[(i+(key==VM_LEFT?count-1:1))%count];
            }else if(m->focus==VM_MENU_INTERVAL){
                const unsigned values[]={3,5,10};unsigned i=0;
                for(unsigned j=0;j<3;j++)if(next.reconnect_seconds==values[j])i=j;
                next.reconnect_seconds=values[(i+(key==VM_LEFT?2:1))%3];
#else
                const unsigned values[]={128,256,512};unsigned i=next.compressed_buffer_kib<=128?0:next.compressed_buffer_kib>=512?2:1;
                next.compressed_buffer_kib=values[(i+(key==VM_LEFT?2:1))%3];
#endif
            }else{
                const int values[]={-1,0,3,5,10};unsigned i=0;
                for(unsigned j=0;j<5;j++)if(next.reconnect_attempts==values[j])i=j;
                next.reconnect_attempts=values[(i+(key==VM_LEFT?4:1))%5];
            }
            if(vinet_settings_save(&next)){
#ifdef VINET_UI_0615_RELEASE
                if(!m->buffer_effective)vinet_manager_buffer_init(m,s->compressed_buffer_kib);
                if(m->focus==VM_MENU_BUFFER){
                    m->buffer_selected=next.compressed_buffer_kib;
#ifdef VINET_UI_0617_RELEASE
                    /* Keep the 4/5 MiB mode and high-buffer value latched
                       until the entire UI process restarts. Small-to-small
                       changes continue applying on the next Play. */
                    if(m->buffer_selected<1024&&m->buffer_effective<1024)m->buffer_effective=m->buffer_selected;
#else
                    if(m->buffer_selected<=512||m->buffer_selected<=m->buffer_effective)m->buffer_effective=m->buffer_selected;
#endif
                }
                m->notice=m->focus==VM_MENU_BUFFER?VN_NONE:VN_NEXT_PLAY; /* buffer has its own hint */
#else
                m->notice=VN_NEXT_PLAY;
#endif
                *s=next;m->settings_changed=true;
            }else m->notice=VN_IO;
            return;
        }
        if(key!=VM_OK&&key!=VM_RIGHT)return;
        if(m->focus==VM_MENU_STATIONS){station_open(m,p);}
        else if(m->focus==VM_MENU_LANGUAGE){m->menu_drop=VM_DROP_LANGUAGE;m->drop_focus=s->language==VLANG_EN?1:0;}
        else if(m->focus==VM_MENU_THEME&&key==VM_OK){
            if(m->settings_readonly){m->notice=VN_SETTINGS_RO;return;}
            VinetSettings next=*s;next.light=!next.light;
            if(vinet_settings_save(&next)){*s=next;m->settings_changed=true;m->notice=VN_THEME;}else m->notice=VN_IO;
        }else if(m->focus==VM_MENU_TOUCH&&key==VM_OK){
            if(m->settings_readonly){m->notice=VN_SETTINGS_RO;return;}
            VinetSettings next=*s;next.touch_enabled=!next.touch_enabled;
            if(vinet_settings_save(&next)){*s=next;m->settings_changed=true;}else m->notice=VN_IO;
#ifdef VINET_UI_0623_RELEASE
        }else if(m->focus==VM_MENU_CLOCK&&key==VM_OK){
            if(m->settings_readonly){m->notice=VN_SETTINGS_RO;return;}
            VinetSettings next=*s;next.show_clock=!next.show_clock;
            if(vinet_settings_save(&next)){*s=next;m->settings_changed=true;}else m->notice=VN_IO;
#endif
#ifdef VINET_UI_0622_RELEASE
        }else if(m->focus==VM_MENU_QUICK&&key==VM_OK){
            if(m->settings_readonly){m->notice=VN_SETTINGS_RO;return;}
            VinetSettings next=*s;next.quick_control=!next.quick_control;
            if(vinet_settings_save(&next)){*s=next;m->settings_changed=true;m->notice=VN_NONE;}else m->notice=VN_IO;
#endif
#ifdef VINET_UI_066_RELEASE
        }else if(m->focus==VM_MENU_LOG&&key==VM_OK){
            m->log_toggle_request=true;
#endif
        }else if(m->focus==VM_MENU_BACK&&key==VM_OK)leave_menu(m);
    }else if(m->mode==VM_EDIT){
        move(&m->focus,5,key);
        if(key==VM_BACK){return_station_menu(m);return;}
        if(m->focus==2&&m->edit_index<0&&(key==VM_LEFT||key==VM_RIGHT)){m->edit_group=vinet_group_at_position((vinet_group_position(m->edit_group)+(key==VM_LEFT?VG_COUNT-1:1))%VG_COUNT);return;}
        if(key==VM_TRIANGLE&&m->focus<2){keys(m,VM_EDIT,m->focus?m->url:m->name,m->focus==1,false);return;}
        if(key!=VM_OK)return;
        if(m->focus<2){keys(m,VM_EDIT,m->focus?m->url:m->name,m->focus==1,true);return;}
        if(m->focus==2){if(m->edit_index<0)m->edit_group=vinet_group_at_position((vinet_group_position(m->edit_group)+1)%VG_COUNT);return;}
        if(m->focus==4){return_station_menu(m);return;}
        if(m->edit_index<0&&!vinet_groups_open(&m->groups,p,m->edit_group)){m->notice=VN_GROUP_READ;return;}
        if(m->groups.open!=(int)m->edit_group||m->groups.load[m->edit_group]==VINET_LIST_ERROR){m->notice=VN_GROUP_READ;return;}
        VinetEditResult r=vinet_playlist_update(p,m->edit_index,m->name,m->url);
        m->notice=errors[r];if(!r){vinet_groups_refresh(&m->groups,p);m->list_changed=true;return_station_menu(m);m->station_top=0;station_pick(m,p,p->selected);}
    }else if(m->mode==VM_DELETE){
        move(&m->focus,2,key);
        if(key==VM_BACK||(key==VM_OK&&!m->focus)){return_station_menu(m);return;}
        if(key==VM_OK&&m->focus==1){
            if(m->groups.open!=(int)m->edit_group){m->notice=VN_GROUP_READ;return;}
            VinetEditResult r=vinet_playlist_delete(p,(unsigned)m->edit_index);
            m->notice=errors[r];if(!r){vinet_groups_refresh(&m->groups,p);m->list_changed=true;return_station_menu(m);m->station_top=0;station_pick(m,p,p->selected);}
        }
    }else if(m->mode==VM_SEARCH){
        if(key==VM_BACK){m->mode=VM_MAIN;return;}
        if(key==VM_TRIANGLE||key==VM_START){keys(m,VM_SEARCH,m->query,false,key==VM_START);return;}
        move(&m->focus,m->search_count,key);
        if(m->focus<m->search_top)m->search_top=m->focus;
        if(m->focus>=m->search_top+6)m->search_top=m->focus-5;
        if(key==VM_OK&&m->search_count){
            VinetSearchHit *h=&m->results[m->focus];
            if(!vinet_groups_open(&m->groups,p,h->group)||h->index>=p->count||strcmp(p->items[h->index].name,h->name)){
                search(m,p);m->notice=VN_CHANGED;return;
            }
            vinet_groups_select(&m->groups,p,h->group,h->index);leave_menu(m);
        }
    }
}

#ifdef VINET_UI_0618_RELEASE
void vinet_manager_key(VinetManager *m,VinetPlaylist *p,VinetSettings *s,unsigned key){
    manager_key_impl(m,p,s,key);
    if(m->mode==VM_MENU)menu_reveal_focus(m);
}
#endif
/* Hit tests share the exact integer geometry of diagnostic.c. Coordinates
   refer to displayed 960x544 pixels. The caller handles taps on release. */
static bool hit(int x,int y,int left,int top,int width,int height){return x>=left&&x<left+width&&y>=top&&y<top+height;}
int vinet_manager_touch_scroll_step(const VinetManager *m,int x,int y){
    if(m->mode==VM_MAIN&&hit(x,y,18,106,496,426))return 39;
    if(m->mode==VM_SEARCH&&hit(x,y,38,112,884,324))return 54;
    if(m->mode==VM_STATIONS&&hit(x,y,38,190,884,256))return 32;
    if(m->mode==VM_HELP&&hit(x,y,18,71,924,413))return VM_HELP_SCROLL_STEP;
#ifdef VINET_UI_0618_RELEASE
    if(m->mode==VM_MENU&&hit(x,y,18,VM_MENU_Y,924,VM_MENU_VIEW_BOTTOM-VM_MENU_Y)&&vinet_menu_scroll_max(m)>0)return VM_MENU_SCROLL_STEP;
#endif
    return 0;
}
bool vinet_manager_scroll(VinetManager *m,VinetPlaylist *p,int x,int y,int rows){
    if(!rows)return false;
#ifdef VINET_UI_0618_RELEASE
    if(m->mode==VM_MENU&&vinet_manager_touch_scroll_step(m,x,y)){
        int scroll=vinet_menu_scroll_offset(m),max=vinet_menu_scroll_max(m);
        int target=scroll+rows*VM_MENU_SCROLL_STEP;
        if(target<0)target=0;
        if(target>max)target=max;
        m->menu_scroll=(unsigned)target;
        return target!=scroll;
    }
#endif
    if(m->mode==VM_STATIONS&&vinet_manager_touch_scroll_step(m,x,y)){
        if(x<350){int n=(int)vinet_group_position((unsigned)m->groups.open)+rows;if(n<0)n=0;if(n>=(int)vinet_group_count())n=vinet_group_count()-1;station_group(m,p,n);m->station_zone=1;}
        else if(p->count){int n=(int)p->selected+rows;if(n<0)n=0;if(n>=(int)p->count)n=p->count-1;station_pick(m,p,n);m->station_zone=2;}
        return true;
    }
    if(m->mode==VM_HELP&&vinet_manager_touch_scroll_step(m,x,y)){
        int target=(int)m->help_scroll+rows*VM_HELP_SCROLL_STEP;
        if(target<0)target=0;
        if(target>VM_HELP_SCROLL_MAX)target=VM_HELP_SCROLL_MAX;
        if((unsigned)target==m->help_scroll)return false;
        m->help_scroll=(unsigned)target;return true;
    }
    if(m->mode==VM_MAIN&&vinet_manager_touch_scroll_step(m,x,y)){
        m->main_focus=VM_FOCUS_LIST;
        return vinet_groups_scroll(&m->groups,p,rows);
    }
    if(m->mode==VM_SEARCH&&vinet_manager_touch_scroll_step(m,x,y)){
        unsigned max_top=m->search_count>6?m->search_count-6:0;
        int top=(int)m->search_top+rows;
        if(top<0)top=0;
        if((unsigned)top>max_top)top=(int)max_top;
        if(m->search_top==(unsigned)top)return false;
        m->search_top=(unsigned)top;
        if(m->focus<m->search_top)m->focus=m->search_top;
        if(m->focus>=m->search_top+6)m->focus=m->search_top+5;
        return true;
    }
    return false;
}
unsigned vinet_manager_touch(VinetManager *m,VinetPlaylist *p,int x,int y,int dx,int dy){
#ifdef VINET_UI_0623_RELEASE
    m->menu_tap_x=0;
#endif
    int ax=dx<0?-dx:dx,ay=dy<0?-dy:dy;
    if(ax>18||ay>18){
        int step=vinet_manager_touch_scroll_step(m,x,y);
        if(step&&ay>ax&&ay>=24){
            int rows=ay/step;if(!rows)rows=1;
            return vinet_manager_scroll(m,p,x,y,dy<0?rows:-rows)?VM_TOUCH_CHANGED:VM_TOUCH_NONE;
        }
        return VM_TOUCH_NONE;
    }
    if(m->mode==VM_MAIN){
        for(unsigned i=0;i<4;i++)if(hit(x,y,18+57*(int)i,12,49,45)){m->main_focus=VM_FOCUS_SETTINGS+i;return VM_OK;}
        if(hit(x,y,532,291,199,46)){m->main_focus=VM_FOCUS_PLAY;return VM_OK;}
        if(hit(x,y,744,291,199,46)){m->main_focus=VM_FOCUS_STOP;return VM_OK;}
#ifdef VINET_UI_0619_RELEASE
        if(hit(x,y,532,345,199,46)){m->main_focus=VM_FOCUS_PREV;return VM_OK;}
        if(hit(x,y,744,345,199,46)){m->main_focus=VM_FOCUS_NEXT;return VM_OK;}
#endif
        if(hit(x,y,18,106,486,429)&&(y-106)%39<36){
            unsigned target=m->groups.top+(unsigned)(y-106)/39,k;int i;
            if(!vinet_groups_row(&m->groups,p,target,&k,&i))return VM_TOUCH_NONE;
            m->main_focus=VM_FOCUS_LIST;
            while(m->groups.focus!=target)if(!vinet_groups_move(&m->groups,p,target>m->groups.focus?1:-1))break;
            return VM_OK;
        }
    }else if(m->mode==VM_STATIONS){
        for(unsigned i=0;i<3;i++)if(hit(x,y,38+298*i,110,288,42)){m->station_zone=0;m->station_action=i;return VM_OK;}
        if(hit(x,y,38,190,302,256)){station_group(m,p,m->station_group_top+(y-190)/32);m->station_zone=1;return VM_TOUCH_CHANGED;}
        if(hit(x,y,350,190,572,256)&&m->station_top+(unsigned)(y-190)/32<p->count){station_pick(m,p,m->station_top+(y-190)/32);m->station_zone=2;return VM_TOUCH_CHANGED;}
    }else if(m->mode==VM_MENU){
#ifdef VINET_UI_0618_RELEASE
        if(hit(x,y,750,495,172,42)){m->menu_drop=VM_DROP_NONE;return VM_BACK;}
        if(y<VM_MENU_Y||y>=VM_MENU_VIEW_BOTTOM)return VM_TOUCH_NONE;
        int offset=vinet_menu_scroll_offset(m);
        for(unsigned i=0;i<VM_MENU_BACK;i++){
            int top=vinet_menu_row_top(m,i)-offset;
            unsigned drop=vinet_menu_dropdown_for(i);
#ifdef VINET_UI_0623_RELEASE
            int cx=vinet_menu_card_x(i),cw=VM_MENU_CARD_W;
#else
            int cx=38,cw=884;
#endif
            if(hit(x,y,cx,top,cw,VM_MENU_HEIGHT)){
                if(m->menu_drop!=VM_DROP_NONE){
                    bool same=m->menu_drop==drop;m->menu_drop=VM_DROP_NONE;m->focus=i;
                    menu_reveal_focus(m);if(same)return VM_TOUCH_CHANGED;
                }
                m->focus=i;
#ifdef VINET_UI_0623_RELEASE
                if(vinet_menu_choices(i,VLANG_EN).count)m->menu_tap_x=(unsigned)x+1;
#endif
                return VM_OK;
            }
            int n=vinet_menu_dropdown_count(m,i);
            for(int j=0;j<n;j++)
#ifdef VINET_UI_0623_RELEASE
                if(hit(x,y,cx+12,top+(j+1)*VM_MENU_STEP,cw-12,VM_MENU_HEIGHT)){m->drop_focus=(unsigned)j;return VM_OK;}
#else
                if(hit(x,y,68,top+(j+1)*VM_MENU_STEP,854,VM_MENU_HEIGHT)){m->drop_focus=(unsigned)j;return VM_OK;}
#endif
        }
#else
        int top=VM_MENU_Y,step=vinet_menu_step(m->menu_drop);
        for(unsigned i=0;i<VM_MENU_BACK;i++){
            if(i==VM_MENU_LOG)top+=m->menu_drop==VM_DROP_NONE?12:4;
            unsigned drop=i==VM_MENU_STATIONS?VM_DROP_STATIONS:i==VM_MENU_LANGUAGE?VM_DROP_LANGUAGE:VM_DROP_NONE;
            if(hit(x,y,38,top,884,vinet_menu_row_height(m->menu_drop))){
                if(m->menu_drop!=VM_DROP_NONE){bool same=m->menu_drop==drop;m->menu_drop=VM_DROP_NONE;m->focus=i;if(same)return VM_TOUCH_CHANGED;}
                m->focus=i;return VM_OK;
            }
            top+=step;
#ifdef VINET_UI_0615_RELEASE
            top+=vinet_menu_hint_gap(m,i);
#endif
            if(drop!=VM_DROP_NONE&&drop==m->menu_drop){
                for(unsigned j=0;j<(drop==VM_DROP_STATIONS?3u:2u);j++,top+=33)
                    if(hit(x,y,68,top,854,30)){m->drop_focus=j;return VM_OK;}
            }
        }
        if(hit(x,y,750,495,172,42)){m->menu_drop=VM_DROP_NONE;return VM_BACK;}
#endif
    }else if(m->mode==VM_HELP){
        if(hit(x,y,38,495,884,42))return VM_BACK;
    }else if(m->mode==VM_STATS){
        if(hit(x,y,750,495,172,40))return VM_BACK;
    }else if(m->mode==VM_EDIT){
        const int rows[]={100,174,248,306,360};
        for(unsigned i=0;i<5;i++)if(hit(x,y,38,rows[i],884,40)){m->focus=i;return VM_OK;}
    }else if(m->mode==VM_DELETE){
        if(hit(x,y,38,202,884,40)){m->focus=0;return VM_OK;}
        if(hit(x,y,38,258,884,40)){m->focus=1;return VM_OK;}
    }else if(m->mode==VM_SEARCH){
        if(hit(x,y,38,70,884,40))return VM_START;
        for(unsigned i=0;i<6&&m->search_top+i<m->search_count;i++)
            if(hit(x,y,38,112+(int)i*54,884,40)){m->focus=m->search_top+i;return VM_OK;}
    }else if(m->mode==VM_KEYS&&!m->native_active){
        if(hit(x,y,38,190,880,245)){
            unsigned i=(unsigned)(x-38)/88+10*((unsigned)(y-190)/49);
            if(i<vinet_manager_key_count(m->page)&&(x-38)%88<80&&(y-190)%49<43){m->key_index=i;return VM_OK;}
        }
        if(hit(x,y,38,514,440,28))return VM_START;
        if(hit(x,y,478,514,444,28))return VM_BACK;
    }
    if(m->mode!=VM_MAIN&&m->mode!=VM_KEYS&&hit(x,y,750,495,172,42))return VM_BACK;
    return VM_TOUCH_NONE;
}
