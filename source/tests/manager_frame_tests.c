#include "diagnostic.h"
#include "audio_probe.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <psp2/io/dirent.h>
SceUID sceIoDopen(const char *p){(void)p;return -1;}
int sceIoDread(SceUID d,SceIoDirent *e){(void)d;(void)e;return 0;}
int sceIoDclose(SceUID d){(void)d;return 0;}
VinetEditResult vinet_playlist_update(VinetPlaylist *p,int i,const char *n,const char *u){(void)p;(void)i;(void)n;(void)u;return VINET_EDIT_OK;}
VinetEditResult vinet_playlist_delete(VinetPlaylist *p,unsigned i){(void)p;(void)i;return VINET_EDIT_OK;}
VinetListLoad vinet_playlist_load_group(VinetPlaylist *p,unsigned group){(void)p;(void)group;return VINET_LIST_USER;}
unsigned vinet_playlist_search_all(const char *q,VinetSearchHit *h,unsigned cap){(void)q;(void)h;(void)cap;return 0;}
static bool save_ok=true;static unsigned save_count;
bool vinet_settings_save(const VinetSettings *s){(void)s;save_count++;return save_ok;}
#ifdef VINET_UI_0623_RELEASE
static void tap_choice(VinetManager *m,VinetPlaylist *p,VinetSettings *s,unsigned row,unsigned value){
    VinetMenuChoices c=vinet_menu_choices(row,s->language);
    assert(value<c.count);
    int x=c.left;
    for(unsigned i=0;i<value;i++)x+=c.widths[i]+3;
    int y=vinet_menu_row_top(m,row)-vinet_menu_scroll_offset(m)+20;
    assert(vinet_manager_touch(m,p,x+c.widths[value]/2,y,0,0)==VM_OK);
    vinet_manager_key(m,p,s,VM_OK);
}
#endif
int main(void){
    static VinetPlaylist p;static VinetManager m;VinetSettings s={0};
    p.count=97;p.selected=96;p.top=88;p.group=VG_RECORD;
    m.groups.open=VG_RECORD;m.groups.count[VG_RUSSIAN]=32;m.groups.count[VG_RECORD]=97;m.groups.focus=98;m.groups.top=90;
    for(unsigned i=0;i<p.count;i++)snprintf(p.items[i].name,sizeof(p.items[i].name),"Русская станция %u - Long title",i);
    for(unsigned i=0;i<97;i++){m.results[i].group=VG_RECORD;m.results[i].index=i;strcpy(m.results[i].name,p.items[i].name);}
    m.search_count=97;m.search_top=91;m.edit_index=96;
#ifdef VINET_UI_0619_RELEASE
    m.mode=VM_MAIN;m.main_focus=VM_FOCUS_PLAY;
    assert(vinet_manager_main_move(&m,&p,VM_DOWN)&&m.main_focus==VM_FOCUS_PREV);
    assert(vinet_manager_main_confirm(&m)==VM_CONFIRM_PREV);
    assert(vinet_manager_main_move(&m,&p,VM_RIGHT)&&m.main_focus==VM_FOCUS_NEXT);
    assert(vinet_manager_main_confirm(&m)==VM_CONFIRM_NEXT);
    assert(vinet_manager_touch(&m,&p,600,370,0,0)==VM_OK&&m.main_focus==VM_FOCUS_PREV);
    assert(vinet_manager_touch(&m,&p,850,370,0,0)==VM_OK&&m.main_focus==VM_FOCUS_NEXT);
    puts("PASS: previous/next focus navigation and touch rectangles.");
#endif
    memset(m.url,'q',sizeof(m.url)-1);memset(m.input,'z',sizeof(m.input)-1);strcpy(m.name,"Тестовая станция");
    size_t n=(size_t)1024*VINET_HEIGHT;uint32_t *a=malloc((n+2)*sizeof(*a));assert(a);
    diagnostic_playlist_view(&p,63,VINET_LIST_USER);diagnostic_manager_view(&m,&s);
    VinetUiStatus status={.battery=100,.network=VNET_WIFI,.charging=true,.seconds=3601,.traffic=115209999,.memory_known=true,.ui_memory=3500000};
    diagnostic_system_view(&status);
    VinetStreamInfo info={.codec=VINET_CODEC_AAC,.bitrate_kbps=96,.sample_rate=44100,.channels=2,.title="Исполнитель - Песня"};diagnostic_stream_view(&info);
    for(unsigned lang=VLANG_RU;lang<=VLANG_EN;lang++)for(unsigned light=0;light<2;light++)for(unsigned mode=0;mode<=VM_STATIONS;mode++){
        s.language=lang;s.light=light;m.mode=mode;m.focus=mode==VM_SEARCH?96:0;
        for(unsigned page=0;page<(mode==VM_KEYS?6u:mode==VM_MENU?3u:mode==VM_MAIN?7u:mode==VM_HELP?2u:1u);page++){
            m.native_active=mode==VM_KEYS&&page==5; m.page=page%5;m.key_index=vinet_manager_key_count(m.page)-1;
            m.help_scroll=mode==VM_HELP&&page?VM_HELP_SCROLL_MAX:0;
            m.menu_drop=mode==VM_MENU?page:0;m.drop_focus=0;m.main_focus=mode==VM_MAIN?page:0;
            status.network=page;diagnostic_system_view(&status);
            for(size_t i=0;i<n+2;i++)a[i]=0xdeadbeef;
            diagnostic_draw_system(a+1,1024,true,2,1);
            assert(a[0]==0xdeadbeef&&a[n+1]==0xdeadbeef);
            for(unsigned y=0;y<VINET_HEIGHT;y++)for(unsigned x=VINET_WIDTH;x<1024;x++)assert(a[1+y*1024+x]==0xdeadbeef);
        }
    }
#ifdef VINET_UI_064_RELEASE
    /* Compare incremental private-frame rendering to a fresh full render,
       including overscroll jumps, reversals, theme/language/status changes
       and SDK-like padded rows. No writes may touch padding or guards. */
    const unsigned positions[]={0,24,48,72,168,144,120,96,72,48,24,0,VM_HELP_SCROLL_MAX,VM_HELP_SCROLL_MAX-1,VM_HELP_SCROLL_MAX,0,0};
    for(unsigned pitch=VINET_WIDTH;pitch<=1024;pitch+=64){
        size_t count=(size_t)pitch*VINET_HEIGHT;
        uint32_t *fast=malloc((count+2)*sizeof(*fast)),*full=malloc((count+2)*sizeof(*full));assert(fast&&full);
        for(size_t i=0;i<count+2;i++)fast[i]=full[i]=0xdeadbeef;
        VinetHelpFrame cache={0};m.mode=VM_HELP;
        for(unsigned lang=VLANG_RU;lang<=VLANG_EN;lang++)for(unsigned light=0;light<2;light++){
            s.language=lang;s.light=light;
            for(unsigned k=0;k<sizeof(positions)/sizeof(positions[0]);k++){
                m.help_scroll=positions[k];
                status.battery=44+(int)(k%5);status.network=k%3;status.charging=k%2;diagnostic_system_view(&status);
                assert(diagnostic_prepare_help(fast+1,pitch,&cache));
                diagnostic_draw_system(full+1,pitch,true,2,1);
                unsigned expected=k==0?413u:(positions[k]>positions[k-1]?positions[k]-positions[k-1]:positions[k-1]-positions[k]);
                if(expected>413u)expected=413u; /* jumps beyond viewport redraw it entirely */
                assert(cache.body_rows==expected);
                assert(!memcmp(fast,full,(count+2)*sizeof(*fast)));
                assert(fast[0]==0xdeadbeef&&fast[count+1]==0xdeadbeef);
                for(unsigned y=0;y<VINET_HEIGHT;y++)for(unsigned x=VINET_WIDTH;x<pitch;x++)assert(fast[1+y*pitch+x]==0xdeadbeef);
            }
        }
        m.mode=VM_MAIN;assert(!diagnostic_prepare_help(fast+1,pitch,&cache)&&!cache.valid);
        diagnostic_draw_system(fast+1,pitch,true,2,1);
        m.mode=VM_HELP;m.help_scroll=168;assert(diagnostic_prepare_help(fast+1,pitch,&cache)&&cache.body_rows==413);
        diagnostic_draw_system(full+1,pitch,true,2,1);
        assert(!memcmp(fast,full,(count+2)*sizeof(*fast)));
        free(fast);free(full);
    }
    puts("PASS: incremental help matches full render pixel for pixel in both languages/themes and packed/padded frames; 24-row redraw per normal swipe, no stale pixels, guarded cache reset.");
#endif
#ifdef VINET_UI_065_RELEASE
    for(unsigned pitch=VINET_WIDTH;pitch<=1024;pitch+=64){
        size_t count=(size_t)pitch*VINET_HEIGHT;
        uint32_t *fast=malloc((count+2)*sizeof(*fast)),*full=malloc((count+2)*sizeof(*full));assert(fast&&full);
        for(size_t i=0;i<count+2;i++)fast[i]=full[i]=0xdeadbeef;
        VinetImeFrame cache={0};m.mode=VM_KEYS;m.native_active=true;
        const char *inputs[]={"","Тестовая радиостанция","ABC","https://example.com/radio","Проверка 123",""};
        for(unsigned lang=VLANG_RU;lang<=VLANG_EN;lang++)for(unsigned light=0;light<2;light++){
            s.language=lang;s.light=light;
            for(unsigned k=0;k<sizeof(inputs)/sizeof(inputs[0]);k++){
                strcpy(m.input,inputs[k]);m.use_url=k%2;m.key_return=k%3?VM_EDIT:VM_SEARCH;
                m.notice=k%2?VN_TEXT_LONG:VN_NONE;status.network=k%3;status.battery=44+k;
                diagnostic_system_view(&status);
                assert(diagnostic_prepare_native_ime(fast+1,pitch,&cache,2));
                assert(cache.body_rows==(k?165u:VINET_HEIGHT));
                diagnostic_draw_system(full+1,pitch,true,2,1);
                assert(!memcmp(fast,full,(count+2)*sizeof(*fast)));
            }
        }
        m.native_active=false;assert(!diagnostic_prepare_native_ime(fast+1,pitch,&cache,2)&&!cache.valid);
        diagnostic_draw_system(fast+1,pitch,true,2,1);
        m.native_active=true;assert(diagnostic_prepare_native_ime(fast+1,pitch,&cache,2)&&cache.body_rows==VINET_HEIGHT);
        diagnostic_draw_system(full+1,pitch,true,2,1);
        assert(!memcmp(fast,full,(count+2)*sizeof(*fast)));
        free(fast);free(full);
    }
    puts("PASS: native IME incremental stage equals full render for typed/deleted UTF-8, notices, different fields, theme/language, network, and padded pitch.");
#endif
    s.language=VLANG_RU;s.light=false;m.mode=VM_MAIN;m.groups.top=0;m.main_focus=VM_FOCUS_LIST;
    strcpy(info.title,"Исполнитель - Очень длинное название музыкальной композиции, которое прокручивается плавно");
    diagnostic_stream_view(&info);diagnostic_draw_system(a+1,1024,true,2,1);
    diagnostic_marquee(a+1,1024,1000000,2,true);
    uint32_t *snapshot=malloc(n*sizeof(*snapshot));assert(snapshot);memcpy(snapshot,a+1,n*sizeof(*snapshot));
    for(unsigned tick=1;tick<=12;tick++)diagnostic_marquee(a+1,1024,1000000+tick*66667ull,2,false);
    assert(!memcmp(snapshot,a+1,n*sizeof(*snapshot)));
    for(unsigned tick=13;tick<=60;tick++)diagnostic_marquee(a+1,1024,1000000+tick*66667ull,2,false);
    unsigned live_pixels=0;
    for(unsigned y=143;y<174;y++)for(unsigned x=550;x<924;x++)
        if(snapshot[y*1024+x]==0xffacc669u)live_pixels++;
    assert(live_pixels>0); /* status dot/label above separator */
    unsigned changed=0;
    for(unsigned y=0;y<VINET_HEIGHT;y++)for(unsigned x=0;x<1024;x++)if(a[1+y*1024+x]!=snapshot[y*1024+x]){
        assert(x>=VINET_TRACK_X&&x<VINET_TRACK_X+VINET_TRACK_W&&y>=VINET_TRACK_Y&&y<VINET_TRACK_Y+VINET_TRACK_H);changed++;
    }
    assert(changed>0);
    diagnostic_marquee(a+1,1024,10000000,2,false);assert(!memcmp(snapshot,a+1,n*sizeof(*snapshot)));
    free(snapshot);puts("PASS: title scroll moves only within track row, pauses, resets after inactive gap.");
#ifdef VINET_UI_067_RELEASE
    /* Static bottom panel must survive every playback state and simultaneous
       playlist/log/manager warnings without changing a pixel. */
    for(unsigned lang=VLANG_RU;lang<=VLANG_EN;lang++)for(unsigned light=0;light<2;light++){
        s.language=lang;s.light=light;m.mode=VM_MAIN;m.notice=VN_NONE;
        p.skipped=0;m.groups.open=VG_RECORD;
        diagnostic_playlist_view(&p,63,VINET_LIST_USER);
        diagnostic_draw_system(a+1,1024,true,VINET_AUDIO_PLAYING,1);
        uint32_t *bottom=malloc(411u*114u*sizeof(*bottom));assert(bottom);
        for(unsigned y=0;y<114;y++)memcpy(bottom+y*411,a+1+(418+y)*1024+532,411*sizeof(*bottom));
        m.notice=VN_IO;p.skipped=3;diagnostic_playlist_view(&p,63,VINET_LIST_ERROR);
        for(unsigned state=0;state<=VINET_AUDIO_BUFFERING;state++){
            diagnostic_draw_system(a+1,1024,false,state,1);
            for(unsigned y=0;y<114;y++)assert(!memcmp(bottom+y*411,a+1+(418+y)*1024+532,411*sizeof(*bottom)));
        }
        free(bottom);
        assert(vinet_manager_touch(&m,&p,735,480,0,0)==VM_TOUCH_NONE);
    }
    p.skipped=0;m.notice=VN_NONE;diagnostic_playlist_view(&p,63,VINET_LIST_USER);
    puts("PASS: bottom advisory is non-interactive and pixel-identical across audio states and simultaneous warnings in both themes/languages.");
#endif
#ifdef VINET_RELEASE_100
    for(unsigned lang=VLANG_RU;lang<=VLANG_EN;lang++)for(unsigned light=0;light<2;light++){
        s.language=lang;s.light=light;m.mode=VM_STATS;
        diagnostic_draw_system(a+1,1024,true,VINET_AUDIO_PLAYING,1);
        unsigned fg=light?0xff3b2d20u:0xfff8f2edu;
        int min_x=920,max_x=750,min_y=535,max_y=495;
        for(int yy=500;yy<530;yy++)for(int xx=755;xx<917;xx++){
            if(a[1+yy*1024+xx]==fg){
                if(xx<min_x)min_x=xx;
                if(xx>max_x)max_x=xx;
                if(yy<min_y)min_y=yy;
                if(yy>max_y)max_y=yy;
            }
        }
        assert(max_x>min_x&&max_y>min_y);
        assert(abs(min_x+max_x-1671)<=4);
        assert(abs(min_y+max_y-1029)<=6);
    }
    puts("PASS: statistics Back label centered in both themes and languages.");
#endif
    if(getenv("VINET_RENDER_PREVIEW")){
#ifdef VINET_UI_0623_RELEASE
        s.show_clock=1;status.clock_minute=21*60+17;status.clock_known=true;
#endif
        s.language=VLANG_RU;s.light=false;s.touch_enabled=1;s.compressed_buffer_kib=256;s.reconnect_attempts=-1;m.mode=VM_MAIN;m.groups.focus=2;m.groups.top=0;m.main_focus=VM_FOCUS_LIST;
        m.groups.open=VG_RECORD;
        diagnostic_active_label("Радио Record");
        const char *record_names[]={"Record","Tiesto","David Guetta","Armin van Buuren","Russian Mix","Супердискотека 90-х","Russian Hits","Chill-Out","Deep"};
        for(unsigned i=0;i<sizeof(record_names)/sizeof(record_names[0]);i++)strcpy(p.items[i].name,record_names[i]);
        m.groups.load[VG_RUSSIAN]=m.groups.load[VG_RECORD]=VINET_LIST_USER;
        diagnostic_playlist_view(&p,0,VINET_LIST_USER);
        VinetStreamInfo preview={.codec=VINET_CODEC_AAC,.sample_rate=44100,.bitrate_kbps=96,.channels=2,.title="Пример исполнителя - Название композиции"};diagnostic_stream_view(&preview);
        const char *names[]={"main","mobile","offline","settings","language","light","help","marquee","help-en","help-light","help-en-light","stats","stats-light","settings-back","help-bottom","help-en-bottom"};
        for(unsigned mode=0;mode<16;mode++){
            m.mode=(mode==6||(mode>=8&&mode<=10)||mode>=14)?VM_HELP:(mode==3||mode==4||mode==13)?VM_MENU:(mode==11||mode==12)?VM_STATS:VM_MAIN;
            m.menu_drop=mode==3?VM_DROP_STATIONS:mode==4?VM_DROP_LANGUAGE:VM_DROP_NONE;m.drop_focus=mode==4?1:0;m.focus=mode==13?VM_MENU_BACK:mode==4?VM_MENU_LANGUAGE:VM_MENU_STATIONS;
            m.help_scroll=mode>=14?VM_HELP_SCROLL_MAX:0;
            s.language=(mode==8||mode==10||mode==15)?VLANG_EN:VLANG_RU;s.light=(mode==5||mode==9||mode==10||mode==12);status.network=mode==1?VNET_MOBILE:mode==2?VNET_OFF:VNET_WIFI;status.battery=42;status.charging=mode==5;diagnostic_system_view(&status);
            if(mode==7){strcpy(preview.title,"Исполнитель - Очень длинное название музыкальной композиции, которое прокручивается плавно");diagnostic_stream_view(&preview);}
            diagnostic_draw_system(a+1,1024,true,2,1);
            if(mode==7)for(unsigned tick=1;tick<=75;tick++)diagnostic_marquee(a+1,1024,tick*66667ull,2,tick==1);
            char path[128];snprintf(path,sizeof(path),"build-host-0.6.4-ui/%s.ppm",names[mode]);FILE *f=fopen(path,"wb");assert(f);
            fprintf(f,"P6\n960 544\n255\n");
            for(unsigned y=0;y<544;y++)for(unsigned x=0;x<960;x++){
                uint32_t px=a[1+y*1024+x];unsigned char rgb[3]={px&255,(px>>8)&255,(px>>16)&255};fwrite(rgb,1,3,f);
            }
            fclose(f);
        }
    }
#ifdef VINET_UI_066_RELEASE
    if(getenv("VINET_LOG_PREVIEW")){
        for(unsigned i=0;i<
#ifdef VINET_UI_067_RELEASE
            8
#else
            4
#endif
            ;i++){
            m.mode=i<4?VM_MENU:VM_MAIN;m.menu_drop=i==2?VM_DROP_STATIONS:i==3?VM_DROP_LANGUAGE:VM_DROP_NONE;
            m.focus=VM_MENU_LOG;m.log_requested=i!=1;m.log_active=i==1;m.notice=VN_NONE;
            s.language=i%2?VLANG_EN:VLANG_RU;s.light=i==3||i==5||i==7;
#ifdef VINET_UI_067_RELEASE
            if(i>=4){m.main_focus=VM_FOCUS_LIST;m.groups.focus=3;m.groups.top=0;
                m.notice=i>=6?VN_IO:VN_NONE;p.skipped=i>=6?3:0;
                diagnostic_playlist_view(&p,63,i>=6?VINET_LIST_ERROR:VINET_LIST_USER);
            }
            diagnostic_draw_system(a+1,1024,i<6,i>=6?VINET_AUDIO_ERROR:VINET_AUDIO_PLAYING,1);
            char path[128];
#ifdef VINET_UI_068_RELEASE
            snprintf(path,sizeof(path),"build-host-0.6.8-ui/advisory-%u.ppm",i);
#else
            snprintf(path,sizeof(path),"build-host-0.6.7-ui/advisory-%u.ppm",i);
#endif
#else
            diagnostic_draw_system(a+1,1024,true,2,1);
            char path[128];snprintf(path,sizeof(path),"build-host-0.6.6-ui/log-menu-%u.ppm",i);
#endif
            FILE *f=fopen(path,"wb");assert(f);fprintf(f,"P6\n960 544\n255\n");
            for(unsigned y=0;y<544;y++)for(unsigned x=0;x<960;x++){
                uint32_t px=a[1+y*1024+x];unsigned char rgb[3]={px&255,(px>>8)&255,(px>>16)&255};fwrite(rgb,1,3,f);
            }
            fclose(f);
        }
    }
#endif
#ifdef VINET_UI_0615_RELEASE
#ifdef VINET_UI_0623_RELEASE
    vinet_settings_defaults(&s);vinet_manager_buffer_init(&m,s.compressed_buffer_kib);
    m.mode=VM_MENU;m.menu_drop=VM_DROP_NONE;m.focus=VM_MENU_BUFFER;m.settings_readonly=false;
    vinet_manager_key(&m,&p,&s,VM_R);assert(s.compressed_buffer_kib==512&&m.buffer_effective==512);
    vinet_manager_key(&m,&p,&s,VM_R);assert(s.compressed_buffer_kib==1024&&m.buffer_effective==512);
#ifdef VINET_UI_0617_RELEASE
    /* Cancel pending increase, cycle through just the four supported sizes. */
    vinet_manager_key(&m,&p,&s,VM_R);assert(s.compressed_buffer_kib==128&&m.buffer_effective==128);
    vinet_manager_key(&m,&p,&s,VM_L);assert(s.compressed_buffer_kib==1024&&m.buffer_effective==128);
    vinet_manager_buffer_init(&m,s.compressed_buffer_kib);assert(m.buffer_effective==1024);
    vinet_manager_key(&m,&p,&s,VM_L);assert(s.compressed_buffer_kib==512&&m.buffer_effective==1024);
    vinet_manager_key(&m,&p,&s,VM_L);assert(s.compressed_buffer_kib==256&&m.buffer_effective==1024);
    vinet_manager_key(&m,&p,&s,VM_L);assert(s.compressed_buffer_kib==128&&m.buffer_effective==1024);
    vinet_manager_key(&m,&p,&s,VM_L);assert(s.compressed_buffer_kib==1024&&m.buffer_effective==1024);
    vinet_manager_key(&m,&p,&s,VM_L);assert(s.compressed_buffer_kib==512&&m.buffer_effective==1024);
    vinet_manager_buffer_init(&m,s.compressed_buffer_kib);assert(m.buffer_effective==512);
#else
    vinet_manager_key(&m,&p,&s,VM_R);assert(s.compressed_buffer_kib==2048&&m.buffer_effective==512);
    vinet_manager_buffer_init(&m,2048);vinet_manager_key(&m,&p,&s,VM_L);assert(s.compressed_buffer_kib==1024&&m.buffer_effective==1024);
    vinet_manager_key(&m,&p,&s,VM_L);assert(s.compressed_buffer_kib==512&&m.buffer_effective==512);
#endif
    m.focus=VM_MENU_INTERVAL;assert(s.reconnect_seconds==3);
    vinet_manager_key(&m,&p,&s,VM_R);assert(s.reconnect_seconds==5);
    vinet_manager_key(&m,&p,&s,VM_R);assert(s.reconnect_seconds==10);
    vinet_manager_key(&m,&p,&s,VM_R);assert(s.reconnect_seconds==3);
#ifdef VINET_UI_0617_RELEASE
    const unsigned sizes[]={128,256,512,1024};
#else
    const unsigned sizes[]={128,256,512,1024,2048};
#endif
    m.focus=VM_MENU_QUICK;assert(s.quick_control==0);vinet_manager_key(&m,&p,&s,VM_OK);assert(s.quick_control==1);vinet_manager_key(&m,&p,&s,VM_OK);assert(s.quick_control==0);
    m.focus=VM_MENU_STATIONS;vinet_manager_key(&m,&p,&s,VM_RIGHT);assert(m.focus==VM_MENU_BUFFER);
    vinet_manager_key(&m,&p,&s,VM_LEFT);assert(m.focus==VM_MENU_STATIONS);
    m.focus=VM_MENU_INTERVAL;vinet_manager_key(&m,&p,&s,VM_DOWN);assert(m.focus==VM_MENU_LOG);
    m.focus=VM_MENU_CLOCK;assert(!s.show_clock);vinet_manager_key(&m,&p,&s,VM_OK);assert(s.show_clock);vinet_manager_key(&m,&p,&s,VM_OK);assert(!s.show_clock);
    /* Disabled clock must not generate redraws; enabled one changes only its minute. */
    VinetUiStatus clock_status=status;clock_status.clock_known=true;clock_status.clock_minute=1439;
    diagnostic_system_view(&status);assert(!diagnostic_system_view(&clock_status));
    s.show_clock=1;clock_status.clock_minute=0;assert(diagnostic_system_view(&clock_status));assert(!diagnostic_system_view(&clock_status));
    s.show_clock=0;clock_status.clock_minute=1;assert(!diagnostic_system_view(&clock_status));
    m.focus=VM_MENU_LANGUAGE;s.language=VLANG_EN;
    vinet_manager_key(&m,&p,&s,VM_OK);assert(m.menu_drop==VM_DROP_NONE&&s.language==VLANG_RU);
    vinet_manager_key(&m,&p,&s,VM_L);assert(s.language==VLANG_EN);
    tap_choice(&m,&p,&s,VM_MENU_LANGUAGE,1);assert(s.language==VLANG_RU);
    tap_choice(&m,&p,&s,VM_MENU_LANGUAGE,0);assert(s.language==VLANG_EN);
    /* All chips select their actual value directly, not the next value. */
    unsigned num[]={128,256,512,1024};const int retries[]={0,3,5,10,-1};const unsigned intervals[]={3,5,10};
    for(unsigned lang=VLANG_RU;lang<=VLANG_EN;lang++){
        s.language=lang;m.menu_scroll=0;
        for(unsigned i=0;i<2;i++){tap_choice(&m,&p,&s,VM_MENU_THEME,i);assert(s.light==i);}
        for(unsigned i=0;i<4;i++){tap_choice(&m,&p,&s,VM_MENU_BUFFER,i);assert(s.compressed_buffer_kib==num[i]);}
        for(unsigned i=0;i<5;i++){tap_choice(&m,&p,&s,VM_MENU_RECONNECT,i);assert(s.reconnect_attempts==retries[i]);}
        for(unsigned i=0;i<3;i++){tap_choice(&m,&p,&s,VM_MENU_INTERVAL,i);assert(s.reconnect_seconds==intervals[i]);}
        unsigned before=save_count;
        tap_choice(&m,&p,&s,VM_MENU_INTERVAL,2);assert(save_count==before);
        /* Touch gap and label should never write; D-pad X still cycles. */
        VinetMenuChoices c=vinet_menu_choices(VM_MENU_INTERVAL,s.language);
        int y=vinet_menu_row_top(&m,VM_MENU_INTERVAL)-vinet_menu_scroll_offset(&m)+20;
        assert(vinet_manager_touch(&m,&p,c.left+c.widths[0],y,0,0)==VM_OK);
        vinet_manager_key(&m,&p,&s,VM_OK);assert(save_count==before);
        assert(vinet_manager_touch(&m,&p,vinet_menu_card_x(VM_MENU_INTERVAL)+20,y,0,0)==VM_OK);
        vinet_manager_key(&m,&p,&s,VM_OK);assert(save_count==before);
        vinet_manager_key(&m,&p,&s,VM_OK);assert(s.reconnect_seconds==3);
        m.settings_readonly=true;tap_choice(&m,&p,&s,VM_MENU_INTERVAL,1);
        assert(s.reconnect_seconds==3&&m.notice==VN_SETTINGS_RO&&save_count==before+1);
        m.settings_readonly=false;save_ok=false;tap_choice(&m,&p,&s,VM_MENU_BUFFER,1);
        assert(s.compressed_buffer_kib==1024&&m.notice==VN_IO&&m.buffer_selected==1024);
        save_ok=true;
    }
    m.log_requested=m.log_active=false;s.quick_control=m.quick_requested_at_start=false;m.quick_active=false;
    vinet_manager_buffer_init(&m,512);s.compressed_buffer_kib=512;
    assert(!vinet_menu_restart_pending(&m,&s));
    tap_choice(&m,&p,&s,VM_MENU_BUFFER,3);assert(m.buffer_effective==512&&vinet_menu_restart_pending(&m,&s));
    tap_choice(&m,&p,&s,VM_MENU_BUFFER,2);assert(!vinet_menu_restart_pending(&m,&s));
    vinet_manager_buffer_init(&m,1024);s.compressed_buffer_kib=1024;
    tap_choice(&m,&p,&s,VM_MENU_BUFFER,1);assert(m.buffer_effective==1024&&vinet_menu_restart_pending(&m,&s));
    tap_choice(&m,&p,&s,VM_MENU_BUFFER,3);assert(!vinet_menu_restart_pending(&m,&s));
    vinet_manager_buffer_init(&m,512);s.compressed_buffer_kib=512;
    m.focus=VM_MENU_QUICK;vinet_manager_key(&m,&p,&s,VM_OK);assert(vinet_menu_restart_pending(&m,&s));
    vinet_manager_key(&m,&p,&s,VM_OK);assert(!vinet_menu_restart_pending(&m,&s));
    m.log_requested=true;assert(vinet_menu_restart_pending(&m,&s));m.log_requested=false;
    assert(!vinet_menu_restart_pending(&m,&s));
    /* All normal settings fit, hints have extra bottom padding. */
    assert(vinet_menu_scroll_max(&m)==0&&vinet_menu_hint_gap(&m,VM_MENU_LOG)==50);
    puts("PASS: direct chip taps, gaps, no-op/rejected saves, D-pad/L/R, clock and unified restart state."); 

#else
    vinet_settings_defaults(&s);vinet_manager_buffer_init(&m,s.compressed_buffer_kib);
    m.mode=VM_MENU;m.menu_drop=VM_DROP_NONE;m.focus=VM_MENU_BUFFER;m.settings_readonly=false;
    vinet_manager_key(&m,&p,&s,VM_RIGHT);assert(s.compressed_buffer_kib==512&&m.buffer_effective==512);
    vinet_manager_key(&m,&p,&s,VM_RIGHT);assert(s.compressed_buffer_kib==1024&&m.buffer_effective==512);
#ifdef VINET_UI_0617_RELEASE
    /* Cancel pending increase, cycle through just the four supported sizes. */
    vinet_manager_key(&m,&p,&s,VM_RIGHT);assert(s.compressed_buffer_kib==128&&m.buffer_effective==128);
    vinet_manager_key(&m,&p,&s,VM_LEFT);assert(s.compressed_buffer_kib==1024&&m.buffer_effective==128);
    vinet_manager_buffer_init(&m,s.compressed_buffer_kib);assert(m.buffer_effective==1024);
    vinet_manager_key(&m,&p,&s,VM_LEFT);assert(s.compressed_buffer_kib==512&&m.buffer_effective==1024);
    vinet_manager_key(&m,&p,&s,VM_LEFT);assert(s.compressed_buffer_kib==256&&m.buffer_effective==1024);
    vinet_manager_key(&m,&p,&s,VM_LEFT);assert(s.compressed_buffer_kib==128&&m.buffer_effective==1024);
    vinet_manager_key(&m,&p,&s,VM_LEFT);assert(s.compressed_buffer_kib==1024&&m.buffer_effective==1024);
    vinet_manager_key(&m,&p,&s,VM_LEFT);assert(s.compressed_buffer_kib==512&&m.buffer_effective==1024);
    vinet_manager_buffer_init(&m,s.compressed_buffer_kib);assert(m.buffer_effective==512);
#else
    vinet_manager_key(&m,&p,&s,VM_RIGHT);assert(s.compressed_buffer_kib==2048&&m.buffer_effective==512);
    vinet_manager_buffer_init(&m,2048);vinet_manager_key(&m,&p,&s,VM_LEFT);assert(s.compressed_buffer_kib==1024&&m.buffer_effective==1024);
    vinet_manager_key(&m,&p,&s,VM_LEFT);assert(s.compressed_buffer_kib==512&&m.buffer_effective==512);
#endif
    m.focus=VM_MENU_INTERVAL;assert(s.reconnect_seconds==3);
    vinet_manager_key(&m,&p,&s,VM_RIGHT);assert(s.reconnect_seconds==5);
    vinet_manager_key(&m,&p,&s,VM_RIGHT);assert(s.reconnect_seconds==10);
    vinet_manager_key(&m,&p,&s,VM_RIGHT);assert(s.reconnect_seconds==3);
#ifdef VINET_UI_0617_RELEASE
    const unsigned sizes[]={128,256,512,1024};
#else
    const unsigned sizes[]={128,256,512,1024,2048};
#endif
    m.focus=VM_MENU_QUICK;assert(s.quick_control==0);vinet_manager_key(&m,&p,&s,VM_OK);assert(s.quick_control==1);vinet_manager_key(&m,&p,&s,VM_OK);assert(s.quick_control==0);
#endif
    const unsigned count=sizeof(sizes)/sizeof(sizes[0]);
    const int retry_values[]={-1,0,3,5,10};
#ifdef VINET_UI_0623_RELEASE
    status.clock_minute=21*60+17;status.clock_known=true;s.show_clock=1;diagnostic_system_view(&status);
#endif
    for(unsigned lang=VLANG_RU;lang<=VLANG_EN;lang++)for(unsigned light=0;light<2;light++)for(unsigned k=0;k<count;k++){
        s.compressed_buffer_kib=sizes[k];s.reconnect_attempts=retry_values[k];s.language=lang;s.light=light;
        m.buffer_selected=sizes[k];m.buffer_effective=256;m.focus=VM_MENU_BUFFER;m.mode=VM_MENU;m.menu_drop=VM_DROP_NONE;m.notice=VN_NONE;
#ifdef VINET_UI_0618_RELEASE
        m.menu_scroll=0;
#ifdef VINET_UI_0619_RELEASE
#ifndef VINET_UI_0623_RELEASE
        assert(vinet_menu_scroll_max(&m)>0);
#endif
#else
        assert((vinet_menu_scroll_max(&m)>0)==(k==count-1));
#endif
        #ifdef VINET_UI_0623_RELEASE
        assert(vinet_menu_row_height(VM_DROP_NONE)==40&&VM_MENU_STEP-VM_MENU_HEIGHT==6);
#else
        assert(vinet_menu_row_height(VM_DROP_NONE)==32&&VM_MENU_STEP-VM_MENU_HEIGHT==6);
#endif
#endif
        for(size_t z=0;z<n+2;z++)a[z]=0xdeadbeef;
        diagnostic_draw_system(a+1,1024,true,VINET_AUDIO_STOPPED,1);
        assert(a[0]==0xdeadbeef&&a[n+1]==0xdeadbeef);
        for(unsigned y=0;y<VINET_HEIGHT;y++)for(unsigned x=VINET_WIDTH;x<1024;x++)assert(a[1+y*1024+x]==0xdeadbeef);
        if(k==count-1||k==0){
            char path[150];
#if defined(VINET_UI_0623_RELEASE)
            snprintf(path,sizeof(path),"build-host-0623/settings-%u-%u-%u.ppm",k,lang,light);
#elif defined(VINET_UI_0622_RELEASE)
            snprintf(path,sizeof(path),"build-host-0622/settings-%u-%u-%u.ppm",k,lang,light);
#elif defined(VINET_UI_0620_RELEASE)
            snprintf(path,sizeof(path),"build-host-0620/settings-%u-%u-%u.ppm",k,lang,light);
#elif defined(VINET_UI_0618_RELEASE)
            snprintf(path,sizeof(path),"build-host-0618/settings-%u-%u-%u.ppm",k,lang,light);
#elif defined(VINET_UI_0617_RELEASE)
            snprintf(path,sizeof(path),"build-host-0617/settings-%u-%u-%u.ppm",k,lang,light);
#elif defined(VINET_MEM5_EXPERIMENT)
            snprintf(path,sizeof(path),"build-host-0616/settings-%u-%u-%u.ppm",k,lang,light);
#else
            snprintf(path,sizeof(path),"build-host-0615/settings-%u-%u-%u.ppm",k,lang,light);
#endif
            FILE *f=fopen(path,"wb");assert(f);fprintf(f,"P6\n960 544\n255\n");
            for(unsigned y=0;y<544;y++)for(unsigned x=0;x<960;x++){uint32_t px=a[1+y*1024+x];unsigned char rgb[3]={px&255,(px>>8)&255,(px>>16)&255};fwrite(rgb,1,3,f);}
            fclose(f);
        }
#ifdef VINET_UI_0618_RELEASE
        uint32_t *saved=malloc(n*sizeof(*saved));assert(saved);
        memcpy(saved,a+1,n*sizeof(*saved));
        int max=vinet_menu_scroll_max(&m);
        if(max){
            assert(vinet_manager_touch_scroll_step(&m,220,150)==VM_MENU_SCROLL_STEP);
            if(m.menu_scroll<(unsigned)max){assert(vinet_manager_scroll(&m,&p,220,150,20));}assert(m.menu_scroll==(unsigned)max);
            assert(!vinet_manager_scroll(&m,&p,220,150,1));
            diagnostic_draw_system(a+1,1024,true,VINET_AUDIO_STOPPED,1);
            assert(!memcmp(saved,a+1,VM_MENU_Y*1024*sizeof(*saved)));
            assert(!memcmp(saved+VM_MENU_VIEW_BOTTOM*1024,a+1+VM_MENU_VIEW_BOTTOM*1024,(VINET_HEIGHT-VM_MENU_VIEW_BOTTOM)*1024*sizeof(*saved)));
            assert(vinet_manager_touch(&m,&p,220,VM_MENU_Y-1,0,0)==VM_TOUCH_NONE);
            assert(vinet_manager_touch(&m,&p,220,VM_MENU_VIEW_BOTTOM,0,0)==VM_TOUCH_NONE);
            assert(vinet_manager_scroll(&m,&p,220,150,-20)&&m.menu_scroll==0);
            m.focus=VM_MENU_INTERVAL;vinet_manager_key(&m,&p,&s,VM_DOWN);
#ifdef VINET_UI_0623_RELEASE
            assert(m.focus==VM_MENU_LOG);vinet_manager_key(&m,&p,&s,VM_DOWN);
#else
            assert(m.focus==VM_MENU_QUICK);vinet_manager_key(&m,&p,&s,VM_DOWN);
#endif
#ifdef VINET_UI_0623_RELEASE
            assert(m.focus==VM_MENU_BACK);vinet_manager_key(&m,&p,&s,VM_UP);assert(m.focus==VM_MENU_QUICK);
#else
            assert(m.focus==VM_MENU_LOG);
#endif
#ifdef VINET_UI_0619_RELEASE
            assert(m.menu_scroll<=(unsigned)max);
            if(m.menu_scroll<(unsigned)max){assert(vinet_manager_scroll(&m,&p,220,150,20));}assert(m.menu_scroll==(unsigned)max);
#else
            assert(m.menu_scroll==(unsigned)max);
#endif
            if(k==count-1){
                diagnostic_draw_system(a+1,1024,true,VINET_AUDIO_STOPPED,1);
                char path[150];
#if defined(VINET_UI_0623_RELEASE)
                snprintf(path,sizeof(path),"build-host-0623/settings-bottom-%u-%u.ppm",lang,light);
#elif defined(VINET_UI_0622_RELEASE)
                snprintf(path,sizeof(path),"build-host-0622/settings-bottom-%u-%u.ppm",lang,light);
#elif defined(VINET_UI_0620_RELEASE)
                snprintf(path,sizeof(path),"build-host-0620/settings-bottom-%u-%u.ppm",lang,light);
#else
                snprintf(path,sizeof(path),"build-host-0618/settings-bottom-%u-%u.ppm",lang,light);
#endif
                FILE *f=fopen(path,"wb");assert(f);fprintf(f,"P6\n960 544\n255\n");
                for(unsigned yy=0;yy<544;yy++)for(unsigned xx=0;xx<960;xx++){uint32_t px=a[1+yy*1024+xx];unsigned char rgb[3]={px&255,(px>>8)&255,(px>>16)&255};fwrite(rgb,1,3,f);}
                fclose(f);
            }
        }else assert(!vinet_manager_touch_scroll_step(&m,220,150));
        free(saved);
        for(unsigned row=0;row<VM_MENU_BACK;row++){
            m.menu_scroll=0;
            if(vinet_menu_row_top(&m,row)+VM_MENU_HEIGHT>=VM_MENU_VIEW_BOTTOM)m.menu_scroll=(unsigned)max;
#ifdef VINET_UI_0623_RELEASE
            int tx=vinet_menu_card_x(row)+20;
#else
            int tx=220;
#endif
            int top=vinet_menu_row_top(&m,row)-vinet_menu_scroll_offset(&m);
            assert(vinet_manager_touch(&m,&p,tx,top+10,0,0)==VM_OK&&m.focus==row);
            assert(vinet_manager_touch(&m,&p,tx,top+VM_MENU_HEIGHT-1,0,0)==VM_OK&&m.focus==row);
            assert(vinet_manager_touch(&m,&p,tx,top+VM_MENU_HEIGHT,0,0)==VM_TOUCH_NONE);
            if(vinet_menu_hint_gap(&m,row))assert(vinet_manager_touch(&m,&p,tx,top+VM_MENU_HEIGHT+5,0,0)==VM_TOUCH_NONE);
        }
        m.menu_scroll=0;
#else
        int top=VM_MENU_Y,tx=220;
        for(unsigned row=0;row<VM_MENU_BACK;row++){
            if(row==VM_MENU_LOG)top+=12;
            assert(vinet_manager_touch(&m,&p,tx,top+10,0,0)==VM_OK&&m.focus==row);
#ifdef VINET_UI_0617_RELEASE
            assert(vinet_manager_touch(&m,&p,tx,top+VM_MENU_HEIGHT-1,0,0)==VM_OK&&m.focus==row);
            assert(vinet_manager_touch(&m,&p,tx,top+VM_MENU_HEIGHT,0,0)==VM_TOUCH_NONE);
#endif
            /* Hints are not clickable. */
            if(vinet_menu_hint_gap(&m,row))assert(vinet_manager_touch(&m,&p,tx,top+VM_MENU_STEP+5,0,0)==VM_TOUCH_NONE);
            top+=VM_MENU_STEP+vinet_menu_hint_gap(&m,row);
        }
        assert(top+20<459);
#endif
#ifdef VINET_UI_0617_RELEASE
        m.buffer_effective=1024; /* pending downgrade must still render and fit */
        diagnostic_draw_system(a+1,1024,true,VINET_AUDIO_STOPPED,1);
        assert(a[0]==0xdeadbeef&&a[n+1]==0xdeadbeef);
#endif
    }
#ifdef VINET_UI_0617_RELEASE
    puts("PASS: four sizes, bidirectional restart-latched high buffer, 3/5/10 interval, enlarged rows, both languages/themes, touch coordinates.");
#else
    puts("PASS: 0615 five sizes, pending restart/in-session decrease, 3/5/10 interval, bilingual hint layout and touch coordinates.");
#endif
#endif
    free(a);puts("PASS: dark/light management, editor, delete, results, all five keyboard pages, long fields, 1024 pitch/frame guards.");
}
