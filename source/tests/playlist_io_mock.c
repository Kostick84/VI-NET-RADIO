#include "playlist.h"
#include "settings.h"
#include "manager.h"
#include <psp2/io/fcntl.h>
#include <psp2/io/stat.h>
#include <psp2/io/dirent.h>
#include <assert.h>
#include <stdio.h>
#include <string.h>
#define MISSING ((int)0x80010002u)
typedef struct {const char *name;bool exists;unsigned len;char data[VINET_PLAYLIST_BYTES+1];} File;
static File files[]={
    {.name=VINET_PLAYLIST_USER},{.name=VINET_PLAYLIST_USER ".tmp"},{.name=VINET_PLAYLIST_USER ".bak"},
    {.name=VINET_PLAYLIST_DEFAULT},{.name=VINET_SETTINGS_PATH},{.name=VINET_SETTINGS_PATH ".tmp"},{.name=VINET_SETTINGS_PATH ".bak"},
    {.name=VINET_RECORD_USER},{.name=VINET_RECORD_USER ".tmp"},{.name=VINET_RECORD_USER ".bak"},{.name=VINET_RECORD_DEFAULT},
    {.name=VINET_CUSTOM_USER},{.name=VINET_CUSTOM_USER ".tmp"},{.name=VINET_CUSTOM_USER ".bak"},
    {.name=VINET_GROUP_DIR "Мои станции.M3U8"}, {.name=VINET_GROUP_DIR "A test.m3u"}, {.name=VINET_GROUP_DIR "ignore.txt"}
#ifdef VINET_UI_068_RELEASE
    ,{.name=VINET_DFM_USER},{.name=VINET_DFM_USER ".tmp"},{.name=VINET_DFM_USER ".bak"},{.name=VINET_DFM_DEFAULT}
#endif
#ifdef VINET_UI_0612_RELEASE
    ,{.name=VINET_CUSTOM_DEFAULT}
#endif
};
static VinetPlaylist list;
static unsigned dir_i;
SceUID sceIoDopen(const char *p){assert(!strcmp(p,VINET_GROUP_DIR));dir_i=0;return 100;}
int sceIoDread(SceUID fd,SceIoDirent *e){
    assert(fd==100);
    while(dir_i<sizeof(files)/sizeof(files[0])){
        File *f=&files[dir_i++];
        if(!f->exists||strncmp(f->name,VINET_GROUP_DIR,strlen(VINET_GROUP_DIR)))continue;
        memset(e,0,sizeof(*e));e->d_stat.st_mode=2;strcpy(e->d_name,f->name+strlen(VINET_GROUP_DIR));return 1;
    }
    return 0;
}
int sceIoDclose(SceUID fd){assert(fd==100);return 0;}

static unsigned pos;static int fail_open=-1,fail_write=-1,fail_rename=-1,fail_read=-1;
static int find(const char *p){for(unsigned i=0;i<sizeof(files)/sizeof(files[0]);i++)if(!strcmp(p,files[i].name))return (int)i;return -1;}
static void set(int i,const char *s){files[i].exists=s!=NULL;files[i].len=s?(unsigned)strlen(s):0;if(s)strcpy(files[i].data,s);}
SceUID sceIoOpen(const char *p,int flags,int mode){
    (void)mode;int i=find(p);assert(i>=0);pos=0;
    if(flags==SCE_O_RDONLY)return files[i].exists&&i!=fail_read?i+1:MISSING;
    assert(flags==(SCE_O_WRONLY|SCE_O_CREAT|SCE_O_EXCL));
    if(files[i].exists||i==fail_open)return -5;
    set(i,"");return i+1;
}
int sceIoGetstat(const char *p,SceIoStat *st){int i=find(p);if(i<0||!files[i].exists)return MISSING;st->st_mode=2;st->st_size=files[i].len;return 0;}
int sceIoGetstatByFd(SceUID fd,SceIoStat *st){return sceIoGetstat(files[fd-1].name,st);}
SceSSize sceIoRead(SceUID fd,void *out,SceSize n){File *f=&files[fd-1];unsigned left=f->len-pos;if(n>7)n=7;if(n>left)n=left;memcpy(out,f->data+pos,n);pos+=n;return (int)n;}
SceSSize sceIoWrite(SceUID fd,const void *p,SceSize n){File *f=&files[fd-1];if(fd-1==fail_write)return -9;assert(pos+n<sizeof(f->data));memcpy(f->data+pos,p,n);pos+=n;f->len=pos;f->data[pos]=0;return (int)n;}
int sceIoClose(SceUID fd){assert(fd>0&&(unsigned)fd<=sizeof(files)/sizeof(files[0]));return 0;}
int sceIoRemove(const char *p){int i=find(p);assert(i>=0);if(!files[i].exists)return MISSING;set(i,NULL);return 0;}
int sceIoRename(const char *a,const char *b){int i=find(a),j=find(b);assert(i>=0&&j>=0);if(!files[i].exists||files[j].exists||i==fail_rename)return -1;set(j,files[i].data);set(i,NULL);return 0;}
int main(void){
    const char *fixture="#EXTM3U\r\n#EXTINF:0,Default\r\nhttp://example.test/default\r\n";
    const char *customized="#EXTM3U\n#EXTINF:0,User\nhttp://example.test/user\n";
    set(3,fixture);assert(vinet_playlist_load(&list)==VINET_LIST_SAVED_DEFAULT&&files[0].exists&&!strcmp(files[0].data,fixture));
    set(0,customized);assert(vinet_playlist_load(&list)==VINET_LIST_USER&&!strcmp(list.items[0].name,"User"));
    set(0,"BAD");assert(vinet_playlist_load(&list)==VINET_LIST_ERROR&&!strcmp(files[0].data,"BAD"));
    set(0,customized);fail_read=0;assert(vinet_playlist_load(&list)==VINET_LIST_ERROR&&!strcmp(files[0].data,customized));fail_read=-1;
    set(0,NULL);fail_open=0;assert(vinet_playlist_load(&list)==VINET_LIST_DEFAULT_ONLY&&!files[0].exists);fail_open=-1;
    fail_write=0;assert(vinet_playlist_load(&list)==VINET_LIST_DEFAULT_ONLY&&!files[0].exists);fail_write=-1;
    set(0,customized);assert(vinet_playlist_load(&list)==VINET_LIST_USER);
    assert(vinet_playlist_update(&list,-1,"Радио Ёлка","https://example.test/record")==VINET_EDIT_OK&&list.count==2);
    assert(files[2].exists&&!strcmp(files[2].data,customized));
    assert(vinet_playlist_update(&list,-1,"Duplicate","https://example.test/record")==VINET_EDIT_DUPLICATE);
    assert(vinet_playlist_update(&list,-1,"Bad","file:///etc")==VINET_EDIT_INVALID);
    assert(vinet_playlist_match(list.items[1].name,"РАДИО ёЛКА"));
    assert(!vinet_playlist_match(list.items[1].name,"другая"));
    fail_write=1;assert(vinet_playlist_delete(&list,0)==VINET_EDIT_IO&&list.count==2);fail_write=-1;
    fail_rename=1;assert(vinet_playlist_delete(&list,0)==VINET_EDIT_IO&&list.count==2&&files[0].exists);fail_rename=-1;
    assert(vinet_playlist_load(&list)==VINET_LIST_USER&&list.count==2);
    assert(vinet_playlist_delete(&list,0)==VINET_EDIT_OK&&list.count==1&&!strcmp(list.items[0].name,"Радио Ёлка"));
    assert(vinet_playlist_delete(&list,0)==VINET_EDIT_OK&&list.count==0);
    assert(vinet_playlist_load(&list)==VINET_LIST_USER&&list.count==0);
    /* Simulate interrupted commit between the two rename operations. */
    set(0,NULL);assert(vinet_playlist_load(&list)==VINET_LIST_RECOVERED&&list.count==1);
    assert(vinet_playlist_update(&list,-1,"New","http://example.test/new")==VINET_EDIT_OK&&list.count==2&&files[2].exists);
    VinetSettings s;assert(vinet_settings_load(&s)&&s.compressed_buffer_kib==256&&!s.light&&s.touch_enabled);
    strcpy(s.last_station_url,list.items[0].url);s.light=1;assert(vinet_settings_save(&s));memset(&s,0,sizeof(s));
    assert(vinet_settings_load(&s)&&s.light&&!strcmp(s.last_station_url,list.items[0].url));
    set(4,"[general]\nconfig_version=999\n");assert(!vinet_settings_load(&s));
    set(4,NULL);assert(vinet_settings_load(&s));
    /* Actual distributed Record playlist; all groups start collapsed. */
    FILE *f=fopen("assets/system/record_radio.m3u","rb");assert(f);
    files[10].len=(unsigned)fread(files[10].data,1,VINET_PLAYLIST_BYTES,f);assert(feof(f));fclose(f);
    files[10].data[files[10].len]=0;files[10].exists=true;
#ifdef VINET_UI_068_RELEASE
    f=fopen("assets/system/dfm_radio.m3u","rb");assert(f);
    File *dfm=&files[find(VINET_DFM_DEFAULT)];
    dfm->len=(unsigned)fread(dfm->data,1,VINET_PLAYLIST_BYTES,f);assert(feof(f));fclose(f);
    dfm->data[dfm->len]=0;dfm->exists=true;
#endif
#ifdef VINET_UI_0612_RELEASE
    /* One-time seed: exact supplied four entries, and never replace a
       user's intentionally empty group or an existing edited list. */
    f=fopen("assets/system/custom_default.m3u","rb");assert(f);
    File *custom=&files[find(VINET_CUSTOM_DEFAULT)];
    custom->len=(unsigned)fread(custom->data,1,VINET_PLAYLIST_BYTES,f);assert(feof(f));fclose(f);
    custom->data[custom->len]=0;custom->exists=true;
    assert(vinet_playlist_load_group(&list,VG_CUSTOM)==VINET_LIST_SAVED_DEFAULT&&list.count==2);
    assert(!strcmp(files[find(VINET_CUSTOM_USER)].data,custom->data));
    assert(vinet_playlist_load_group(&list,VG_CUSTOM)==VINET_LIST_USER&&list.count==2);
    set(find(VINET_CUSTOM_USER),customized);
    assert(vinet_playlist_load_group(&list,VG_CUSTOM)==VINET_LIST_USER&&list.count==1&&!strcmp(list.items[0].name,"User"));
    set(find(VINET_CUSTOM_USER),"#EXTM3U\n");
    assert(vinet_playlist_load_group(&list,VG_CUSTOM)==VINET_LIST_USER&&list.count==0);
    puts("PASS: two custom seed stations on first launch, existing and empty list preserved.");
#endif
    VinetManager m={0};vinet_groups_init(&m.groups,&list);
    assert(m.groups.open==-1&&vinet_groups_rows(&m.groups,&list)==VG_COUNT&&m.groups.count[0]==2&&m.groups.count[1]==97&&m.groups.count[2]==0);
    assert(vinet_groups_move(&m.groups,&list,1));
    assert(vinet_groups_toggle_header(&m.groups,&list)&&m.groups.open==VG_RECORD&&list.count==97);
    assert(vinet_groups_rows(&m.groups,&list)==97+VG_COUNT);
    assert(vinet_groups_select(&m.groups,&list,VG_RECORD,96)&&list.selected==96&&m.groups.top>0);
    assert(vinet_groups_move(&m.groups,&list,1)&&vinet_groups_selected(&m.groups,&list)<0);
#ifdef VINET_UI_068_RELEASE
    assert(vinet_groups_toggle_header(&m.groups,&list)&&m.groups.open==VG_DFM&&list.count==9);
    assert(!strcmp(list.items[0].name,"DFM")&&files[find(VINET_DFM_USER)].exists);
    assert(vinet_group_find_file(VINET_DFM_FILE)==VG_DFM);
    assert(vinet_groups_select(&m.groups,&list,VG_DFM,8)&&list.selected==8);
    assert(vinet_groups_move(&m.groups,&list,1)&&vinet_groups_selected(&m.groups,&list)<0);
#endif
    assert(vinet_groups_toggle_header(&m.groups,&list)&&m.groups.open==VG_CUSTOM&&list.count==0);
    vinet_groups_close(&m.groups,&list);assert(m.groups.open==-1&&vinet_groups_rows(&m.groups,&list)==VG_COUNT);
    vinet_manager_key(&m,&list,&s,VM_START);assert(m.mode==VM_MAIN);
    vinet_manager_key(&m,&list,&s,VM_L);assert(m.mode==VM_MAIN);
    vinet_manager_key(&m,&list,&s,VM_R);assert(m.mode==VM_MAIN);
    vinet_manager_key(&m,&list,&s,VM_TRIANGLE);assert(m.mode==VM_STATS);
    vinet_manager_key(&m,&list,&s,VM_TRIANGLE);assert(m.mode==VM_MAIN);
    vinet_manager_key(&m,&list,&s,VM_TRIANGLE);vinet_manager_key(&m,&list,&s,VM_BACK);assert(m.mode==VM_MAIN);
    assert(vinet_manager_touch(&m,&list,210,35,0,0)==VM_OK&&m.main_focus==VM_FOCUS_HELP);
    assert(vinet_manager_main_confirm(&m)==VM_CONFIRM_HANDLED&&m.mode==VM_HELP);
    assert(!m.help_scroll);vinet_manager_key(&m,&list,&s,VM_DOWN);assert(m.help_scroll==VM_HELP_SCROLL_STEP);
    assert(vinet_manager_scroll(&m,&list,100,350,99)&&m.help_scroll==VM_HELP_SCROLL_MAX);
    assert(vinet_manager_touch(&m,&list,100,250,0,120)==VM_TOUCH_CHANGED&&m.help_scroll<VM_HELP_SCROLL_MAX);
    assert(vinet_manager_scroll(&m,&list,100,350,-99)&&!m.help_scroll);
    assert(vinet_manager_touch(&m,&list,100,515,0,0)==VM_BACK);
    vinet_manager_key(&m,&list,&s,VM_BACK);assert(m.mode==VM_MAIN);
    assert(vinet_manager_touch(&m,&list,40,35,0,0)==VM_OK&&m.main_focus==VM_FOCUS_SETTINGS);
    assert(vinet_manager_main_confirm(&m)==VM_CONFIRM_HANDLED&&m.mode==VM_MENU);
    assert(vinet_manager_touch(&m,&list,200,248,0,0)==VM_OK&&m.focus==VM_MENU_TOUCH);
    vinet_manager_key(&m,&list,&s,VM_OK);assert(!s.touch_enabled);
    VinetSettings saved;assert(vinet_settings_load(&saved)&&!saved.touch_enabled);
    vinet_manager_key(&m,&list,&s,VM_OK);assert(s.touch_enabled);
    /* Physical footer remains accessible from last row with no duplicate row. */
    vinet_manager_key(&m,&list,&s,VM_DOWN);assert(m.focus==VM_MENU_BUFFER);
    assert(vinet_manager_touch(&m,&list,220,285,0,0)==VM_OK);
    vinet_manager_key(&m,&list,&s,VM_OK);assert(s.compressed_buffer_kib==512);
    vinet_manager_key(&m,&list,&s,VM_DOWN);assert(m.focus==VM_MENU_RECONNECT);
    vinet_manager_key(&m,&list,&s,VM_OK);assert(s.reconnect_attempts==0);
    vinet_manager_key(&m,&list,&s,VM_RIGHT);assert(s.reconnect_attempts==3);
#ifdef VINET_UI_066_RELEASE
    vinet_manager_key(&m,&list,&s,VM_DOWN);assert(m.focus==VM_MENU_LOG);
    assert(!m.log_requested&&!m.log_active&&!m.log_toggle_request);
    vinet_manager_key(&m,&list,&s,VM_OK);assert(m.log_toggle_request&&!m.log_requested&&!m.log_active);
    m.log_toggle_request=false; m.log_requested=true; /* simulate successful persistent save */
    assert(vinet_manager_touch(&m,&list,220,VM_MENU_Y+VM_MENU_STEP*VM_MENU_LOG+22,0,0)==VM_OK&&m.focus==VM_MENU_LOG);
    vinet_manager_key(&m,&list,&s,VM_OK);assert(m.log_toggle_request&&m.log_requested&&!m.log_active);
    m.log_toggle_request=false;m.log_requested=false;
    /* Verify the final row is reachable with either dropdown expanded. */
    for(unsigned drop=VM_DROP_STATIONS;drop<=VM_DROP_LANGUAGE;drop++){
        m.menu_drop=drop;
        int y=VM_MENU_Y+vinet_menu_step(drop)*VM_MENU_LOG+(drop==VM_DROP_STATIONS?99:66)+14;
        assert(y<459&&vinet_manager_touch(&m,&list,220,y,0,0)==VM_OK&&m.focus==VM_MENU_LOG&&m.menu_drop==VM_DROP_NONE);
    }
    puts("PASS: logging is last settings row; controller/touch request, pending mode independent of session, expanded menu fit.");
#endif
    vinet_manager_key(&m,&list,&s,VM_DOWN);assert(m.focus==VM_MENU_BACK);
    assert(vinet_manager_touch(&m,&list,220,415,0,0)==VM_TOUCH_NONE);
    assert(vinet_settings_load(&saved)&&saved.compressed_buffer_kib==512&&saved.reconnect_attempts==3);
    vinet_manager_key(&m,&list,&s,VM_OK);assert(m.mode==VM_MAIN);
    vinet_manager_key(&m,&list,&s,VM_SELECT);assert(m.mode==VM_MENU);
    vinet_manager_key(&m,&list,&s,VM_OK);assert(m.mode==VM_STATIONS);
    assert(vinet_manager_touch(&m,&list,830,515,0,0)==VM_BACK);
    vinet_manager_key(&m,&list,&s,VM_BACK);assert(m.mode==VM_MENU);vinet_manager_key(&m,&list,&s,VM_BACK);assert(m.mode==VM_MAIN);vinet_groups_close(&m.groups,&list);m.groups.focus=0;
    VinetSettings migrated;const char *old_config="[general]\nconfig_version=1\ntouch_enabled=0\n";
    assert(vinet_settings_parse(&migrated,old_config,strlen(old_config))&&migrated.touch_enabled);
    assert(vinet_manager_touch(&m,&list,90,151,0,0)==VM_OK);
    assert(vinet_manager_main_confirm(&m)==VM_CONFIRM_LIST&&vinet_groups_toggle_header(&m.groups,&list)&&m.groups.open==VG_RECORD);
    unsigned before_swipe=m.groups.focus;
    assert(vinet_manager_touch(&m,&list,80,400,0,-160)==VM_TOUCH_CHANGED&&m.groups.focus>before_swipe&&m.groups.top==4);
    assert(vinet_manager_scroll(&m,&list,80,400,-3)&&m.groups.top==1);
    assert(vinet_manager_scroll(&m,&list,80,400,-99)&&m.groups.top==0);
    assert(!vinet_manager_scroll(&m,&list,80,400,-1));
    /* The actual viewport must move even when focus remains visible. */
    assert(vinet_manager_scroll(&m,&list,80,400,5)&&m.groups.top==5);
    assert(vinet_manager_scroll(&m,&list,80,400,999)&&m.groups.top==vinet_groups_rows(&m.groups,&list)-VINET_PLAYLIST_VISIBLE);
    assert(!vinet_manager_scroll(&m,&list,80,400,1));
    assert(vinet_manager_scroll(&m,&list,80,400,-999)&&m.groups.top==0);
    vinet_groups_close(&m.groups,&list);
    /* Search across every group; selecting a hit expands and focuses its group. */
    assert(vinet_manager_main_move(&m,&list,VM_LEFT)&&m.main_focus==VM_FOCUS_SETTINGS);
    assert(vinet_manager_main_move(&m,&list,VM_RIGHT)&&m.main_focus==VM_FOCUS_SEARCH);
    assert(vinet_manager_main_move(&m,&list,VM_RIGHT)&&m.main_focus==VM_FOCUS_STATS);
    assert(vinet_manager_main_move(&m,&list,VM_RIGHT)&&m.main_focus==VM_FOCUS_HELP);
    assert(vinet_manager_main_confirm(&m)==VM_CONFIRM_HANDLED&&m.mode==VM_HELP);
    vinet_manager_key(&m,&list,&s,VM_BACK);assert(m.mode==VM_MAIN);
    assert(vinet_manager_main_move(&m,&list,VM_LEFT)&&m.main_focus==VM_FOCUS_STATS);
    assert(vinet_manager_main_move(&m,&list,VM_LEFT)&&m.main_focus==VM_FOCUS_SEARCH);
    assert(vinet_manager_main_confirm(&m)==VM_CONFIRM_HANDLED&&m.mode==VM_KEYS&&m.native_request);
    vinet_manager_input_done(&m,&list,true,"рАДИО ЁЛКА");assert(m.mode==VM_SEARCH&&m.search_count==1);
    assert(m.results[0].group==VG_RUSSIAN);
    vinet_manager_key(&m,&list,&s,VM_OK);assert(m.mode==VM_MAIN&&m.groups.open==VG_RUSSIAN&&list.selected==0);
    /* Cancel edit, fallback keyboard, safe default delete cancellation. */
    vinet_manager_key(&m,&list,&s,VM_SELECT);vinet_manager_key(&m,&list,&s,VM_OK);assert(m.mode==VM_STATIONS);m.station_zone=0;m.station_action=1;vinet_manager_key(&m,&list,&s,VM_OK);
    assert(m.mode==VM_EDIT);vinet_manager_key(&m,&list,&s,VM_TRIANGLE);assert(m.mode==VM_KEYS&&!m.native_request);
    vinet_manager_key(&m,&list,&s,VM_TRIANGLE);vinet_manager_key(&m,&list,&s,VM_OK);
    vinet_manager_key(&m,&list,&s,VM_START);assert(!strcmp(m.name,"a"));
    vinet_manager_key(&m,&list,&s,VM_BACK);assert(m.mode==VM_STATIONS&&!strcmp(list.items[0].name,"Радио Ёлка"));
    m.station_zone=0;m.station_action=2;vinet_manager_key(&m,&list,&s,VM_OK);assert(m.mode==VM_DELETE&&!m.focus);
    vinet_manager_key(&m,&list,&s,VM_OK);assert(m.mode==VM_STATIONS&&list.count==2);
    /* Add to each group via actual menu and group cycle. */
    for(unsigned k=0;k<VG_COUNT;k++){
        m.mode=VM_MAIN;vinet_manager_key(&m,&list,&s,VM_SELECT);vinet_manager_key(&m,&list,&s,VM_OK);m.station_zone=0;m.station_action=0;vinet_manager_key(&m,&list,&s,VM_OK);assert(m.mode==VM_EDIT);
        vinet_manager_key(&m,&list,&s,VM_OK);assert(m.mode==VM_KEYS);
        vinet_manager_input_done(&m,&list,true,"Group fixture");
        m.focus=1;vinet_manager_key(&m,&list,&s,VM_OK);
        vinet_manager_input_done(&m,&list,true,"https://example.test/group-fixture");
        m.focus=2;while(m.edit_group!=k)vinet_manager_key(&m,&list,&s,VM_RIGHT);
        m.focus=3;vinet_manager_key(&m,&list,&s,VM_OK);
        assert(m.mode==VM_STATIONS&&m.notice==VN_SAVED&&m.groups.open==(int)k&&list.group==k);
    }
    assert(m.groups.count[0]==3&&m.groups.count[1]==98&&m.groups.count[2]==1);
    assert(vinet_playlist_search_all("Group fixture",m.results,VINET_SEARCH_MAX)==VG_COUNT);
    for(unsigned k=0;k<VG_COUNT;k++)assert(m.results[k].group==k);
#ifdef VINET_UI_068_RELEASE
    assert(m.groups.count[VG_DFM]==10);
    assert(vinet_groups_open(&m.groups,&list,VG_CUSTOM)&&vinet_groups_select(&m.groups,&list,VG_CUSTOM,0));
#endif
    assert(list.group==VG_CUSTOM&&list.count==1);
    m.mode=VM_MAIN;
    /* Transactional edit/delete in custom does not affect other groups. */
    vinet_manager_key(&m,&list,&s,VM_SELECT);vinet_manager_key(&m,&list,&s,VM_OK);assert(m.mode==VM_STATIONS);m.station_zone=0;m.station_action=1;vinet_manager_key(&m,&list,&s,VM_OK);
    strcpy(m.name,"Renamed custom");m.focus=3;vinet_manager_key(&m,&list,&s,VM_OK);
    assert(m.mode==VM_STATIONS&&!strcmp(list.items[0].name,"Renamed custom"));
    m.station_zone=0;m.station_action=2;vinet_manager_key(&m,&list,&s,VM_OK);
    m.focus=1;vinet_manager_key(&m,&list,&s,VM_OK);assert(m.mode==VM_STATIONS&&list.count==0);
    assert(vinet_playlist_load_group(&list,VG_RECORD)==VINET_LIST_USER&&list.count==98);
    assert(vinet_playlist_load_group(&list,VG_RUSSIAN)==VINET_LIST_USER&&list.count==3);
    m.mode=VM_MENU;m.menu_drop=VM_DROP_NONE;m.focus=VM_MENU_THEME;unsigned old=s.light;vinet_manager_key(&m,&list,&s,VM_OK);assert(s.light!=old);
    m.focus=VM_MENU_LANGUAGE;s.language=VLANG_RU;vinet_manager_key(&m,&list,&s,VM_OK);assert(m.menu_drop==VM_DROP_LANGUAGE&&s.language==VLANG_RU);
    vinet_manager_key(&m,&list,&s,VM_DOWN);vinet_manager_key(&m,&list,&s,VM_OK);assert(s.language==VLANG_EN&&m.menu_drop==VM_DROP_NONE);
    vinet_manager_key(&m,&list,&s,VM_OK);vinet_manager_key(&m,&list,&s,VM_BACK);assert(m.mode==VM_MENU&&m.menu_drop==VM_DROP_NONE);
    vinet_manager_key(&m,&list,&s,VM_BACK);assert(m.mode==VM_MAIN);
    assert(vinet_manager_main_move(&m,&list,VM_RIGHT)&&vinet_manager_main_confirm(&m)==VM_CONFIRM_PLAY);
    assert(vinet_manager_main_move(&m,&list,VM_RIGHT)&&vinet_manager_main_confirm(&m)==VM_CONFIRM_STOP);
    s.last_group=VG_RECORD;assert(vinet_settings_save(&s));memset(&s,0,sizeof(s));
    assert(vinet_settings_load(&s)&&s.language==VLANG_EN&&s.last_group==VG_RECORD);
    #ifdef VINET_UI_063_RELEASE
    set(14,"#EXTM3U\n#EXTINF:-1,Мой эфир\nhttps://example.test/aac\n");
    set(15,"http://example.test/plain\n");
    set(16,"ignored");
    vinet_groups_init(&m.groups,&list);
    assert(vinet_group_count()==VG_COUNT+2&&vinet_groups_rows(&m.groups,&list)==VG_COUNT+2);
    assert(!strcmp(vinet_group_file(VG_COUNT),"A test.m3u")&&!strcmp(vinet_group_external_name(VG_COUNT+1),"Мои станции"));
    assert(vinet_group_find_file("Мои станции.M3U8")==VG_COUNT+1&&m.groups.count[VG_COUNT]==1&&m.groups.count[VG_COUNT+1]==1);
    assert(vinet_groups_open(&m.groups,&list,VG_COUNT+1)&&vinet_groups_select(&m.groups,&list,VG_COUNT+1,0));
    assert(!strcmp(list.items[0].name,"Мой эфир"));
    assert(vinet_playlist_delete(&list,0)==VINET_EDIT_READ_ONLY&&vinet_playlist_update(&list,0,"Changed","http://example.test/x")==VINET_EDIT_READ_ONLY);
    assert(vinet_playlist_search_all("мой ЭФИР",m.results,VINET_SEARCH_MAX)==1&&m.results[0].group==VG_COUNT+1);
    s.last_group=VG_COUNT+1;strcpy(s.last_group_file,vinet_group_file(VG_COUNT+1));assert(vinet_settings_save(&s));
    set(15,NULL);vinet_groups_init(&m.groups,&list);assert(vinet_group_count()==VG_COUNT+1);
    assert(vinet_settings_load(&s)&&vinet_group_find_file(s.last_group_file)==VG_COUNT);
    /* 256 stations open and scroll to the last one. */
    File *big=&files[14];big->len=(unsigned)snprintf(big->data,sizeof(big->data),"#EXTM3U\n");
    for(unsigned i=0;i<256;i++)big->len+=(unsigned)snprintf(big->data+big->len,sizeof(big->data)-big->len,"#EXTINF:-1,Unique 063 fixture %u\nhttp://example.test/%u\n",i,i);
    vinet_groups_init(&m.groups,&list);assert(m.groups.count[VG_COUNT]==256&&vinet_groups_open(&m.groups,&list,VG_COUNT));
    assert(vinet_groups_select(&m.groups,&list,VG_COUNT,255)&&list.selected==255);
    assert(vinet_playlist_search_all("Unique 063 fixture",m.results,VINET_SEARCH_MAX)==256);
#ifdef VINET_UI_068_RELEASE
    assert(vinet_group_count()==VG_COUNT+1&&m.groups.count[VG_DFM]==10);
    assert(!strcmp(vinet_group_name(VLANG_RU,VG_DFM),"DFM RADIO")&&
           !strcmp(vinet_group_name(VLANG_EN,VG_DFM),"DFM RADIO"));
    assert(vinet_groups_open(&m.groups,&list,VG_DFM)&&vinet_groups_select(&m.groups,&list,VG_DFM,9));
    assert(!strcmp(list.items[9].name,"Group fixture"));
    puts("PASS: DFM standard group seeded on installation, editable, retained after restart, no duplicate discovered group; Custom stable ID.");
#endif
    puts("PASS: M3U/M3U8 auto-discovery, external read-only, stable filename restoration, plain M3U, 256 stations, saved network policies.");
    #endif
    puts("PASS: transactional M3U, recovery, all 97 Record stations, one open group, scrolling, all-group search, add to every group, isolated edit/delete, keyboard fallback, theme and language persistence.");
}
