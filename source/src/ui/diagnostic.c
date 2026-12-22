#include <string.h>
#if defined(VINET_UI_065_RELEASE) && defined(__ARM_NEON)
#include <arm_neon.h>
#endif
#include "diagnostic.h"
#include <stddef.h>
#include <stdio.h>
#ifdef VINET_HOST_HELP_LAYOUT
#include <assert.h>
#endif
#include "utf8.h"
#if defined(VINET_RELEASE_100)
#define VINET_UI_VERSION "1.0.0"
#elif defined(VINET_UI_0623_RELEASE)
#define VINET_UI_VERSION "0.6.23"
#elif defined(VINET_UI_0622_RELEASE)
#define VINET_UI_VERSION "0.6.22"
#elif defined(VINET_UI_0621_RELEASE)
#define VINET_UI_VERSION "0.6.21"
#elif defined(VINET_UI_0620_RELEASE)
#define VINET_UI_VERSION "0.6.20"
#elif defined(VINET_UI_0619_RELEASE)
#define VINET_UI_VERSION "0.6.19"
#elif defined(VINET_UI_0618_RELEASE)
#define VINET_UI_VERSION "0.6.18"
#elif defined(VINET_UI_0617_RELEASE)
#define VINET_UI_VERSION "0.6.17"
#elif defined(VINET_MEM5_EXPERIMENT)
#define VINET_UI_VERSION "0.6.16"
#elif defined(VINET_UI_0612_RELEASE)
#define VINET_UI_VERSION "0.6.15"
#elif defined(VINET_UI_0611_RELEASE)
#define VINET_UI_VERSION "0.6.11"
#elif defined(VINET_UI_0610_RELEASE)
#define VINET_UI_VERSION "0.6.10"
#elif defined(VINET_UI_069_RELEASE)
#define VINET_UI_VERSION "0.6.9"
#elif defined(VINET_UI_068_RELEASE)
#define VINET_UI_VERSION "0.6.8"
#elif defined(VINET_UI_067_RELEASE)
#define VINET_UI_VERSION "0.6.7"
#elif defined(VINET_UI_066_RELEASE)
#define VINET_UI_VERSION "0.6.6"
#elif defined(VINET_UI_065_RELEASE)
#define VINET_UI_VERSION "0.6.5"
#elif defined(VINET_UI_064_RELEASE)
#define VINET_UI_VERSION "0.6.4"
#elif defined(VINET_UI_063_RELEASE)
#define VINET_UI_VERSION "0.6.3"
#elif defined(VINET_UI_062_RELEASE)
#define VINET_UI_VERSION "0.6.2"
#elif defined(VINET_UI_061_RELEASE)
#define VINET_UI_VERSION "0.6.1"
#elif defined(VINET_UI_060_RELEASE)
#define VINET_UI_VERSION "0.6.0"
#elif defined(VINET_TLS_RECOVERY_RELEASE)
#define VINET_UI_VERSION "0.5.2"
#elif defined(VINET_IME_LIVE_RELEASE)
#define VINET_UI_VERSION "0.5.1"
#else
#define VINET_UI_VERSION "0.5.0"
#endif
#ifdef VINET_RELEASE_100
#define VINET_UI_VERSION_DISPLAY VINET_UI_VERSION
#else
#define VINET_UI_VERSION_DISPLAY VINET_UI_VERSION " beta"
#endif
#ifdef VINET_BG_CLIENT
#include "bg_probe_protocol.h"
#define VINET_STR_INNER(x) #x
#define VINET_STR(x) VINET_STR_INNER(x)
#endif

/* Original small 5x7 glyphs used only for the ASCII diagnostic screen.
   No third-party font or graphics library is required. */
#ifndef VINET_UI_060_RELEASE
typedef struct { uint32_t c; uint8_t row[7]; } Glyph;
static const Glyph glyphs[] = {
 {'A',{14,17,17,31,17,17,17}}, {'B',{30,17,17,30,17,17,30}},
 {'C',{14,17,16,16,16,17,14}}, {'D',{30,17,17,17,17,17,30}},
 {'E',{31,16,16,30,16,16,31}}, {'F',{31,16,16,30,16,16,16}},
 {'G',{14,17,16,23,17,17,15}}, {'H',{17,17,17,31,17,17,17}},
 {'I',{31,4,4,4,4,4,31}}, {'J',{7,2,2,2,18,18,12}},
 {'K',{17,18,20,24,20,18,17}}, {'L',{16,16,16,16,16,16,31}},
 {'M',{17,27,21,21,17,17,17}}, {'N',{17,25,21,19,17,17,17}},
 {'O',{14,17,17,17,17,17,14}}, {'P',{30,17,17,30,16,16,16}},
 {'Q',{14,17,17,17,21,18,13}}, {'R',{30,17,17,30,20,18,17}},
 {'S',{15,16,16,14,1,1,30}}, {'T',{31,4,4,4,4,4,4}},
 {'U',{17,17,17,17,17,17,14}}, {'V',{17,17,17,17,17,10,4}},
 {'W',{17,17,17,21,21,21,10}}, {'X',{17,17,10,4,10,17,17}},
 {'Y',{17,17,10,4,4,4,4}}, {'Z',{31,1,2,4,8,16,31}},
 {'0',{14,17,19,21,25,17,14}}, {'1',{4,12,4,4,4,4,14}},
 {'2',{14,17,1,2,4,8,31}}, {'3',{30,1,1,14,1,1,30}},
 {'4',{2,6,10,18,31,2,2}}, {'5',{31,16,16,30,1,1,30}},
 {'6',{14,16,16,30,17,17,14}}, {'7',{31,1,2,4,8,8,8}},
 {'8',{14,17,17,14,17,17,14}}, {'9',{14,17,17,15,1,1,14}},
 {'-',{0,0,0,31,0,0,0}}, {'.',{0,0,0,0,0,12,12}},
 {':',{0,12,12,0,12,12,0}}, {'/',{1,1,2,4,8,16,16}},
 {'?',{14,17,1,2,4,0,4}}, {'+',{0,4,4,31,4,4,0}},
 {'~',{0,0,0,10,21,0,0}}, {'&',{12,18,20,8,21,18,13}},
 {'\'',{4,4,8,0,0,0,0}}, {'"',{10,10,0,0,0,0,0}},
 {'(',{2,4,8,8,8,4,2}}, {')',{8,4,2,2,2,4,8}},
 {'!',{4,4,4,4,4,0,4}}, {',',{0,0,0,0,0,4,8}},
 {'_', {0,0,0,0,0,0,31}},
 /* Original compact Cyrillic diagnostic glyphs. Latin-shaped letters
    are mapped to their equivalent shapes below. */
 {0x411,{31,16,16,30,17,17,30}}, /* Б */
 {0x413,{31,16,16,16,16,16,16}}, /* Г */
 {0x414,{6,10,10,10,10,31,17}}, /* Д */
 {0x401,{10,0,31,16,30,16,31}}, /* Ё */
 {0x416,{21,21,14,4,14,21,21}}, /* Ж */
 {0x417,{14,17,1,6,1,17,14}}, /* З */
 {0x418,{17,19,21,21,25,17,17}}, /* И */
 {0x419,{10,4,17,19,21,25,17}}, /* Й */
 {0x41b,{7,9,9,9,9,17,17}}, /* Л */
 {0x41f,{31,17,17,17,17,17,17}}, /* П */
 {0x424,{4,14,21,21,21,14,4}}, /* Ф */
 {0x426,{18,18,18,18,18,31,1}}, /* Ц */
 {0x427,{17,17,17,15,1,1,1}}, /* Ч */
 {0x428,{21,21,21,21,21,21,31}}, /* Ш */
 {0x429,{21,21,21,21,21,31,1}}, /* Щ */
 {0x42a,{24,8,8,14,9,9,14}}, /* Ъ */
 {0x42b,{17,17,17,29,21,21,29}}, /* Ы */
 {0x42c,{16,16,16,30,17,17,30}}, /* Ь */
 {0x42d,{14,17,1,7,1,17,14}}, /* Э */
 {0x42e,{18,21,21,29,21,21,18}}, /* Ю */
 {0x42f,{15,17,17,15,5,9,17}}, /* Я */
 {'a',{0,0,14,1,15,17,15}}, {'b',{16,16,30,17,17,17,30}},
 {'c',{0,0,14,16,16,17,14}}, {'d',{1,1,15,17,17,17,15}},
 {'e',{0,0,14,17,31,16,14}}, {'f',{6,9,8,28,8,8,8}},
 {'g',{0,0,15,17,15,1,14}}, {'h',{16,16,30,17,17,17,17}},
 {'i',{4,0,12,4,4,4,14}}, {'j',{2,0,6,2,2,18,12}},
 {'k',{16,16,18,20,24,20,18}}, {'l',{12,4,4,4,4,4,14}},
 {'m',{0,0,26,21,21,21,21}}, {'n',{0,0,30,17,17,17,17}},
 {'o',{0,0,14,17,17,17,14}}, {'p',{0,0,30,17,30,16,16}},
 {'q',{0,0,15,17,15,1,1}}, {'r',{0,0,22,25,16,16,16}},
 {'s',{0,0,15,16,14,1,30}}, {'t',{8,8,28,8,8,9,6}},
 {'u',{0,0,17,17,17,19,13}}, {'v',{0,0,17,17,17,10,4}},
 {'w',{0,0,17,17,21,21,10}}, {'x',{0,0,17,10,4,10,17}},
 {'y',{0,0,17,17,15,1,14}}, {'z',{0,0,31,2,4,8,31}},
 {'=',{0,0,31,0,31,0,0}}, {'%',{17,2,4,8,17,0,0}}, {'#',{10,10,31,10,31,10,10}},
 {'[',{14,8,8,8,8,8,14}}, {']',{14,2,2,2,2,2,14}},
 {';',{0,4,4,0,4,4,8}}, {'$',{4,15,20,14,5,30,4}}, {'*',{0,21,14,31,14,21,0}},
 {' ',{0,0,0,0,0,0,0}}
};

#endif
static uint32_t rgb(uint32_t hex)
{
    return 0xff000000u | ((hex & 0xffu) << 16) |
           (hex & 0x00ff00u) | ((hex >> 16) & 0xffu);
}
/* Renderer is single-owner. Help sets a temporary vertical clip for only
   the newly exposed strip of its private staging image. */
static int draw_top=0,draw_bottom=VINET_HEIGHT;
static void rect(uint32_t *p, unsigned pitch, int x, int y, int w, int h, uint32_t color)
{
    int left=x<0?0:x,right=x+w>VINET_WIDTH?VINET_WIDTH:x+w;
    int top=y<draw_top?draw_top:y,bottom=y+h>draw_bottom?draw_bottom:y+h;
    if(left>=right||top>=bottom)return;
    for(int yy=top;yy<bottom;yy++){
        uint32_t *row=p+(size_t)yy*pitch+left;
        int xx=left;
#if defined(VINET_UI_068_RELEASE) && defined(__ARM_NEON)
        if(right-left>=32){
            const uint32x4_t v=vdupq_n_u32(color);
            for(;xx+16<=right;xx+=16,row+=16){
                vst1q_u32(row,v);vst1q_u32(row+4,v);
                vst1q_u32(row+8,v);vst1q_u32(row+12,v);
            }
        }
#endif
        for(;xx<right;xx++)*row++=color;
    }
}
#ifndef VINET_UI_060_RELEASE
static uint32_t glyph_code(uint32_t ch) {

    if(ch>=0x430&&ch<=0x44f)ch-=32;
    if(ch==0x451)ch=0x401;
    switch(ch){
        case 0x410:return 'A';case 0x412:return 'B';case 0x415:return 'E';
        case 0x41a:return 'K';case 0x41c:return 'M';case 0x41d:return 'H';
        case 0x41e:return 'O';case 0x420:return 'P';case 0x421:return 'C';
        case 0x422:return 'T';case 0x423:return 'Y';case 0x425:return 'X';
        case 0x2013:case 0x2014:return '-';
        case 0x2019:return '\'';
        default:return ch;
    }
}
static const Glyph *find_glyph(uint32_t cp){
    const Glyph *fallback=NULL;
    for(size_t i=0;i<sizeof(glyphs)/sizeof(glyphs[0]);i++){
        if(glyphs[i].c==cp)return &glyphs[i];
        if(glyphs[i].c=='?')fallback=&glyphs[i];
    }
    return fallback;
}
static void text(uint32_t *p, unsigned pitch, int x, int y, const char *s, int scale, uint32_t color)
{
    size_t left=strlen(s);
    while(left&&x<VINET_WIDTH) {
        uint32_t cp;size_t k=vinet_utf8_next((const uint8_t *)s,left,&cp);
        const Glyph *g=find_glyph(glyph_code(cp));
        if(g)for(int r=0;r<7;r++)for(int c=0;c<5;c++)
            if(g->row[r]&(1u<<(4-c)))rect(p,pitch,x+c*scale,y+r*scale,scale,scale,color);
        s+=k;left-=k;x+=6*scale;
    }
}
#else
#include "font_atlas.h"
static const UiFont *font_for(int scale){return &ui_fonts[scale<=2?0:scale>=5?3:scale-2];}
static const UiGlyph *ui_glyph(const UiFont *f,uint32_t cp){
    /* Liberation Sans lacks U+2011; it has the same visible shape as a hyphen. */
    if(cp==0x2011)cp='-';
    unsigned lo=0,hi=f->count;
    while(lo<hi){unsigned mid=(lo+hi)/2;if(f->glyph[mid].code<cp)lo=mid+1;else hi=mid;}
    if(lo<f->count&&f->glyph[lo].code==cp)return f->glyph+lo;
    return f->glyph+('?' - 32);
}
static unsigned font_width(const UiFont *f,const char *s){unsigned w=0;size_t l=strlen(s);
    while(l){uint32_t cp;size_t k=vinet_utf8_next((const uint8_t*)s,l,&cp);w+=ui_glyph(f,cp)->advance;s+=k;l-=k;}return w;
}
static unsigned text_width(const char *s,int scale){return font_width(font_for(scale),s);}
static void text_font_clip(uint32_t *p,unsigned pitch,int x,int y,const char *s,const UiFont *f,uint32_t color,int clip_left,int clip_right){
    /* The generated atlas has a fixed line height per font. */
    if(y>=draw_bottom||draw_top>=draw_bottom||y+(int)f->glyph[0].height<=draw_top)return;
    size_t left=strlen(s);
    while(left&&x<clip_right){
        uint32_t cp;size_t k=vinet_utf8_next((const uint8_t*)s,left,&cp);
        const UiGlyph *g=ui_glyph(f,cp);
        int row0=y<draw_top?draw_top-y:0,row1=y+(int)g->height>draw_bottom?draw_bottom-y:(int)g->height;
        int col0=x<clip_left?clip_left-x:0,col1=x+(int)g->width>clip_right?clip_right-x:(int)g->width;
        if(row0<row1&&col0<col1)for(int r=row0;r<row1;r++){
            uint32_t *dst=p+(size_t)(y+r)*pitch+(x+col0);
            unsigned i=(unsigned)r*g->width+(unsigned)col0;
            for(int c=col0;c<col1;c++,i++,dst++){
                unsigned alpha=(f->pixels[g->offset+i/4]>>(2*(i%4)))&3;
                if(!alpha)continue;
                if(alpha==3)*dst=color;
                else {
                    unsigned prior=*dst,out=0xff000000u;
                    for(unsigned shift=0;shift<24;shift+=8)
                        out|=((((prior>>shift)&255u)*(3-alpha)+((color>>shift)&255u)*alpha+1)/3)<<shift;
                    *dst=out;
                }
            }
        }
        x+=g->advance;s+=k;left-=k;
    }
}
static void text_font(uint32_t *p,unsigned pitch,int x,int y,const char *s,const UiFont *f,uint32_t color){text_font_clip(p,pitch,x,y,s,f,color,0,VINET_WIDTH);}
static void text(uint32_t *p,unsigned pitch,int x,int y,const char *s,int scale,uint32_t color){text_font(p,pitch,x,y,s,font_for(scale),color);}
#ifdef VINET_UI_061_RELEASE
static const UiFont *bold_font(int scale){return &ui_fonts[scale<=2?4:5];}
_Static_assert(sizeof(ui_fonts)/sizeof(ui_fonts[0])>=7,"20px group font present");
static const UiFont *group_font(void){return &ui_fonts[6];}
static void bold_text(uint32_t *p,unsigned pitch,int x,int y,const char *s,int scale,uint32_t c){text_font(p,pitch,x,y,s,bold_font(scale),c);}
static void clipped(char *out,size_t cap,const char *name,const UiFont *f,unsigned maxw){
    if(!cap)return;
    size_t len=strlen(name),i=0,n=0;unsigned pixels=0;
    bool truncate=font_width(f,name)>maxw||len>=cap;
    unsigned dots=font_width(f,"...");if(truncate&&maxw>=dots)maxw-=dots;
    while(i<len){uint32_t cp;size_t k=vinet_utf8_next((const uint8_t*)name+i,len-i,&cp);unsigned w=ui_glyph(f,cp)->advance;
        if(k>cap-1-n||pixels+w>maxw||(truncate&&cap-1-n-k<3))break;
        memcpy(out+n,name+i,k);i+=k;n+=k;pixels+=w;
    }
    if(i<len&&cap-1-n>=3){memcpy(out+n,"...",3);n+=3;}out[n]=0;
}
static void fit_text(uint32_t *p,unsigned pitch,int x,int y,const char *s,const UiFont *f,unsigned maxw,uint32_t c){
    char label[VINET_TITLE_CAP];clipped(label,sizeof(label),s,f,maxw);text_font(p,pitch,x,y,label,f,c);
}
#endif
#endif
void diagnostic_draw(uint32_t *p, bool startup_log_ok)
{
    if (!p) return;
    const uint32_t bg=rgb(0x101720), panel=rgb(0x192430), fg=rgb(0xedf2f8),
                   sub=rgb(0x91a3b6), green=rgb(0x69d4aa), warn=rgb(0xe4b54e);
    rect(p,VINET_PITCH,0,0,VINET_WIDTH,VINET_HEIGHT,bg);
    rect(p,VINET_PITCH,44,46,8,42,green);
    text(p,VINET_PITCH,70,50,"VI-NET RADIO",5,fg);
    text(p,VINET_PITCH,70,116,"0.1.0  /  DIAGNOSTIC",3,sub);
    rect(p,VINET_PITCH,44,166,872,210,panel);
    text(p,VINET_PITCH,72,191,"DISPLAY TEST",4,fg);
    text(p,VINET_PITCH,72,252,startup_log_ok ? "START LOG: OK" : "START LOG: ERROR",3,
         startup_log_ok ? green : warn);
    text(p,VINET_PITCH,72,312,"NORMAL MODE / NO AUDIO OR NETWORK",3,sub);
    rect(p,VINET_PITCH,44,432,872,1,rgb(0x344150));
    text(p,VINET_PITCH,70,462,"X: EXIT",4,fg);
}

#ifdef VINET_BG_CLIENT
static const VinetPlaylist *view_list;
static int view_active=-1;
static VinetListLoad view_load;
void diagnostic_playlist_view(const VinetPlaylist *p,int active,VinetListLoad load){
    view_list=p;view_active=active;view_load=load;
}
static VinetStreamInfo view_info;
#ifdef VINET_MANAGER_UI
static const VinetManager *view_manager;
static const VinetSettings *view_settings;
static const char *view_active_label;
void diagnostic_active_label(const char *label){view_active_label=label;}
void diagnostic_manager_view(const VinetManager *m,const VinetSettings *s){view_manager=m;view_settings=s;}
static VinetUiStatus view_system={.battery=-1};
bool diagnostic_system_view(const VinetUiStatus *v){
    if(!v)return false;
    bool changed=view_system.battery!=v->battery||view_system.charging!=v->charging||view_system.network!=v->network||
        (view_manager&&view_manager->mode==VM_STATS&&(view_system.seconds!=v->seconds||view_system.traffic!=v->traffic||
        view_system.ui_memory!=v->ui_memory||view_system.memory_known!=v->memory_known));
#ifdef VINET_UI_0623_RELEASE
    if(view_settings&&view_settings->show_clock)
        changed|=view_system.clock_known!=v->clock_known||(v->clock_known&&view_system.clock_minute!=v->clock_minute);
#endif
    view_system=*v;return changed;
}
static bool light_theme(void){return view_settings&&view_settings->light;}
static unsigned ui_lang(void){return view_settings?view_settings->language:VLANG_EN;}
#define L(en,ru) vinet_tr(ui_lang(),en,ru)
#else
#define L(en,ru) (en)
#endif
bool diagnostic_stream_view(const VinetStreamInfo *info){
    VinetStreamInfo clean={0};
    if(vinet_stream_info_valid(info))clean=*info;
    if(!memcmp(&view_info,&clean,sizeof(clean)))return false;
    view_info=clean;return true;
}
/* Clip by glyph count, preserving UTF-8 boundaries. Unknown glyphs receive
   the '?' bitmap at draw time. Diagnostic only: marquee belongs to final UI. */
static void display_name(char *out,size_t cap,unsigned width,const char *name){
    if(!cap)return;
#ifdef VINET_UI_060_RELEASE
    size_t len=strlen(name),i=0,n=0;unsigned pixels=0,limit=width*12;
    bool truncated=text_width(name,2)>limit||len>=cap;
    if(truncated&&limit>=text_width("...",2))limit-=text_width("...",2);
    while(i<len){uint32_t cp;size_t k=vinet_utf8_next((const uint8_t*)name+i,len-i,&cp);unsigned w=ui_glyph(font_for(2),cp)->advance;
        if(k>cap-1-n||pixels+w>limit||(truncated&&cap-1-n-k<3))break;
        memcpy(out+n,name+i,k);i+=k;n+=k;pixels+=w;
    }
    if(i<len&&cap-1-n>=3){memcpy(out+n,"...",3);n+=3;}out[n]=0;
#else
    size_t len=strlen(name),i=0,n=0;unsigned cells=0;
    while(i<len&&cells<width){uint32_t cp;i+=vinet_utf8_next((const uint8_t *)name+i,len-i,&cp);cells++;}
    bool truncated=i<len;
    unsigned limit=truncated&&width>=3?width-3:width;
    i=0;cells=0;
    while(i<len&&cells<limit){
        uint32_t cp;size_t k=vinet_utf8_next((const uint8_t *)name+i,len-i,&cp);
        if(k>cap-1-n)break;
        memcpy(out+n,name+i,k);i+=k;n+=k;cells++;
    }
    if(i<len&&truncated&&width>=3&&cap-1-n>=3){memcpy(out+n,"...",3);n+=3;}
    out[n]=0;
#endif
}
#ifdef VINET_MANAGER_UI
#ifdef VINET_UI_060_RELEASE
#ifdef VINET_UI_061_RELEASE
static void stroke(uint32_t *p,unsigned pitch,int x,int y,int x2,int y2,int t,uint32_t c){
    int dx=x2-x,dy=y2-y,n=dx<0?-dx:dx,m=dy<0?-dy:dy;if(m>n)n=m;
    if(!n){rect(p,pitch,x,y,t,t,c);return;}
    for(int k=0;k<=n;k++)rect(p,pitch,x+dx*k/n,y+dy*k/n,t,t,c);
}
static void rounded(uint32_t *p,unsigned pitch,int x,int y,int w,int h,uint32_t c){
    rect(p,pitch,x+3,y,w-6,h,c);rect(p,pitch,x,y+3,w,h-6,c);
    rect(p,pitch,x+1,y+1,w-2,2,c);rect(p,pitch,x+1,y+h-3,w-2,2,c);
}
static void framed(uint32_t *p,unsigned pitch,int x,int y,int w,int h,uint32_t fill,uint32_t outline){
    rounded(p,pitch,x,y,w,h,outline);rounded(p,pitch,x+1,y+1,w-2,h-2,fill);
}
static void circle_ring(uint32_t *p,unsigned pitch,int cx,int cy,int r,int t,uint32_t c){
    int outer=r*r,inner=(r-t)*(r-t);
    for(int y=-r;y<=r;y++)for(int x=-r;x<=r;x++){int d=x*x+y*y;if(d<=outer&&d>=inner)rect(p,pitch,cx+x,cy+y,1,1,c);}
}
static void dot(uint32_t *p,unsigned pitch,int cx,int cy,int r,uint32_t c){
    for(int y=-r;y<=r;y++)for(int x=-r;x<=r;x++)if(x*x+y*y<=r*r)rect(p,pitch,cx+x,cy+y,1,1,c);
}
static void tiny_3g(uint32_t *p,unsigned pitch,int x,int y,uint32_t c){
    static const unsigned three[7]={14,17,1,6,1,17,14},g[7]={14,17,16,23,17,17,14};
    for(unsigned yy=0;yy<7;yy++)for(unsigned xx=0;xx<5;xx++){
        if(three[yy]&(16u>>xx))rect(p,pitch,x+(int)xx,y+(int)yy,1,1,c);
        if(g[yy]&(16u>>xx))rect(p,pitch,x+6+(int)xx,y+(int)yy,1,1,c);
    }
}
#include "status_icons.h"
static void glyph_icon(uint32_t *p,unsigned pitch,int x,int y,const uint8_t *pixels,uint32_t fg){
    for(int dy=0;dy<VINET_ICON_SIZE;dy++)for(int dx=0;dx<VINET_ICON_SIZE;dx++){
        unsigned pos=(unsigned)(dy*VINET_ICON_SIZE+dx);
        unsigned alpha=(pixels[pos/4]>>(2*(pos%4)))&3;
        int px=x+dx,py=y+dy;
        if(!alpha||px<0||px>=VINET_WIDTH||py<0||py>=VINET_HEIGHT)continue;
        uint32_t *dst=p+(size_t)py*pitch+px;
        if(alpha==3)*dst=fg;
        else {
            unsigned prior=*dst,out=0xff000000u;
            for(unsigned shift=0;shift<24;shift+=8)
                out|=((((prior>>shift)&255u)*(3-alpha)+((fg>>shift)&255u)*alpha+1)/3)<<shift;
            *dst=out;
        }
    }
}
static void network_icon(uint32_t *p,unsigned pitch,int x,int y,uint32_t fg,uint32_t bg){
    unsigned net=view_system.network;
    if(net==VNET_WIFI){
        /* True visual center y≈34, matching the battery and cellular slot. */
        glyph_icon(p,pitch,x-15,y-24,vinet_icon_wifi,fg);
    }else if(net==VNET_MOBILE){
        tiny_3g(p,pitch,x-13,y-22,fg);
        for(int i=0;i<4;i++)rect(p,pitch,x-13+i*7,y-(5+i*4),4,5+i*4,fg);
    }else {
        int cy=y-8,r=11;
        circle_ring(p,pitch,x,cy,r,1,fg);
        for(int dy=-9;dy<=9;dy++)for(int dx=-6;dx<=6;dx++){
            int d=dx*dx*81+dy*dy*25;
            if(d>=1960&&d<=2400)rect(p,pitch,x+dx,cy+dy,1,1,fg);
        }
        rect(p,pitch,x-10,cy,21,1,fg);
        if(net==VNET_OFF){
            rect(p,pitch,x+2,cy+1,12,12,bg);
            stroke(p,pitch,x+3,cy+2,x+11,cy+10,2,fg);
            stroke(p,pitch,x+11,cy+2,x+3,cy+10,2,fg);
        }else if(net==VNET_UNKNOWN||net==VNET_CONNECTING){
            rect(p,pitch,x+4,cy+1,10,12,bg);
            /* Unknown/pending is not presented as disconnected. */
            if(net==VNET_UNKNOWN){
                stroke(p,pitch,x+5,cy+3,x+11,cy+3,1,fg);
                stroke(p,pitch,x+11,cy+3,x+11,cy+6,1,fg);
                stroke(p,pitch,x+11,cy+6,x+8,cy+8,1,fg);
                rect(p,pitch,x+8,cy+11,1,1,fg);
            }else {rect(p,pitch,x+4,cy+9,2,2,fg);rect(p,pitch,x+8,cy+9,2,2,fg);rect(p,pitch,x+12,cy+9,2,2,fg);}
        }
    }
}
static void battery_icon(uint32_t *p,unsigned pitch,uint32_t fg,uint32_t bg){
    int x=850,y=26,w=35,h=17,level=view_system.battery;
    rect(p,pitch,x+1,y,w-2,1,fg);rect(p,pitch,x+1,y+h-1,w-2,1,fg);
    rect(p,pitch,x,y+1,1,h-2,fg);rect(p,pitch,x+w-1,y+1,1,h-2,fg);rect(p,pitch,x+w+2,y+5,3,7,fg);
    unsigned fill=level<=0?0:level>=76?31:level>=46?23:level>=27?15:7;
    if(fill)rect(p,pitch,x+2,y+2,fill,h-4,fg);
    if(view_system.charging){
        rect(p,pitch,x+12,y+1,11,h-2,bg);
        stroke(p,pitch,x+19,y+2,x+14,y+8,2,fg);
        stroke(p,pitch,x+14,y+8,x+20,y+8,2,fg);
        stroke(p,pitch,x+20,y+8,x+15,y+14,2,fg);
    }
    char b[12];if(level>=0&&level<=100)snprintf(b,sizeof(b),"%d%%",level);else strcpy(b,"--%");
    text(p,pitch,942-(int)text_width(b,2),23,b,2,fg);
}
static void tool_icon(uint32_t *p,unsigned pitch,int x,int y,unsigned icon,bool focus,uint32_t fg){
    uint32_t panel=rgb(focus?0x365a76:0x253544);
    framed(p,pitch,x,y,49,45,panel,rgb(focus?0x9cbde0:0x314352));
    int cx=x+24,cy=y+22;
    if(icon==VM_FOCUS_SETTINGS){
        glyph_icon(p,pitch,cx-15,cy-15,vinet_icon_gear,fg);
    }else if(icon==VM_FOCUS_SEARCH){
        circle_ring(p,pitch,cx-3,cy-3,9,2,fg);
        stroke(p,pitch,cx+4,cy+4,cx+12,cy+12,3,fg);
    }else{
        circle_ring(p,pitch,cx,cy,13,2,fg);
        if(icon==VM_FOCUS_HELP)bold_text(p,pitch,cx-(int)font_width(bold_font(3),"?")/2,cy-14,"?",3,fg);
        else {rect(p,pitch,cx-1,cy-7,3,3,fg);rect(p,pitch,cx-1,cy-1,3,10,fg);}
    }
}
static void header(uint32_t *p,unsigned pitch,const char *title,int scale){
    uint32_t white=rgb(0xf5f7fa),bar=rgb(0x121b25);
    bool main=view_manager&&view_manager->mode==VM_MAIN;
    rect(p,pitch,0,0,960,70,bar);
    if(main){
        for(unsigned i=0;i<4;i++)tool_icon(p,pitch,18+57*(int)i,12,VM_FOCUS_SETTINGS+i,view_manager->main_focus==VM_FOCUS_SETTINGS+i,white);
        int tw=font_width(bold_font(3),"VI-NET RADIO"); int tx=480-tw/2; bold_text(p,pitch,tx,19,"VI-NET RADIO",3,white); text(p,pitch,tx+tw+8,25,VINET_UI_VERSION_DISPLAY,2,rgb(0x91a3b6));
    }else text(p,pitch,38,16,title,scale,white);
#ifdef VINET_UI_0623_RELEASE
    if(view_settings&&view_settings->show_clock){
        network_icon(p,pitch,744,42,white,bar);
        char clock[8]="--:--";
        if(view_system.clock_known&&view_system.clock_minute<1440){
            unsigned h=view_system.clock_minute/60,m=view_system.clock_minute%60;
            clock[0]=(char)('0'+h/10);clock[1]=(char)('0'+h%10);
            clock[3]=(char)('0'+m/10);clock[4]=(char)('0'+m%10);
        }
        text(p,pitch,834-(int)text_width(clock,2),23,clock,2,white);
    }else
#endif
    network_icon(p,pitch,815,42,white,bar);
    battery_icon(p,pitch,white,bar);
    rect(p,pitch,18,70,925,1,rgb(0x374652));
}
#else
static void line_segment(uint32_t *p,unsigned pitch,int x,int y,int x2,int y2,uint32_t c){
    int dx=x2-x,dy=y2-y,n=dx<0?-dx:dx,m=dy<0?-dy:dy;if(m>n)n=m;
    if(!n){rect(p,pitch,x,y,2,2,c);return;}
    for(int k=0;k<=n;k++)rect(p,pitch,x+dx*k/n,y+dy*k/n,2,2,c);
}
static void header(uint32_t *p,unsigned pitch,const char *title,int scale){
    uint32_t white=rgb(0xf5f7fa),dim=rgb(0xb8c2ce),bar=rgb(0x182531);
    rect(p,pitch,0,0,960,64,bar);
    text(p,pitch,20,16,title,scale,white);
    if(view_system.network==VNET_WIFI){
        /* Three nested arcs, drawn as short monochrome line segments. */
        int x=766,y=32;
        line_segment(p,pitch,x-14,y-7,x-7,y-12,white);line_segment(p,pitch,x-7,y-12,x+7,y-12,white);line_segment(p,pitch,x+7,y-12,x+14,y-7,white);
        line_segment(p,pitch,x-9,y-2,x-4,y-5,white);line_segment(p,pitch,x-4,y-5,x+4,y-5,white);line_segment(p,pitch,x+4,y-5,x+9,y-2,white);
        rect(p,pitch,x-2,y+3,5,5,white);
        text(p,pitch,787,22,"Wi-Fi",2,white);
    }else{
        for(int i=0;i<4;i++)rect(p,pitch,751+i*7,40-(i+1)*5,5,(i+1)*5,(view_system.network==VNET_ON||view_system.network==VNET_MOBILE)?white:dim);
        if(view_system.network!=VNET_ON&&view_system.network!=VNET_MOBILE)line_segment(p,pitch,750,19,780,41,white);
        text(p,pitch,787,22,view_system.network==VNET_MOBILE?"3G":view_system.network==VNET_ON?"NET":view_system.network==VNET_CONNECTING?"...":view_system.network==VNET_OFF?"OFF":"?",2,white);
    }
    rect(p,pitch,849,22,36,20,white);rect(p,pitch,852,25,30,14,bar);rect(p,pitch,885,28,4,8,white);
    int level=view_system.battery;
    if(level>=0){unsigned bars=level>=76?4:level>=46?3:level>=27?2:1;for(unsigned j=0;j<bars;j++)rect(p,pitch,854+j*7,27,6,10,white);}
    if(view_system.charging){rect(p,pitch,864,24,12,16,bar);line_segment(p,pitch,872,24,866,32,white);line_segment(p,pitch,866,32,872,32,white);line_segment(p,pitch,872,32,867,40,white);}
    char b[12];if(level>=0)snprintf(b,sizeof(b),"%d%%",level);else strcpy(b,"--%");
    text(p,pitch,898,22,b,2,white);
}
#endif
static void stat_row(uint32_t *p,unsigned pitch,int y,const char *label,const char *value,uint32_t fg,uint32_t muted){
    text(p,pitch,38,y+15,label,2,muted);text(p,pitch,540,y+11,value,3,fg);
}
static void draw_stats(uint32_t *p,unsigned pitch){
    bool light=light_theme();
    uint32_t bg=rgb(light?0xf0f3f6:0x101720),panel=rgb(light?0xffffff:0x192430),fg=rgb(light?0x202d3b:0xedf2f8),muted=rgb(light?0x687b8f:0x91a3b6);
    rect(p,pitch,0,0,VINET_WIDTH,VINET_HEIGHT,bg);header(p,pitch,L("Statistics","Статистика"),4);
    char v[80];unsigned long long secs=(unsigned long long)view_system.seconds;
    snprintf(v,sizeof(v),"%02llu:%02llu:%02llu",secs/3600,secs/60%60,secs%60);
    stat_row(p,pitch,80,L("Playback time (session)","Время воспроизведения (сеанс)"),v,fg,muted);
    snprintf(v,sizeof(v),"%llu.%02llu %s",(unsigned long long)(view_system.traffic/1000000),(unsigned long long)(view_system.traffic/10000%100),L("MB","МБ"));
    stat_row(p,pitch,134,L("Received stream data","Получено данных потока"),v,fg,muted);
    if(view_system.memory_known)snprintf(v,sizeof(v),"%u.%u %s",view_system.ui_memory/1048576,((view_system.ui_memory%1048576)*10)/1048576,L("MiB","МиБ"));else strcpy(v,"—");
    stat_row(p,pitch,188,L("UI memory (USER_RW budget)","Память UI (занято USER_RW)"),v,fg,muted);
    stat_row(p,pitch,242,L("Audio format","Аудиоформат"),view_info.codec==VINET_CODEC_MP3?"MP3":view_info.codec==VINET_CODEC_AAC?"AAC":"—",fg,muted);
    if(view_info.bitrate_kbps)snprintf(v,sizeof(v),"~%u %s",view_info.bitrate_kbps,L("kbps","кбит/с"));else strcpy(v,"—");
    stat_row(p,pitch,296,L("Bitrate","Битрейт"),v,fg,muted);
    if(view_info.sample_rate)snprintf(v,sizeof(v),"%u %s",view_info.sample_rate,L("Hz","Гц"));else strcpy(v,"—");
    stat_row(p,pitch,350,L("Sample rate","Частота дискретизации"),v,fg,muted);
    stat_row(p,pitch,404,L("Channels","Аудиоканалы"),view_info.channels==1?L("Mono","Моно"):view_info.channels==2?L("Stereo","Стерео"):"—",fg,muted);
    text(p,pitch,38,457,L("HTTP body, including ICY; excludes protocol overhead.","Данные HTTP, включая ICY; без служебного сетевого трафика."),2,muted);
#ifdef VINET_UI_061_RELEASE
    rect(p,pitch,38,484,884,1,muted);
    text(p,pitch,38,504,L("Triangle / O: Back     Square: Stop     SELECT: Settings","Треугольник / O: назад     Квадрат: стоп     SELECT: настройки"),2,fg);
    framed(p,pitch,750,495,172,40,panel,muted);
#ifdef VINET_RELEASE_100
    const char *back=L("Back","Назад");
    text(p,pitch,750+(172-(int)text_width(back,2))/2,
         495+(40-(int)font_for(2)->glyph[0].height)/2,back,2,fg);
#else
    text(p,pitch,800,505,L("Back","Назад"),2,fg);
#endif
#else
    text(p,pitch,38,505,L("Triangle / O: Back     Square: Stop     SELECT: Settings","Треугольник / O: назад     Квадрат: стоп     SELECT: настройки"),2,fg);
#endif
}
#endif
static void manager_row(uint32_t *p,unsigned pitch,int y,const char *label,bool focus,uint32_t fg,uint32_t panel,uint32_t selected){
    rect(p,pitch,38,y,884,40,focus?selected:panel);
    text(p,pitch,52,y+11,label,2,fg);
}
static const char *caret_layout(const char *s,unsigned index,unsigned *px){
 const char *v=s,*end=s;unsigned u=0,w=0;size_t left=strlen(s);
 while(left&&u<index){uint32_t cp;size_t k=vinet_utf8_next((const uint8_t*)end,left,&cp);u+=cp>0xffff?2:1;w+=ui_glyph(font_for(2),cp)->advance;end+=k;left-=k;}
 while(w>850&&v<end){uint32_t cp;size_t k=vinet_utf8_next((const uint8_t*)v,end-v,&cp);w-=ui_glyph(font_for(2),cp)->advance;v+=k;}*px=w;return v;
}
unsigned diagnostic_caret_hit(const char *s,unsigned index,int x){unsigned px,u=0;const char *v=caret_layout(s,index,&px);for(const char *p=s;p<v;){uint32_t cp;p+=vinet_utf8_next((const uint8_t*)p,v-p,&cp);u+=cp>0xffff?2:1;}int at=52;while(*v){uint32_t cp;size_t k=vinet_utf8_next((const uint8_t*)v,strlen(v),&cp);at+=ui_glyph(font_for(2),cp)->advance;if(x<at)return u;u+=cp>0xffff?2:1;v+=k;}return u;}
#ifdef VINET_UI_0623_RELEASE
/* Static settings cards: reuse the existing framebuffer and font atlas. */
static void modern_card(uint32_t *p,unsigned pitch,int x,int y,int w,int h,uint32_t c){
    static const unsigned inset[8]={5,3,2,1,1,0,0,0};
    rect(p,pitch,x,y+8,w,h-16,c);
    for(int j=0;j<8;j++){
        int i=(int)inset[j];
        rect(p,pitch,x+i,y+j,w-2*i,1,c);
        rect(p,pitch,x+i,y+h-1-j,w-2*i,1,c);
    }
}
static void modern_frame(uint32_t *p,unsigned pitch,int x,int y,int w,int h,uint32_t fill,uint32_t outline){
    modern_card(p,pitch,x,y,w,h,outline);
    modern_card(p,pitch,x+1,y+1,w-2,h-2,fill);
}
static void settings_hint(uint32_t *p,unsigned pitch,int x,int y,const char *label,uint32_t color){
#ifdef VINET_HOST_HELP_LAYOUT
    if(text_width(label,2)>VM_MENU_CARD_W-28){fprintf(stderr,"hint too wide: %u %s\n",text_width(label,2),label);}assert(text_width(label,2)<=VM_MENU_CARD_W-28);
#endif
    text_font_clip(p,pitch,x+14,y,label,font_for(2),color,x+14,x+VM_MENU_CARD_W-14);
}
static void settings_switch(uint32_t *p,unsigned pitch,int x,int y,bool enabled,uint32_t fg,uint32_t muted){
    const char *label=enabled?L("On","Вкл."):L("Off","Выкл.");
    text(p,pitch,x-12-(int)text_width(label,2),y-1,label,2,muted);
    uint32_t track=rgb(enabled?(light_theme()?0x397abb:0x5ca8ed):(light_theme()?0xc4d0dc:0x354858));
    dot(p,pitch,x+12,y+11,11,track);dot(p,pitch,x+38,y+11,11,track);rect(p,pitch,x+12,y,26,23,track);
    dot(p,pitch,x+(enabled?38:12),y+11,8,enabled?rgb(0xffffff):fg);
}
/* Static 72-byte, 2-bit coverage mask; no textures or allocations. */
static void settings_infinity(uint32_t *p,unsigned pitch,int cx,int cy,uint32_t fg){
    static const uint8_t mask[72]={
        0x00,0x00,0x00,0x00,0x00,0x00,0x80,0xbf,0x01,0x00,0xfe,0x02,
        0xe0,0xe6,0x0b,0xe0,0xab,0x0b,0xb0,0x00,0x2d,0xb8,0x00,0x1d,
        0x34,0x00,0xb4,0x1e,0x00,0x2c,0x38,0x00,0xd0,0x07,0x00,0x38,
        0x38,0x00,0xd0,0x07,0x00,0x38,0x38,0x00,0xb4,0x1e,0x00,0x28,
        0x74,0x00,0x3d,0x78,0x00,0x1d,0xe0,0x96,0x0b,0xe0,0x9b,0x0f,
        0x80,0xbf,0x01,0x40,0xfe,0x02,0x00,0x04,0x00,0x00,0x00,0x00
    };
    for(int y=0;y<12;y++)for(int x=0;x<24;x++){
        unsigned pos=(unsigned)(y*24+x),a=(mask[pos/4]>>(2*(pos%4)))&3;
        int px=cx-12+x,py=cy-6+y;
        if(!a||px<0||px>=VINET_WIDTH||py<draw_top||py>=draw_bottom)continue;
        uint32_t *dst=p+(size_t)py*pitch+px;
        if(a==3)*dst=fg;
        else {
            unsigned prior=*dst,out=0xff000000u;
            for(unsigned shift=0;shift<24;shift+=8)
                out|=((((prior>>shift)&255u)*(3-a)+((fg>>shift)&255u)*a+1)/3)<<shift;
            *dst=out;
        }
    }
}

/* Use the same chip rectangles for drawing and touch hit-testing. */
static int settings_options(uint32_t *p,unsigned pitch,unsigned row,int y,const char *const *items,unsigned count,unsigned selected,uint32_t fg,uint32_t chip){
    VinetMenuChoices geom=vinet_menu_choices(row,ui_lang());
    int left=geom.left,x=left;
    const unsigned char *widths=geom.widths;
#ifdef VINET_HOST_HELP_LAYOUT
    assert(geom.count==count);
    for(unsigned i=0;i<count;i++){
        int ww=!strcmp(items[i],"∞")?36:(int)text_width(items[i],2)+10;
        if(ww<26)ww=26;
        assert(ww==widths[i]);
    }
#endif
    for(unsigned i=0;i<count;i++){
        uint32_t fill=i==selected?rgb(light_theme()?0x397abb:0x326b9e):chip;
        uint32_t col=i==selected?rgb(0xffffff):fg;
        modern_card(p,pitch,x,y,widths[i],28,fill);
        if(!strcmp(items[i],"∞")){
            settings_infinity(p,pitch,x+widths[i]/2,y+14,col);
        }else text(p,pitch,x+(widths[i]-(int)text_width(items[i],2))/2,y+3,items[i],2,col);
        x+=widths[i]+3;
    }
    return left-8;
}
static void draw_settings_cards(uint32_t *p,unsigned pitch,const VinetManager *m,uint32_t fg,uint32_t muted,uint32_t panel,uint32_t warn){
    const UiFont *f=&ui_fonts[7];
    const VinetSettings *s=view_settings;
    unsigned kb=s?s->compressed_buffer_kib:256;int retry=s?s->reconnect_attempts:-1;
    const char *labels[VM_MENU_BACK]={
        [VM_MENU_STATIONS]=L("Manage stations","Управление станциями"),
        [VM_MENU_THEME]=L("Theme","Тема"),[VM_MENU_LANGUAGE]=L("Language","Язык"),
        [VM_MENU_TOUCH]=L("Touch control","Сенсорное управление"),
        [VM_MENU_CLOCK]=L("Show clock","Показывать часы"),
        [VM_MENU_BUFFER]=L("Buffer size","Размер буфера"),
        [VM_MENU_RECONNECT]=L("Reconnect attempts","Попытки переподключения"),
        [VM_MENU_INTERVAL]=L("Reconnect interval","Интервал переподключения"),
        [VM_MENU_QUICK]=L("Quick menu player","Плеер в быстром меню"),
        [VM_MENU_LOG]=L("Logging","Логирование")
    };
    uint32_t accent=rgb(light_theme()?0x417cb6:0x69b7f9),chip=rgb(light_theme()?0xe2eaf2:0x293848);
    int offset=vinet_menu_scroll_offset(m);draw_top=VM_MENU_Y;draw_bottom=VM_MENU_VIEW_BOTTOM;
    for(unsigned row=0;row<VM_MENU_BACK;row++){
        int x=vinet_menu_card_x(row),y=vinet_menu_row_top(m,row)-offset,w=VM_MENU_CARD_W,h=vinet_menu_card_height(m,row);
        bool active=m->focus==row&&m->menu_drop==VM_DROP_NONE;
        if(active)modern_frame(p,pitch,x,y,w,h,panel,accent);else modern_card(p,pitch,x,y,w,h,panel);
        int right=x+w-14,label_y=y+8;
        char value[64]={0};bool toggle=false,on=false;
        const char *choices[5]={0};unsigned count=0,selected=0;
        const UiFont *label_font=f;
        switch(row){
            case VM_MENU_STATIONS: strcpy(value,L("Open","Открыть"));break;
            case VM_MENU_THEME: choices[0]=L("Dark","Тёмная");choices[1]=L("Light","Светлая");count=2;selected=s&&s->light?1:0;break;
            case VM_MENU_LANGUAGE: choices[0]="English";choices[1]="Русский";count=2;selected=ui_lang()==VLANG_RU?1:0;break;
            case VM_MENU_TOUCH: toggle=true;on=s&&s->touch_enabled;break;
            case VM_MENU_CLOCK: toggle=true;on=s&&s->show_clock;break;
            case VM_MENU_BUFFER:
                choices[0]=L("128 KB","128 КБ");choices[1]=L("256 KB","256 КБ");choices[2]=L("512 KB","512 КБ");choices[3]=L("1 MB","1 МБ");
                count=4;selected=kb==128?0:kb==256?1:kb==512?2:3;label_font=font_for(2);label_y=y+10;break;
            case VM_MENU_RECONNECT:
                choices[0]="0";choices[1]="3";choices[2]="5";choices[3]="10";choices[4]="∞";
                count=5;selected=retry<0?4:retry==0?0:retry==3?1:retry==5?2:3;label_font=font_for(2);label_y=y+10;break;
            case VM_MENU_INTERVAL:
                choices[0]=L("3 s","3 с");choices[1]=L("5 s","5 с");choices[2]=L("10 s","10 с");
                count=3;selected=s&&s->reconnect_seconds==10?2:s&&s->reconnect_seconds==5?1:0;label_font=font_for(2);label_y=y+10;break;
            case VM_MENU_QUICK: toggle=true;on=s&&s->quick_control;break;
            case VM_MENU_LOG: toggle=true;on=m->log_requested;break;
        }
        int label_right=right;
        if(count){
            if(s)selected=vinet_menu_value_index(row,s);
            label_right=settings_options(p,pitch,row,y+6,choices,count,selected,fg,chip);
        }else if(toggle){
            int tx=right-50;settings_switch(p,pitch,tx,y+9,on,fg,muted);
            label_right=tx-16-(int)text_width(on?L("On","Вкл."):L("Off","Выкл."),2);
        }else if(*value){
            int ww=(int)text_width(value,2)+24;
            if(ww<44)ww=44;
            modern_card(p,pitch,right-ww,y+6,ww,28,chip);
            text(p,pitch,right-ww/2-(int)text_width(value,2)/2,y+9,value,2,fg);
            label_right=right-ww-8;
        }
#ifdef VINET_HOST_HELP_LAYOUT
        if(x+14+(int)font_width(label_font,labels[row])>label_right){fprintf(stderr,"label too wide: %s (%d > %d)\n",labels[row],x+14+(int)font_width(label_font,labels[row]),label_right);}
        assert(x+14+(int)font_width(label_font,labels[row])<=label_right);
#endif
        text_font_clip(p,pitch,x+14,label_y,labels[row],label_font,fg,x+14,label_right);
        int hy=y+VM_MENU_HEIGHT;
        if(row==VM_MENU_BUFFER){
            if(kb>=1024){
                settings_hint(p,pitch,x,hy,L("For unstable network.","При нестабильной сети."),muted);
                settings_hint(p,pitch,x,hy+21,L("May affect background playback in demanding","Может повлиять на работу в фоне в тяжёлых"),warn);
                settings_hint(p,pitch,x,hy+42,L("games. Enable only when necessary.","играх. Включайте только при необходимости."),warn);
                hy+=63;
            }else if(kb==128){
                settings_hint(p,pitch,x,hy,L("Minimum broadcast delay.","Минимальная задержка эфира."),muted);hy+=21;
            }
            if(kb<1024&&m->buffer_effective<1024)
                settings_hint(p,pitch,x,hy,L("Applies when playback restarts.","После перезапуска воспроизведения."),muted);
        }else if(row==VM_MENU_RECONNECT){
            settings_hint(p,pitch,x,hy,retry<0?L("Reconnects until connected or stopped.","Переподключение до восстановления связи"):retry==0?L("Automatic reconnection disabled.","Автоматическое переподключение отключено."):L("Tries to reconnect the selected number","Программа будет пытаться переподключиться"),muted);
            if(retry!=0)settings_hint(p,pitch,x,hy+21,retry<0?L("","или остановки воспроизведения."):L("of times.","заданное количество раз."),muted);
        }else if(row==VM_MENU_QUICK){
            settings_hint(p,pitch,x,hy,L("See Help for details.","Подробнее — в разделе справки."),muted);
            if(on&&!m->quick_active&&m->quick_requested_at_start)
                settings_hint(p,pitch,x,hy+21,L("Plugin not loaded. Reboot and retry.","Плагин не загружен. Перезагрузите приставку."),warn);
        }else if(row==VM_MENU_LOG){
            settings_hint(p,pitch,x,hy,L("Enable only for technical troubleshooting","Включайте только для сбора технических"),warn);
            settings_hint(p,pitch,x,hy+21,L("and crash diagnostics.","сведений об ошибках и сбоях приложения."),warn);
        }
        int n=vinet_menu_dropdown_count(m,row);
        for(int j=0;j<n;j++){
            const char *commands[]={L("Add station","Добавить станцию"),L("Edit selected station","Редактировать станцию"),L("Delete selected station","Удалить станцию")};
            const char *languages[]={"Русский","English"};
            int dy=y+(j+1)*VM_MENU_STEP;
            if(m->drop_focus==(unsigned)j)modern_frame(p,pitch,x+12,dy,w-12,VM_MENU_HEIGHT,panel,accent);
            else modern_card(p,pitch,x+12,dy,w-12,VM_MENU_HEIGHT,chip);
            text(p,pitch,x+26,dy+12,m->menu_drop==VM_DROP_LANGUAGE?languages[j]:commands[j],2,fg);
        }
    }
    draw_top=0;draw_bottom=VINET_HEIGHT;
    int max=vinet_menu_scroll_max(m);
    if(max>0){int h=VM_MENU_VIEW_BOTTOM-VM_MENU_Y,thumb=h*h/(h+max);rect(p,pitch,938,VM_MENU_Y,3,h,chip);rect(p,pitch,938,VM_MENU_Y+(h-thumb)*offset/max,3,thumb,muted);}
}
#endif

static void draw_manager(uint32_t *p,unsigned pitch,unsigned state,bool native_reused){
    const VinetManager *m=view_manager;bool light=light_theme();
    uint32_t bg=rgb(light?0xf0f3f6:0x101720),panel=rgb(light?0xffffff:0x192430),fg=rgb(light?0x202d3b:0xedf2f8),muted=rgb(light?0x687b8f:0x91a3b6),sel=rgb(light?0xd3e2f5:0x245574),warn=rgb(light?0xa87312:0xe4b54e);
    char line[160],name[160];
    /* Native IME owns the lower area. Reuse only the private frame;
       clear every potentially changing body row, including the notice. */
    if(native_reused)rect(p,pitch,0,71,VINET_WIDTH,165,bg);
    else rect(p,pitch,0,0,VINET_WIDTH,VINET_HEIGHT,bg);
    const char *title=m->mode==VM_STATIONS?L("MANAGE STATIONS","УПРАВЛЕНИЕ СТАНЦИЯМИ"):m->mode==VM_MENU?L("SETTINGS","НАСТРОЙКИ"):m->mode==VM_EDIT?L("STATION","РАДИОСТАНЦИЯ"):m->mode==VM_DELETE?L("DELETE","УДАЛЕНИЕ"):m->mode==VM_SEARCH?L("SEARCH","ПОИСК"):L("TEXT INPUT","ВВОД ТЕКСТА");
#ifdef VINET_UI_060_RELEASE
    (void)state;header(p,pitch,title,m->mode==VM_STATIONS?3:4);
#else
    text(p,pitch,38,20,title,4,fg);text(p,pitch,705,25,(state&255)==2?L("PLAYING","ЭФИР"):L("RADIO","РАДИО"),2,muted);
#endif
    #ifndef VINET_UI_061_RELEASE
    rect(p,pitch,38,65,884,1,muted);
    #endif
    if(m->mode==VM_STATIONS){
        text_font_clip(p,pitch,38,80,L("Stop playback before editing playlists (recommended).","Перед изменением списков рекомендуется остановить воспроизведение."),font_for(2),warn,38,922);
        const char *cmd[]={L("Add","Добавить"),L("Edit","Редактировать"),L("Delete","Удалить")};
        for(unsigned i=0;i<3;i++){int x=38+298*i;framed(p,pitch,x,110,288,42,m->station_zone==0&&m->station_action==i?sel:panel,muted);text(p,pitch,x+144-text_width(cmd[i],2)/2,122,cmd[i],2,fg);}
        text(p,pitch,38,164,L("Groups","Группы"),2,muted);text(p,pitch,350,164,L("Stations","Радиостанции"),2,muted);
        for(unsigned r=0;r<8&&m->station_group_top+r<vinet_group_count();r++){unsigned k=vinet_group_at_position(m->station_group_top+r);int y=190+32*r;rect(p,pitch,38,y,302,30,m->groups.open==(int)k?sel:panel);display_name(name,sizeof(name),25,vinet_group_name(ui_lang(),k));text_font_clip(p,pitch,46,y+6,name,font_for(2),fg,46,330);if(m->station_zone==1&&m->groups.open==(int)k)rect(p,pitch,38,y,3,30,fg);}
        for(unsigned r=0;r<8&&m->station_top+r<view_list->count;r++){unsigned i=m->station_top+r;int y=190+32*r;rect(p,pitch,350,y,572,30,i==view_list->selected?sel:panel);text_font_clip(p,pitch,360,y+6,view_list->items[i].name,font_for(2),fg,360,912);if(m->station_zone==2&&i==view_list->selected)rect(p,pitch,350,y,3,30,fg);}
    }else if(m->mode==VM_MENU){
#ifdef VINET_UI_0623_RELEASE
        if(vinet_menu_restart_pending(m,view_settings)){
            const char *hint=L("Changes apply after restarting the app.","Изменения — после перезапуска программы.");
            int x=480-(int)text_width(hint,2)/2;
#ifdef VINET_HOST_HELP_LAYOUT
            assert(x>=38+(int)text_width(title,4)+12);
            assert(x+(int)text_width(hint,2)<=714);
#endif
            text(p,pitch,x,23,hint,2,rgb(0xe4b54e));
        }
        draw_settings_cards(p,pitch,m,fg,muted,panel,warn);
#else
        char buffer_label[160],retry_label[100];
#ifdef VINET_UI_0615_RELEASE
        char interval_label[128];
#endif
        unsigned kb=view_settings?view_settings->compressed_buffer_kib:256;
#ifdef VINET_UI_0615_RELEASE
#ifdef VINET_UI_0617_RELEASE
        if(kb==1024)snprintf(buffer_label,sizeof(buffer_label),"%s: 1 %s %s",L("Buffer size","Размер буфера"),L("MB","МБ"),L("(for unstable network)","(при нестабильной сети)"));
        else snprintf(buffer_label,sizeof(buffer_label),"%s: %u %s%s",L("Buffer size","Размер буфера"),kb?kb:256,L("KB","КБ"),kb==128?L(" (minimum broadcast delay)"," (минимальная задержка эфира)"):"");
#else
        if(kb>=1024)snprintf(buffer_label,sizeof(buffer_label),"%s: %u %s %s",L("Buffer size","Размер буфера"),kb/1024,L("MB","МБ"),kb==2048?L("(experimental buffer)","(экспериментальный буфер)"):L("(for unstable network)","(при нестабильной сети)"));
        else snprintf(buffer_label,sizeof(buffer_label),"%s: %u %s",L("Buffer size","Размер буфера"),kb?kb:256,L("KB","КБ"));
#endif
        snprintf(interval_label,sizeof(interval_label),"%s: %u %s",L("Reconnect interval","Интервал переподключения"),view_settings&&view_settings->reconnect_seconds?view_settings->reconnect_seconds:3,L("sec.","сек."));
#else
        snprintf(buffer_label,sizeof(buffer_label),"%s: %u %s (HTTPS: 128)",L("Audio buffer HTTP","Буфер HTTP"),kb?kb:256,L("KiB","КБ"));
#endif
        int retries=view_settings?view_settings->reconnect_attempts:-1;
        if(retries<0)snprintf(retry_label,sizeof(retry_label),"%s",L("Reconnect: Unlimited","Переподключение: бесконечно"));
        else snprintf(retry_label,sizeof(retry_label),"%s: %d",L("Reconnect attempts","Попытки переподключения"),retries);
        const char *labels[]={L("Manage stations","Управление станциями"),light?L("Theme: Light","Тема: светлая"):L("Theme: Dark","Тема: тёмная"),L("Language: English","Язык: Русский"),view_settings&&view_settings->touch_enabled?L("Touch control: On","Сенсорное управление: вкл."):L("Touch control: Off","Сенсорное управление: выкл."),buffer_label,retry_label
#ifdef VINET_UI_0615_RELEASE
        ,interval_label
#endif
#ifdef VINET_UI_0622_RELEASE
        ,view_settings&&view_settings->quick_control?L("Quick menu controls: On","Управление через быстрое меню: вкл."):L("Quick menu controls: Off","Управление через быстрое меню: выкл.")
#endif
#ifdef VINET_UI_066_RELEASE
        ,m->log_requested?L("Logging: On","Логирование: вкл."):L("Logging: Off","Логирование: выкл.")
#endif
        };
#ifdef VINET_UI_0618_RELEASE
        const UiFont *menu_font=&ui_fonts[7]; /* 20px regular, hints remain 18px */
        int offset=vinet_menu_scroll_offset(m);
        draw_top=VM_MENU_Y;draw_bottom=VM_MENU_VIEW_BOTTOM;
        int y=VM_MENU_Y-offset,step=vinet_menu_step(m->menu_drop);
#else
        int y=VM_MENU_Y,step=vinet_menu_step(m->menu_drop);
#endif
        for(unsigned i=0;i<VM_MENU_BACK;i++){
#ifdef VINET_UI_0618_RELEASE
            y=vinet_menu_row_top(m,i)-offset;
#else
            if(i==VM_MENU_LOG)y+=m->menu_drop==VM_DROP_NONE?12:4;
#endif
            bool active=m->focus==i;
            rect(p,pitch,38,y,884,vinet_menu_row_height(m->menu_drop),active&&m->menu_drop==VM_DROP_NONE?sel:panel);
#ifdef VINET_UI_067_RELEASE
            int label_y=y+(step<=32?5:step==34?7:9);
#else
            int label_y=y+9;
#endif
#if defined(VINET_HOST_HELP_LAYOUT) && defined(VINET_UI_0615_RELEASE)
            assert(text_width(labels[i],2)<=800u);
#endif
#ifdef VINET_UI_0618_RELEASE
            int menu_y=y+(VM_MENU_HEIGHT-(int)menu_font->glyph[0].height)/2;
#ifdef VINET_HOST_HELP_LAYOUT
            assert(font_width(menu_font,labels[i])<=800u);
#endif
            text_font_clip(p,pitch,52,menu_y,labels[i],menu_font,fg,52,852);
#else
            text(p,pitch,52,label_y,labels[i],2,fg);
#endif
            if(i==VM_MENU_BUFFER||i==VM_MENU_RECONNECT
#ifdef VINET_UI_0615_RELEASE
                ||i==VM_MENU_INTERVAL
#endif
                )text(p,pitch,864,label_y,"< >",2,muted);
            unsigned dropdown=i==VM_MENU_STATIONS?VM_DROP_STATIONS:i==VM_MENU_LANGUAGE?VM_DROP_LANGUAGE:VM_DROP_NONE;
            if(dropdown){
                bool open=m->menu_drop==dropdown;
                text(p,pitch,880,label_y+2,open?"-":"+",2,fg);
                y+=step;
                if(open){
                    const char *commands[]={L("Add station","Добавить станцию"),L("Edit selected station","Редактировать станцию"),L("Delete selected station","Удалить станцию")};
                    const char *languages[]={"Русский","English"};
                    unsigned n=dropdown==VM_DROP_STATIONS?3:2;
                    for(unsigned k=0;k<n;k++){
#ifdef VINET_UI_0618_RELEASE
                        rect(p,pitch,68,y,854,VM_MENU_HEIGHT,m->drop_focus==k?sel:panel);
                        text_font(p,pitch,85,y+(VM_MENU_HEIGHT-(int)menu_font->glyph[0].height)/2,dropdown==VM_DROP_STATIONS?commands[k]:languages[k],menu_font,fg);
                        if(dropdown==VM_DROP_LANGUAGE&&view_settings&&view_settings->language==(k?VLANG_EN:VLANG_RU))text(p,pitch,880,y+7,"*",2,fg);
                        y+=step;
#else
                        rect(p,pitch,68,y,854,30,m->drop_focus==k?sel:panel);
                        text(p,pitch,85,y+9,dropdown==VM_DROP_STATIONS?commands[k]:languages[k],2,fg);
                        if(dropdown==VM_DROP_LANGUAGE&&view_settings&&view_settings->language==(k?VLANG_EN:VLANG_RU))text(p,pitch,880,y+9,"*",2,fg);
                        y+=33;
#endif
                    }
                }
            }else y+=step;
#ifdef VINET_UI_0615_RELEASE
            if(m->menu_drop==VM_DROP_NONE&&i==VM_MENU_BUFFER){
#ifdef VINET_UI_0618_RELEASE
                int h=y-(step-VM_MENU_HEIGHT); /* hint touches its own row, not the next gap */
#else
                int h=y;
#endif
                if(kb>=1024){
                    const char *w1=L("A larger buffer may affect background playback stability","Увеличенный буфер может повлиять на стабильность фонового воспроизведения");
                    const char *w2=L("in demanding games and apps. Enable only when necessary.","в ресурсоёмких играх и приложениях. Включайте только при необходимости.");
#ifdef VINET_HOST_HELP_LAYOUT
                    assert(text_width(w1,2)<=870u&&text_width(w2,2)<=870u);
#endif
                    text_font_clip(p,pitch,52,h,w1,font_for(2),warn,52,922);
                    text_font_clip(p,pitch,52,h+20,w2,font_for(2),warn,52,922);h+=40;
                }
#ifdef VINET_UI_0617_RELEASE
                bool restart=kb==1024||m->buffer_effective==1024;
#else
                bool restart=kb>=1024&&kb>m->buffer_effective;
#endif
                const char *hint=restart?L("Applies after restarting the app.","Изменения вступят в силу после перезапуска программы."):
                    L("Applies after restarting playback.","Изменения вступят в силу после перезапуска воспроизведения.");
#ifdef VINET_HOST_HELP_LAYOUT
                assert(text_width(hint,2)<=870u);
#endif
                text_font_clip(p,pitch,52,h,hint,font_for(2),muted,52,922);
            }
            if(m->menu_drop==VM_DROP_NONE&&i==VM_MENU_RECONNECT){
                const char *hint=retries<0?L("Reconnects until connected or playback is stopped.","Программа будет переподключаться до подключения или остановки воспроизведения."):
                    retries==0?L("Automatic reconnection is disabled.","Автоматическое переподключение отключено."):
                    L("Attempts to reconnect the selected number of times.","Программа будет пытаться переподключиться заданное количество раз.");
#ifdef VINET_HOST_HELP_LAYOUT
                assert(text_width(hint,2)<=870u);
#endif
#ifdef VINET_UI_0618_RELEASE
                text_font_clip(p,pitch,52,y-(step-VM_MENU_HEIGHT),hint,font_for(2),muted,52,922);
#else
                text_font_clip(p,pitch,52,y,hint,font_for(2),muted,52,922);
#endif
            }
#ifdef VINET_UI_0622_RELEASE
            if(m->menu_drop==VM_DROP_NONE&&i==VM_MENU_QUICK){
                bool requested=view_settings&&view_settings->quick_control;
                const char *hint=requested!=m->quick_requested_at_start?L("Applies after restarting the app.","Изменения вступят в силу после перезапуска программы."):
                    requested&&!m->quick_active?L("Quick Control not loaded. Reboot and retry.","Плагин не загружен. Перезагрузите приставку."):
                    L("Optional playback controls in the system quick menu.","Управление воспроизведением в системном быстром меню.");
                text_font_clip(p,pitch,52,y-(step-VM_MENU_HEIGHT),hint,font_for(2),muted,52,922);
            }
#endif
            y+=vinet_menu_hint_gap(m,i);
#endif
        }
#ifdef VINET_UI_067_RELEASE
        const char *log_hint=L("Enable only to collect technical information for troubleshooting errors and crashes.",
                               "Включайте только для сбора технической информации об ошибках и сбоях приложения.");
#ifdef VINET_HOST_HELP_LAYOUT
        assert(text_width(log_hint,2)<=870u);
#ifndef VINET_UI_0618_RELEASE
        assert(y+1+(int)font_for(2)->glyph[0].height<=459);
#endif
#endif
#ifdef VINET_UI_0618_RELEASE
        text_font_clip(p,pitch,52,vinet_menu_row_top(m,VM_MENU_LOG)-offset+VM_MENU_HEIGHT+1,log_hint,font_for(2),warn,52,922);
#if defined(VINET_UI_0619_RELEASE) && !defined(VINET_UI_0622_RELEASE)
        if(m->menu_drop==VM_DROP_NONE){
            int note_y=vinet_menu_row_top(m,VM_MENU_LOG)-offset+VM_MENU_HEIGHT+29;
#ifdef VINET_UI_0620_RELEASE
            text_font_clip(p,pitch,52,note_y,L("Quick menu controls require the optional VI-NET Quick Control plugin.","Для управления через быстрое меню нужен плагин VI-NET Quick Control."),font_for(2),warn,52,922);
            text_font_clip(p,pitch,52,note_y+21,L("Launch the plugin once after reboot, before starting the radio.","Запустите плагин после перезагрузки, перед запуском радио."),font_for(2),muted,52,922);
#else
            text_font_clip(p,pitch,52,note_y,L("LiveArea controls: not available in this build.","Управление через LiveArea: пока недоступно."),font_for(2),muted,52,922);
            text_font_clip(p,pitch,52,note_y+21,L("Quick menu controls require a compatible plugin (not included).","Для управления через быстрое меню нужен совместимый плагин (не включён)."),font_for(2),warn,52,922);
#endif
        }
#endif
#else
        text_font_clip(p,pitch,52,y+1,log_hint,font_for(2),warn,52,922);
#endif
#endif
#ifdef VINET_UI_0618_RELEASE
        draw_top=0;draw_bottom=VINET_HEIGHT;
        int max=vinet_menu_scroll_max(m);
        if(max>0){
            int h=VM_MENU_VIEW_BOTTOM-VM_MENU_Y;
            int thumb=h*h/(h+max);
            rect(p,pitch,932,VM_MENU_Y,4,h,muted);
            rect(p,pitch,932,VM_MENU_Y+(h-thumb)*offset/max,4,thumb,fg);
        }
#endif
#endif
    }else if(m->mode==VM_EDIT){
        text(p,pitch,38,78,L("Name","Название"),2,muted);display_name(name,sizeof(name),68,m->name);manager_row(p,pitch,100,name[0]?name:L("(empty)","(пусто)"),m->focus==0,fg,panel,sel);
        text(p,pitch,38,151,"URL HTTP / HTTPS",2,muted);display_name(name,sizeof(name),68,m->url);manager_row(p,pitch,174,name,m->focus==1,fg,panel,sel);
        text(p,pitch,38,226,L("Group","Группа"),2,muted);
        snprintf(line,sizeof(line),"%s%s",vinet_group_name(ui_lang(),m->edit_group),m->edit_index<0?"  +/-":"");
        manager_row(p,pitch,248,line,m->focus==2,fg,panel,sel);
        manager_row(p,pitch,306,L("Save","Сохранить"),m->focus==3,fg,panel,sel);manager_row(p,pitch,360,L("Cancel","Отмена"),m->focus==4,fg,panel,sel);
    }else if(m->mode==VM_DELETE){
        text(p,pitch,38,92,L("Delete selected station?","Удалить выбранную радиостанцию?"),3,fg);
        if(m->edit_index>=0&&(unsigned)m->edit_index<view_list->count){display_name(name,sizeof(name),65,view_list->items[m->edit_index].name);text(p,pitch,38,146,name,2,warn);}
        manager_row(p,pitch,202,L("Cancel","Отмена"),m->focus==0,fg,panel,sel);manager_row(p,pitch,258,L("Delete","Удалить"),m->focus==1,fg,panel,sel);
    }else if(m->mode==VM_SEARCH){
        display_name(name,sizeof(name),50,m->query);snprintf(line,sizeof(line),"%s: %u%s",L("Found","Найдено"),m->search_count,m->search_count==VINET_SEARCH_MAX?"+":"");text(p,pitch,38,80,name[0]?name:L("All stations","Все станции"),2,fg);text(p,pitch,714,80,line,2,muted);
        if(!m->search_count)text(p,pitch,38,132,L("No results","Ничего не найдено"),3,muted);
        for(unsigned row=0;row<6&&m->search_top+row<m->search_count;row++){
            unsigned i=m->search_top+row;display_name(name,sizeof(name),48,m->results[i].name);
            int y=112+(int)row*54;manager_row(p,pitch,y,name,m->focus==i,fg,panel,sel);
            display_name(line,sizeof(line),22,vinet_group_name(ui_lang(),m->results[i].group));text(p,pitch,630,y+11,line,2,muted);
        }
    }else if(m->mode==VM_KEYS){
        text(p,pitch,38,82,m->use_url?"URL":m->key_return==VM_SEARCH?L("Search","Поиск"):L("Name","Название"),2,muted);
        /* Show tail by glyph count, never by UTF-8 byte count. */
        const char *v=m->input;size_t l=strlen(v),cells=0;
        for(size_t i=0;i<l;){uint32_t c;i+=vinet_utf8_next((const uint8_t*)v+i,l-i,&c);cells++;}
        while(cells>69){uint32_t c;size_t k=vinet_utf8_next((const uint8_t*)v,l,&c);v+=k;l-=k;cells--;}
#ifdef VINET_UI_060_RELEASE
        while(l&&text_width(v,2)>850){uint32_t c;size_t k=vinet_utf8_next((const uint8_t*)v,l,&c);v+=k;l-=k;}
#endif
        rect(p,pitch,38,107,884,42,m->native_active?sel:panel);
        if(m->native_active){unsigned px;v=caret_layout(m->input,m->caret,&px);text_font_clip(p,pitch,52,119,v,font_for(2),fg,52,908);if(m->caret_visible)rect(p,pitch,52+px,116,2,27,fg);}else text(p,pitch,52,119,v,2,fg);
        if(m->native_active){
            /* OS keyboard owns the bottom area. Keep the live field and
               confirmation hint above it, without a second keyboard. */
            text(p,pitch,38,161,L("Confirm with the keyboard checkmark","Подтвердите ввод галочкой на клавиатуре"),2,muted);
            text(p,pitch,38,184,L("Move the cursor using the L and R buttons","Перемещение курсора кнопками L и R"),2,muted);
            if(m->notice)text(p,pitch,38,205,vinet_notice(ui_lang(),m->notice),2,warn);
            return;
        }
        text(p,pitch,38,164,vinet_manager_page_name(m->page),2,muted);
        for(unsigned i=0;i<vinet_manager_key_count(m->page);i++){
            int x=38+(int)(i%10)*88,y=190+(int)(i/10)*49;uint32_t c=vinet_manager_key_char(m->page,i);
            rect(p,pitch,x,y,80,43,m->key_index==i?sel:panel);
            char k[8]={0};if(c==' ')strcpy(k,"SP");else if(c<128)k[0]=(char)c;else {k[0]=(char)(0xc0|(c>>6));k[1]=(char)(0x80|(c&63));}
            text(p,pitch,x+24,y+12,k,3,fg);
        }
    }
    VinetNotice notice=m->notice;
#ifdef VINET_UI_066_RELEASE
#ifdef VINET_UI_0623_RELEASE
    if(m->mode==VM_MENU&&(notice==VN_LOG_RESTART||notice==VN_LOG_DISABLE_RESTART))notice=VN_NONE;
#else
    if(m->mode==VM_MENU&&!notice&&m->log_requested!=m->log_active)notice=m->log_requested?VN_LOG_RESTART:VN_LOG_DISABLE_RESTART;
#endif
#endif
    if(notice)text(p,pitch,38,459,vinet_notice(ui_lang(),notice),2,warn);
    rect(p,pitch,38,484,884,1,muted);
    if(m->mode==VM_KEYS){text(p,pitch,38,492,L("X: ADD  SQUARE: DEL  TRIANGLE: CLEAR  L/R: ALPHABET","X: ВВОД  КВАДРАТ: СТЕРЕТЬ  ТРЕУГОЛЬНИК: ОЧИСТИТЬ  L/R: ЯЗЫК"),2,fg);text(p,pitch,38,514,L("START: ACCEPT    O: CANCEL","START: ПРИНЯТЬ    O: ОТМЕНА"),2,muted);}
    else if(m->mode==VM_SEARCH){text(p,pitch,38,504,L("X: SELECT  START: IME  TRIANGLE: KEYBOARD  O: BACK","X: ВЫБОР  START: IME  ТРЕУГОЛЬНИК: КЛАВИАТУРА  O: НАЗАД"),2,fg);}
    else if(m->mode==VM_EDIT){text(p,pitch,38,504,L("X: IME / CONFIRM  TRIANGLE: KEYBOARD  O: BACK","X: ВВОД / ОК  ТРЕУГОЛЬНИК: КЛАВИАТУРА  O: НАЗАД"),2,fg);}
#ifdef VINET_UI_0623_RELEASE
    else if(m->mode==VM_MENU)text(p,pitch,38,504,L("D-Pad: navigate   X: select   L/R: values   O: back","Крестовина: выбор   X: ОК   L/R: значения   O: назад"),2,fg);
#endif
    else text(p,pitch,38,504,L("UP/DOWN: SELECT  X: CONFIRM  O: BACK","ВВЕРХ/ВНИЗ: ВЫБОР  X: ОК  O: НАЗАД"),2,fg);
#ifdef VINET_UI_061_RELEASE
    if(m->mode!=VM_KEYS){
        bool back_focus=m->mode==VM_MENU&&m->focus==VM_MENU_BACK&&m->menu_drop==VM_DROP_NONE;
        framed(p,pitch,750,495,172,40,back_focus?sel:panel,muted);
        const char *back=L("Back","Назад");text(p,pitch,836-(int)text_width(back,2)/2,505,back,2,fg);
    }
#endif
}
#endif
#if defined(VINET_UI_061_RELEASE) && defined(VINET_MANAGER_UI)
#ifdef VINET_UI_0618_RELEASE
enum { HELP_TROUBLE_EXTRA=50 };
#else
enum { HELP_TROUBLE_EXTRA=0 };
#endif
#ifdef VINET_UI_0623_RELEASE
enum { HELP_QUICK_EXTRA=176 };
#else
enum { HELP_QUICK_EXTRA=0 };
#endif
enum { HELP_TOP=71, HELP_BOTTOM=484, HELP_ABOUT_Y=707+HELP_TROUBLE_EXTRA+HELP_QUICK_EXTRA };
static bool help_about_visible(int scroll){
#ifdef VINET_UI_0623_RELEASE
    (void)scroll;return true; /* consistent clipped rendering on every swipe */
#else
    return HELP_ABOUT_Y-scroll>=HELP_TOP&&HELP_ABOUT_Y-scroll+26<=HELP_BOTTOM;
#endif
}
static void draw_help_body(uint32_t *p,unsigned pitch,int scroll,uint32_t fg,uint32_t muted,uint32_t outline){
#ifdef VINET_UI_0623_RELEASE
    uint32_t card=rgb(light_theme()?0xffffff:0x192430);
    modern_card(p,pitch,28,72-scroll,900,232,card);
    modern_card(p,pitch,28,309-scroll,900,168,card);
    modern_card(p,pitch,28,309+HELP_QUICK_EXTRA-scroll,900,150,card);
    modern_card(p,pitch,28,463+HELP_QUICK_EXTRA-scroll,900,HELP_TROUBLE_EXTRA+234,card);
    modern_card(p,pitch,28,703+HELP_TROUBLE_EXTRA+HELP_QUICK_EXTRA-scroll,900,183,card);
    (void)outline;
#endif
    bold_text(p,pitch,38,77-scroll,L("Controls","Управление"),3,fg);
    const char *keys[]={L("D-Pad","Крестовина"),"X","START","", "", "", "SELECT","L / R"};
    const char *actions[]={L("Navigate the stations and buttons","Перемещение по станциям и кнопкам"),
        L("Play selected station / open group / confirm","Играть выбранную станцию / открыть группу / подтвердить"),
        L("Start or stop playback on the main screen","Начать или остановить воспроизведение на главном экране"),
        L("Stop playback","Остановить воспроизведение"),
        L("Open / close statistics","Открыть / закрыть статистику"),
        L("Close group or go back without stopping playback","Закрыть группу или вернуться назад, не останавливая радио"),
        L("Open settings","Открыть настройки"),
        L("No action on the main screen","Нет действия на главном экране")};
    for(unsigned i=0;i<8;i++){
        int y=116+(int)i*20-scroll;
        if(i==3){rect(p,pitch,40,y+4,15,1,fg);rect(p,pitch,40,y+18,15,1,fg);rect(p,pitch,40,y+4,1,15,fg);rect(p,pitch,54,y+4,1,15,fg);}
        else if(i==4){stroke(p,pitch,40,y+18,47,y+4,1,fg);stroke(p,pitch,47,y+4,54,y+18,1,fg);stroke(p,pitch,40,y+18,54,y+18,1,fg);}
        else if(i==5)circle_ring(p,pitch,47,y+11,8,1,fg);
        else bold_text(p,pitch,38,y,keys[i],2,fg);
        text(p,pitch,206,y,actions[i],2,fg);
    }
    text(p,pitch,38,282-scroll,L("Left from the list opens the top toolbar.","Влево из списка — переход к верхним кнопкам."),2,muted);
#ifdef VINET_UI_0623_RELEASE
    bold_text(p,pitch,38,313-scroll,L("Quick menu player","Плеер в быстром меню"),3,fg);
    text(p,pitch,38,350-scroll,L("Enable it in Settings. Restart the app to apply changes.",
        "Включите плеер в настройках. Для применения перезапустите программу."),2,muted);
    text(p,pitch,38,371-scroll,L("Previous station, Play/Stop, Next station. Playback status abbreviations:",
        "Предыдущая станция, старт/стоп, следующая станция. Обозначения состояний:"),2,fg);
    const char *quick_names[]={L("Connect","Подкл."),L("Buffer","Буфер"),L("Live","Эфир"),
        L("Stop","Стоп"),L("Reconn.","Переподкл."),L("Unavail.","Недост.")};
    const char *quick_meanings[]={L("connecting","подключение"),L("buffering","буферизация"),L("live stream","прямой эфир"),
        L("stopped","остановлено"),L("reconnecting","переподключение"),L("station temporarily unavailable","станция временно недоступна")};
    for(unsigned i=0;i<6;i++){
        int x=38+(i>=3?450:0),y=400+(int)(i%3)*21-scroll;
        int w=(int)font_width(bold_font(2),quick_names[i]);
        bold_text(p,pitch,x,y,quick_names[i],2,fg);
        char desc[128];snprintf(desc,sizeof(desc)," — %s",quick_meanings[i]);
#ifdef VINET_HOST_HELP_LAYOUT
        assert(x+w+(int)text_width(desc,2)<=(i>=3?922:478));
#endif
        text(p,pitch,x+w,y,desc,2,fg);
    }
    scroll-=HELP_QUICK_EXTRA; /* Subsequent existing sections move together. */
#endif

#ifndef VINET_UI_0623_RELEASE
    rect(p,pitch,38,308-scroll,884,1,outline);
#endif
    bold_text(p,pitch,38,313-scroll,L("Working with playlists","Работа с плейлистами"),3,fg);
    const char *playlist_lines[]={
        L("You can add not only individual favourite radio streams in the app, but also a separate",
          "Вы можете добавить не только любимые радиопотоки по отдельности в программе, но и"),
        L("playlist (via a PC). The program automatically searches for additional playlists",
          "отдельный плейлист (через ПК). Программа автоматически ищет дополнительные плейлисты"),
        L(" — they must be in m3u format.",
          " — они должны быть в формате m3u."),
        L("Try not to load large playlists: they consume resources and may affect background playback,",
          "Старайтесь не загружать большие плейлисты: это расходует ресурсы и может повлиять"),
        L("especially when other programs are running.",
          "на работу в фоновом режиме, особенно если запущены другие программы.")};
    for(unsigned i=0;i<5;i++){
        int x=38,y=350+(int)i*21-scroll;
        if(i==2){
            const char *prefix=L("in the folder ","в папке ");
            text(p,pitch,x,y,prefix,2,fg);x+=(int)font_width(font_for(2),prefix);
            bold_text(p,pitch,x,y,VINET_GROUP_DIR,2,fg);x+=(int)font_width(bold_font(2),VINET_GROUP_DIR);
        }
#ifdef VINET_HOST_HELP_LAYOUT
        assert(x+(int)font_width(font_for(2),playlist_lines[i])<=922);
#endif
        text_font_clip(p,pitch,x,y,playlist_lines[i],font_for(2),fg,38,922);
    }
#ifndef VINET_UI_0623_RELEASE
    rect(p,pitch,38,462-scroll,884,1,outline);
#endif
    bold_text(p,pitch,38,467-scroll,L("Station not playing?","Станция не играет?"),3,fg);
    const char *trouble[]={
      L("Sometimes radio stations, such as Europa Plus MSK, fail to play, while at other times", "Иногда радиостанции, например «Европа Плюс MSK», не воспроизводятся — а порой"),
      L("they start immediately. During testing, the same issue was also encountered in PC radio players.", "открываются сразу. При тестировании такая проблема встречалась и в плеерах на ПК."),
      L("AAC radio streams may sometimes take a long time to start — this occasionally happens", "Потоки AAC‑радиостанций порой запускаются с длительной задержкой — это тоже"),
      L("on PCs as well.", "иногда происходит на ПК."),
      L("If a radio station is reported as temporarily unavailable, try playing it again later", "Если радиостанция сообщает о том, что временно недоступна, попробуйте запустить её"),
      L("or remove it from the list.", "позже или удалите из списка.")};
    for(unsigned i=0;i<6;i++){
#ifdef VINET_HOST_HELP_LAYOUT
        assert(text_width(trouble[i],2)<=884);
#endif
        text_font_clip(p,pitch,38,504+(int)i*21+(i>=4?8:0)-scroll,trouble[i],font_for(2),fg,38,922);
    }
#ifdef VINET_UI_0618_RELEASE
    const char *whitelist1=L("When the Internet is in \"whitelist\" mode, some stations may not work.",
                            "При работе Интернета в режиме \"Белого списка\" некоторые станции могут не работать.");
    const char *whitelist2=L("But you already knew that.","Но вы и так это знали.");
#ifdef VINET_HOST_HELP_LAYOUT
    assert(text_width(whitelist1,2)<=884&&text_width(whitelist2,2)<=884);
#endif
    text_font_clip(p,pitch,38,646-scroll,whitelist1,font_for(2),fg,38,922);
    text_font_clip(p,pitch,38,667-scroll,whitelist2,font_for(2),fg,38,922);
#endif
    const char *prefix=L("Russian radio station stream URLs can be found at ","Найти ссылки русских радиостанций можно на ");
    text(p,pitch,38,659+HELP_TROUBLE_EXTRA-scroll,prefix,2,fg);bold_text(p,pitch,38+text_width(prefix,2),659+HELP_TROUBLE_EXTRA-scroll,"rosradio-online.ru",2,fg);
#ifndef VINET_UI_0623_RELEASE
    rect(p,pitch,38,702+HELP_TROUBLE_EXTRA-scroll,884,1,outline);
#endif
    if(help_about_visible(scroll+HELP_QUICK_EXTRA))bold_text(p,pitch,38,HELP_ABOUT_Y-HELP_QUICK_EXTRA-scroll,L("About","О программе"),3,fg);
    /* Fixed line breaks for the 960x544 display and the same 18px UI font.
       Exact Russian wording and a complete localized English translation. */
    const char *about[]={
        L("I spent a long time looking for a pocket internet radio player for PS VITA — one that could play in the",
          "Долго искал карманный интернет‑радиоплеер для PS VITA — чтобы работал в фоновом режиме при"),
        L("background with the screen locked and support AAC. Eventually, I wrote my own app with users’ essential",
          "заблокированном экране и поддерживал формат AAC. В итоге написал собственное приложение, учтя"),
        L("needs and energy efficiency in mind.",
          "основные потребности пользователей и энергоэффективность."),
        L("If you have any suggestions or requests, message me on Telegram: @Kfedorov_official. I will try to implement",
          "Если есть предложения или пожелания — пишите в Telegram: @Kfedorov_official. Постараюсь"),
        L("the most interesting ones.",
          "реализовать самое интересное."),
        L("Best regards, Konstantin Fyodorov",
          "С уважением, Константин Фёдоров")};
    const int about_y[]={744+HELP_TROUBLE_EXTRA,765+HELP_TROUBLE_EXTRA,786+HELP_TROUBLE_EXTRA,812+HELP_TROUBLE_EXTRA,833+HELP_TROUBLE_EXTRA,864+HELP_TROUBLE_EXTRA};
    for(unsigned i=0;i<sizeof(about_y)/sizeof(about_y[0]);i++){
        const UiFont *f=font_for(2);
#ifdef VINET_HOST_HELP_LAYOUT
        /* A host regression assertion covers both locales and themes. */
        assert(font_width(f,about[i])<=884);
        assert(about_y[i]+HELP_QUICK_EXTRA+ui_glyph(f,'A')->height-VM_HELP_SCROLL_MAX<=484);
#endif
        text_font_clip(p,pitch,38,about_y[i]-scroll,about[i],f,fg,38,922);
    }
}

#ifdef VINET_UI_064_RELEASE
/* Shift only rows in the scroll viewport. Use a single overlap-safe copy
   on Vita's packed private stage; row-by-row for padded test buffers.
   The right-hand scrollbar is restored afterward. No heap/cache texture. */
static void help_shift(uint32_t *p,unsigned pitch,int delta){
    const int height=HELP_BOTTOM-HELP_TOP;
    if(pitch==VINET_WIDTH){
        int n=height-(delta>0?delta:-delta);
        int from=HELP_TOP+(delta>0?delta:0),to=HELP_TOP+(delta<0?-delta:0);
        memmove(p+(size_t)to*pitch,p+(size_t)from*pitch,(size_t)n*pitch*sizeof(uint32_t));
    }else if(delta>0){
        for(int y=HELP_TOP;y<HELP_BOTTOM-delta;y++)
            memcpy(p+(size_t)y*pitch,p+(size_t)(y+delta)*pitch,VINET_WIDTH*sizeof(uint32_t));
    }else if(delta<0){
        for(int y=HELP_BOTTOM-1;y>=HELP_TOP-delta;y--)
            memcpy(p+(size_t)y*pitch,p+(size_t)(y+delta)*pitch,VINET_WIDTH*sizeof(uint32_t));
    }
}
#endif

static void draw_help_impl(uint32_t *p,unsigned pitch
#ifdef VINET_UI_064_RELEASE
                           ,VinetHelpFrame *cache
#endif
){
    bool light=light_theme();
    uint32_t bg=rgb(light?0xf0f3f6:0x111921),panel=rgb(light?0xffffff:0x192630),
        fg=rgb(light?0x202d3b:0xedf2f8),muted=rgb(light?0x647788:0x91a3b6),outline=rgb(light?0xc6d3df:0x344653);
    const int scroll=(int)view_manager->help_scroll;
    int top=HELP_TOP,bottom=HELP_BOTTOM;
#ifdef VINET_UI_064_RELEASE
    bool reused=cache&&cache->valid&&cache->language==ui_lang()&&cache->light==light;
    bool repair_about=false;
    if(reused){
        int delta=scroll-(int)cache->scroll;
        if(delta>=HELP_BOTTOM-HELP_TOP||delta<=HELP_TOP-HELP_BOTTOM)reused=false;
        else if(delta){
            help_shift(p,pitch,delta);
            repair_about=help_about_visible(scroll)!=help_about_visible((int)cache->scroll);
            if(delta>0)top=HELP_BOTTOM-delta;else bottom=HELP_TOP-delta;
        }else top=bottom;
    }
    if(!reused)rect(p,pitch,0,0,VINET_WIDTH,VINET_HEIGHT,bg);
    if(cache)*cache=(VinetHelpFrame){.scroll=(unsigned)scroll,.language=ui_lang(),.body_rows=(unsigned)(bottom-top),.valid=true,.light=light};
#else
    rect(p,pitch,0,0,VINET_WIDTH,VINET_HEIGHT,bg);
#endif
    if(top<bottom){
        draw_top=top;draw_bottom=bottom;
        rect(p,pitch,0,top,VINET_WIDTH,bottom-top,bg);
        draw_help_body(p,pitch,scroll,fg,muted,outline);
        draw_top=0;draw_bottom=VINET_HEIGHT;
    }
#ifdef VINET_UI_064_RELEASE
    /* 0.6.3 intentionally hid the About heading until it fits in the
       viewport. Repair just that line when crossing the threshold, so
       copied pixels exactly match a fresh render even at the boundary. */
    if(repair_about){
        int y=HELP_ABOUT_Y-scroll;
        int end=y+(int)bold_font(3)->glyph[0].height;
        draw_top=y<HELP_TOP?HELP_TOP:y;draw_bottom=end>HELP_BOTTOM?HELP_BOTTOM:end;
        if(draw_top<draw_bottom){
            rect(p,pitch,38,draw_top,884,draw_bottom-draw_top,bg);
            if(help_about_visible(scroll))bold_text(p,pitch,38,y,L("About","О программе"),3,fg);
        }
        draw_top=0;draw_bottom=VINET_HEIGHT;
    }
#endif
    /* Fixed UI does not move with the body. */
    header(p,pitch,L("Help","Справка"),4);
    rect(p,pitch,0,484,960,60,bg);
    rect(p,pitch,930,71,30,413,bg);
    rect(p,pitch,932,77,4,403,outline);
    int thumb=403*403/(403+VM_HELP_SCROLL_MAX);
    rect(p,pitch,932,77+(403-thumb)*scroll/VM_HELP_SCROLL_MAX,4,thumb,muted);
    framed(p,pitch,38,495,884,40,panel,outline);
    text(p,pitch,54,505,L("Close help (O / X)","Закрыть справку (круг / X)"),2,fg);
    const char *hint=L("UP/DOWN / swipe: scroll","Вверх/вниз / свайп: прокрутка");
    text(p,pitch,906-(int)text_width(hint,2),505,hint,2,muted);
}
static void draw_help(uint32_t *p,unsigned pitch){draw_help_impl(p,pitch
#ifdef VINET_UI_064_RELEASE
    ,NULL
#endif
);}
#ifdef VINET_UI_064_RELEASE
bool diagnostic_prepare_help(uint32_t *p,unsigned pitch,VinetHelpFrame *cache){
    if(!cache)return false;
    if(!p||pitch<VINET_WIDTH||!view_manager||view_manager->mode!=VM_HELP){cache->valid=false;return false;}
    draw_help_impl(p,pitch,cache);return true;
}
#endif
#ifdef VINET_UI_065_RELEASE
bool diagnostic_prepare_native_ime(uint32_t *p,unsigned pitch,VinetImeFrame *cache,unsigned state){
    if(!cache)return false;
    if(!p||pitch<VINET_WIDTH||!view_manager||view_manager->mode!=VM_KEYS||!view_manager->native_active){
        cache->valid=false;return false;
    }
    const bool light=light_theme();
    const unsigned language=ui_lang();
    bool reused=cache->valid&&cache->light==light&&cache->language==language;
    draw_manager(p,pitch,state,reused);
    *cache=(VinetImeFrame){.valid=true,.light=light,.language=language,.body_rows=reused?165u:VINET_HEIGHT};
    return true;
}
#endif
/* Update the existing private frame, not the shared framebuffer. No additional
   allocation, frame or worker; only a 374x32 region changes on long tracks. */
void diagnostic_marquee(uint32_t *p,unsigned pitch,uint64_t now,unsigned state,bool redrawn){
    static char last_title[VINET_TITLE_CAP];
    static uint64_t anchor,last_tick;
    static unsigned last_offset=~0u;
    if(!p||pitch<VINET_WIDTH||!view_manager||view_manager->mode!=VM_MAIN||
       (state&255u)!=VINET_AUDIO_PLAYING||!view_info.title[0]){
        last_title[0]=0;last_offset=~0u;last_tick=0;return;
    }
    const char *track=view_info.title,*split=strstr(track," - ");
    if(split&&split!=track&&split[3])track=split+3;
    const UiFont *f=font_for(3);unsigned width=font_width(f,track);
    if(width<=VINET_TRACK_W){last_title[0]=0;last_offset=~0u;last_tick=0;return;}
    if(strcmp(last_title,view_info.title)||!last_tick||now<last_tick||now-last_tick>500000u){
        strcpy(last_title,view_info.title);anchor=now;last_offset=~0u;
    }
    last_tick=now;
    const unsigned cycle=width+36;uint64_t duration=1500000ull+((uint64_t)cycle*1000000+29)/30;
    uint64_t phase=(now-anchor)%duration;
    unsigned offset=phase<=1500000?0:(unsigned)((phase-1500000)*30/1000000);
    if(offset>=cycle)offset=0;
    if(!redrawn&&offset==last_offset)return;
    last_offset=offset;
    uint32_t panel=rgb(light_theme()?0xffffff:0x192630),fg=rgb(light_theme()?0x202d3b:0xedf2f8);
    rect(p,pitch,VINET_TRACK_X,VINET_TRACK_Y,VINET_TRACK_W,VINET_TRACK_H,panel);
    text_font_clip(p,pitch,VINET_TRACK_X-(int)offset,VINET_TRACK_Y,track,f,fg,VINET_TRACK_X,VINET_TRACK_X+VINET_TRACK_W);
    text_font_clip(p,pitch,VINET_TRACK_X+(int)cycle-(int)offset,VINET_TRACK_Y,track,f,fg,VINET_TRACK_X,VINET_TRACK_X+VINET_TRACK_W);
}
static void draw_main_061(uint32_t *p,unsigned pitch,bool log_ok,unsigned state){
    bool light=light_theme();
    uint32_t bg=rgb(light?0xf0f3f6:0x111921),panel=rgb(light?0xffffff:0x192630),fg=rgb(light?0x202d3b:0xedf2f8),
        muted=rgb(light?0x647788:0x91a3b6),green=rgb(light?0x217d56:0x69c6ac),blue=rgb(light?0xdbe8f3:0x28485e),
        playing_bg=rgb(light?0xdcece7:0x193b38),outline=rgb(light?0xc6d3df:0x344653),focus=rgb(light?0x527b9e:0x9ab8d5),
        button_bg=rgb(light?0xe0e8f0:0x273746),warn=rgb(light?0xa87312:0xe4b54e);
    const VinetManager *m=view_manager;const VinetGroups *g=&m->groups;
    unsigned st=state&255u;bool playing=st==VINET_AUDIO_PLAYING;char line[80];
    rect(p,pitch,0,0,VINET_WIDTH,VINET_HEIGHT,bg);header(p,pitch,"VI-NET RADIO",3);
    bold_text(p,pitch,18,77,L("RADIO STATIONS","РАДИОСТАНЦИИ"),2,muted);
    bold_text(p,pitch,532,77,L("NOW PLAYING","СЕЙЧАС ИГРАЕТ"),2,muted);
    unsigned rows=vinet_groups_rows(g,view_list);
    for(unsigned row=0;row<VINET_PLAYLIST_VISIBLE;row++){
        unsigned index=g->top+row,k;int i;if(!vinet_groups_row(g,view_list,index,&k,&i))break;
        int y=106+(int)row*39;bool selected=index==g->focus&&m->main_focus==VM_FOCUS_LIST;
        bool active=i>=0&&i==view_active&&playing;
        uint32_t color=active?playing_bg:selected?blue:panel;
        if(selected)framed(p,pitch,18,y,486,36,color,focus);else rounded(p,pitch,18,y,486,36,color);
        if(i<0){
            stroke(p,pitch,30,y+18,40,y+18,2,muted);
            if(g->open!=(int)k)stroke(p,pitch,35,y+13,35,y+23,2,muted);
            fit_text(p,pitch,50,y+4,vinet_group_name(ui_lang(),k),group_font(),350,fg);
            snprintf(line,sizeof(line),"%u%s",g->count[k],g->skipped[k]?"+":"");text(p,pitch,486-(int)text_width(line,2),y+5,line,2,g->load[k]?muted:warn);
        }else{
            fit_text(p,pitch,32,y+5,view_list->items[i].name,active?bold_font(2):font_for(2),430,fg);
            if(active){
                rect(p,pitch,471,y+13,5,10,green);
                for(int j=0;j<7;j++)rect(p,pitch,476+j,y+12-j/2,1,12+j,green);
                stroke(p,pitch,486,y+12,490,y+16,2,green);stroke(p,pitch,490,y+16,490,y+20,2,green);stroke(p,pitch,490,y+20,486,y+24,2,green);
            }
        }
    }
    if(rows>VINET_PLAYLIST_VISIBLE){
        int h=(int)(426*VINET_PLAYLIST_VISIBLE/rows);if(h<16)h=16;
        int y=106+(int)((426-h)*g->top/(rows-VINET_PLAYLIST_VISIBLE));
        rect(p,pitch,509,106,5,426,panel);rect(p,pitch,509,y,5,h,muted);
    }
    framed(p,pitch,532,105,411,172,panel,outline);
    const char *current=st==VINET_AUDIO_STOPPED?L("Select a station","Выберите станцию"):view_active_label&&view_active_label[0]?view_active_label:view_active>=0&&view_active<(int)view_list->count?view_list->items[view_active].name:"Radio";
    fit_text(p,pitch,550,113,current,bold_font(3),374,fg);
    const char *states[]={L("Stopped","Остановлено"),L("Connecting","Подключение"),L("Live","В прямом эфире"),L("Stopping","Остановка"),L("Station temporarily unavailable","Станция временно недоступна"),L("Reconnecting","Переподключение")};
    const char *label=st==VINET_AUDIO_BUFFERING?L("Connected. Buffering audio.","Подключено. Буферизация запаса."):st<6?states[st]:L("Station temporarily unavailable","Станция временно недоступна");
#ifdef VINET_HOST_HELP_LAYOUT
    if(st==VINET_AUDIO_BUFFERING)assert(text_width(label,2)<=357u);
#endif
    uint32_t status_color=playing?green:(st==VINET_AUDIO_ERROR||st==VINET_AUDIO_RECONNECTING)?warn:muted;
#ifdef VINET_UI_0615_RELEASE
    bool oom=st==VINET_AUDIO_ERROR&&(state&8192u);
    if(oom)label=L("Not enough memory","Недостаточно памяти");
#endif
    dot(p,pitch,554,155,4,status_color);text_font_clip(p,pitch,568,143,label,font_for(2),status_color,568,925);
#ifdef VINET_UI_0615_RELEASE
    if(oom)text_font_clip(p,pitch,550,184,L("For selected buffer size. Reduce it.","Для выбранного буфера. Уменьшите его."),font_for(2),warn,550,925);
#endif
    if(playing&&view_info.codec)text(p,pitch,568+(int)text_width(label,2)+18,143,view_info.codec==VINET_CODEC_MP3?"MP3":"AAC",2,green);
    rect(p,pitch,550,174,375,1,outline);
    if(playing&&view_info.title[0]){
        const char *split=strstr(view_info.title," - ");
        if(split&&split!=view_info.title&&split[3]){
            char artist[VINET_TITLE_CAP];size_t n=(size_t)(split-view_info.title);memcpy(artist,view_info.title,n);artist[n]=0;
            fit_text(p,pitch,550,184,artist,font_for(2),374,muted);
            fit_text(p,pitch,VINET_TRACK_X,VINET_TRACK_Y,split+3,font_for(3),VINET_TRACK_W,fg);
        }else fit_text(p,pitch,VINET_TRACK_X,VINET_TRACK_Y,view_info.title,font_for(3),VINET_TRACK_W,fg);
    }else if(playing)text(p,pitch,550,203,L("No track information","Нет данных о композиции"),2,muted);
    bool can_play=vinet_groups_selected(g,view_list)>=0;
    for(unsigned b=0;b<2;b++){
        int x=b?744:532;bool chosen=m->main_focus==(b?VM_FOCUS_STOP:VM_FOCUS_PLAY);
        framed(p,pitch,x,291,199,46,button_bg,chosen?focus:outline);
        uint32_t symbol=(b?st==VINET_AUDIO_STOPPED:!can_play)?muted:fg;
        if(b)rect(p,pitch,x+89,303,21,21,symbol);
        else for(int j=0;j<21;j++)rect(p,pitch,x+91+j,314-(10-j/2),1,21-j,symbol);
    }
#ifdef VINET_UI_067_RELEASE
    /* Keep the original status messages above the static advisory, even
       when all four are present. It is not an interactive control. */
#ifdef VINET_UI_0619_RELEASE
    for(unsigned b=0;b<2;b++){
        int x=b?744:532;bool chosen=m->main_focus==(b?VM_FOCUS_NEXT:VM_FOCUS_PREV);
        framed(p,pitch,x,345,199,46,button_bg,chosen?focus:outline);
        uint32_t symbol=(st==VINET_AUDIO_STOPPED||st==VINET_AUDIO_ERROR)?muted:fg;
        int cx=x+99,cy=368;
        rect(p,pitch,cx+(b?11:-14),cy-10,3,21,symbol);
        for(int j=0;j<20;j++)rect(p,pitch,cx+(b?j-10:9-j),cy-(10-j/2),1,21-j,symbol);
    }
    const char *warning=m->notice?vinet_notice(ui_lang(),m->notice):!log_ok?L("Log error","Ошибка лога"):view_load==VINET_LIST_ERROR?L("Playlist error","Ошибка списка"):NULL;
    if(!warning&&view_list->skipped&&g->open>=0){snprintf(line,sizeof(line),"%s: %u",L("Skipped","Пропущено"),view_list->skipped);warning=line;}
    if(warning)fit_text(p,pitch,532,393,warning,font_for(2),405,warn);
#else
    int warning_y=337;
    if(view_load==VINET_LIST_ERROR){text(p,pitch,532,warning_y,L("Playlist error","Ошибка списка"),2,warn);warning_y+=20;}
    if(view_list->skipped&&g->open>=0){snprintf(line,sizeof(line),"%s: %u",L("Skipped","Пропущено"),view_list->skipped);text(p,pitch,532,warning_y,line,2,warn);warning_y+=20;}
    if(!log_ok){text(p,pitch,532,warning_y,L("Log error","Ошибка лога"),2,warn);warning_y+=20;}
    if(m->notice)fit_text(p,pitch,532,warning_y,vinet_notice(ui_lang(),m->notice),font_for(2),405,warn);
#endif
    /* Align to the bottom of the station list, leaving the empty space
       between the playback controls and the note in normal operation. */
    framed(p,pitch,532,418,411,114,panel,outline);
    const char *advisory[]={
        L("If a popular station does not start","Если популярная радиостанция"),
        L("(especially AAC), try again later.","не запускается (особенно AAC),"),
        L("A temporarily unavailable stream","попробуйте позже. Недоступность"),
        L("is not an application error.","потока — не ошибка приложения.")
    };
    for(unsigned i=0;i<4;i++){
#ifdef VINET_HOST_HELP_LAYOUT
        assert(text_width(advisory[i],2)<=375u);
#endif
        text_font_clip(p,pitch,550,419+(int)i*22,advisory[i],font_for(2),muted,550,925);
    }
    const char *q=L("Questions? Visit the ","Есть вопросы? Посети раздел ");
    #ifdef VINET_HOST_HELP_LAYOUT
    assert(text_width(q,2)+font_width(bold_font(2),L("Help","справки"))+text_width(".",2)<=375);
    assert(text_width(L("Station temporarily unavailable","Станция временно недоступна"),2)<=357);
    #endif
    text(p,pitch,550,509,q,2,muted);
    bold_text(p,pitch,550+text_width(q,2),509,L("Help","справки"),2,muted);
    text(p,pitch,550+text_width(q,2)+font_width(bold_font(2),L("Help","справки")),509,".",2,muted);
#else
    if(view_load==VINET_LIST_ERROR)text(p,pitch,532,365,L("Playlist error","Ошибка списка"),2,warn);
    if(view_list->skipped&&g->open>=0){snprintf(line,sizeof(line),"%s: %u",L("Skipped","Пропущено"),view_list->skipped);text(p,pitch,532,394,line,2,warn);}
    if(!log_ok)text(p,pitch,532,422,L("Log error","Ошибка лога"),2,warn);
    if(m->notice)fit_text(p,pitch,532,459,vinet_notice(ui_lang(),m->notice),font_for(2),405,warn);
#endif

}
#endif
static void draw_playlist(uint32_t *p,unsigned pitch,bool log_ok,unsigned state){
    uint32_t bg=rgb(0x101720),panel=rgb(0x192430),fg=rgb(0xedf2f8),muted=rgb(0x91a3b6),green=rgb(0x69d4aa),blue=rgb(0x245574),warn=rgb(0xe4b54e);
    #ifdef VINET_MANAGER_UI
    if(light_theme()){bg=rgb(0xf0f3f6);panel=rgb(0xffffff);fg=rgb(0x202d3b);muted=rgb(0x687b8f);green=rgb(0x217d56);blue=rgb(0xd3e2f5);warn=rgb(0xa87312);}
#ifdef VINET_UI_060_RELEASE
    if(view_manager&&view_manager->mode==VM_STATS){draw_stats(p,pitch);return;}
#ifdef VINET_UI_061_RELEASE
    if(view_manager&&view_manager->mode==VM_HELP){draw_help(p,pitch);return;}
#endif
#endif
    if(view_manager&&view_manager->mode!=VM_MAIN){draw_manager(p,pitch,state,false);return;}
#ifdef VINET_UI_061_RELEASE
    if(view_manager){draw_main_061(p,pitch,log_ok,state);return;}
#endif
#endif
    const char *const states[]={L("STOPPED","ОСТАНОВЛЕНО"),L("STARTING","ПОДКЛЮЧЕНИЕ"),L("PLAYING","ЭФИР"),L("STOPPING","ОСТАНОВКА"),L("ERROR","ОШИБКА"),L("RECONNECTING","ПОВТОР СВЯЗИ")};
    unsigned st=state&255u;bool tone=state&256u,local=state&1024u,aac=state&2048u,record=state&4096u;
    char line[80],name[160];
    rect(p,pitch,0,0,VINET_WIDTH,VINET_HEIGHT,bg);
#ifdef VINET_UI_060_RELEASE
    header(p,pitch,"VI-NET RADIO",4);
    text(p,pitch,266,24,VINET_UI_VERSION,2,rgb(0xb8c2ce));
#else
    text(p,pitch,18,18,"VI-NET RADIO",4,fg);text(p,pitch,736,24,VINET_UI_VERSION,3,muted);
#endif
    rect(p,pitch,18,64,924,1,muted);
#ifdef VINET_MANAGER_UI
    if(view_manager){
        const VinetGroups *g=&view_manager->groups;
        unsigned total=0;for(unsigned k=0;k<vinet_group_count();k++)total+=g->count[k];
        snprintf(line,sizeof(line),"%s: %u",L("STATIONS","СТАНЦИИ"),total);text(p,pitch,20,78,line,3,fg);
        text(p,pitch,574,78,L("NOW PLAYING","СЕЙЧАС В ЭФИРЕ"),3,fg);
        unsigned rows=vinet_groups_rows(g,view_list);
        for(unsigned row=0;row<VINET_PLAYLIST_VISIBLE;row++){
            unsigned index=g->top+row,k;int i;if(!vinet_groups_row(g,view_list,index,&k,&i))break;
            int y=110+(int)row*40;bool selected=index==g->focus;
            bool playing=i>=0&&i==view_active&&st==2&&!tone&&!local&&!aac;
            rect(p,pitch,18,y,528,36,selected?blue:panel);
            if(i<0){
                text(p,pitch,30,y+10,g->open==(int)k?"-":"+",2,fg);
                text(p,pitch,56,y+10,vinet_group_name(ui_lang(),k),2,fg);
                snprintf(line,sizeof(line),"%u%s",g->count[k],g->skipped[k]?"+":"");text(p,pitch,478,y+10,line,2,g->load[k]?muted:warn);
            }else{
                if(playing)rect(p,pitch,18,y,5,36,green);
                display_name(name,sizeof(name),38,view_list->items[i].name);text(p,pitch,60,y+11,name,2,playing?green:fg);
            }
        }
        if(rows>VINET_PLAYLIST_VISIBLE){int h=(int)(360*VINET_PLAYLIST_VISIBLE/rows);int y=110+(int)((360-h)*g->top/(rows-VINET_PLAYLIST_VISIBLE));rect(p,pitch,551,110,4,360,panel);rect(p,pitch,551,y,4,h,muted);}
    }else
#endif
    {
        snprintf(line,sizeof(line),"STATIONS: %u",view_list->count);text(p,pitch,20,78,line,3,fg);
        text(p,pitch,574,78,"NOW PLAYING",3,fg);
        for(unsigned row=0;row<VINET_PLAYLIST_VISIBLE;row++){
            unsigned i=view_list->top+row;if(i>=view_list->count)break;
            const VinetStation *station=&view_list->items[i];int y=110+(int)row*40;
            bool selected=i==view_list->selected,playing=(int)i==view_active&&st==2&&!tone&&!local&&!aac;
            rect(p,pitch,18,y,528,36,selected?blue:panel);if(playing)rect(p,pitch,18,y,5,36,green);
            display_name(name,sizeof(name),39,station->name);text(p,pitch,50,y+11,name,2,playing?green:fg);
        }
        if(!view_list->count)text(p,pitch,30,125,"NO STATIONS",2,warn);
    }
    rect(p,pitch,574,110,368,208,panel);
    const char *current=aac?"LOCAL AAC":local?"LOCAL MP3":tone?"TEST TONE":record?"RECORD AAC TEST":view_active>=0&&view_active<(int)view_list->count?view_list->items[view_active].name:"RADIO";
    #ifdef VINET_MANAGER_UI
    if(!aac&&!local&&!tone&&!record&&view_active_label&&view_active_label[0])current=view_active_label;
#ifdef VINET_UI_060_RELEASE
    if(st==VINET_AUDIO_STOPPED)current=L("Select a station","Выберите станцию");
#endif
#endif
    display_name(name,sizeof(name),27,current);text(p,pitch,590,121,name,2,fg);
    bool radio_playing=st==VINET_AUDIO_PLAYING&&!tone&&!local&&!aac;
    if(radio_playing&&view_info.title[0]){
        const char *split=strstr(view_info.title," - ");
        if(split&&split!=view_info.title&&split[3]){
            char artist[VINET_TITLE_CAP];size_t n=(size_t)(split-view_info.title);
            memcpy(artist,view_info.title,n);artist[n]=0;
            display_name(name,sizeof(name),27,artist);text(p,pitch,590,149,name,2,muted);
            display_name(name,sizeof(name),27,split+3);text(p,pitch,590,170,name,2,fg);
        }else{
            display_name(name,sizeof(name),27,view_info.title);text(p,pitch,590,170,name,2,fg);
        }
    }else if(radio_playing)text(p,pitch,590,170,L("TRACK INFO UNAVAILABLE","НЕТ ДАННЫХ О ТРЕКЕ"),2,muted);
#ifdef VINET_UI_060_RELEASE
    snprintf(line,sizeof(line),"%s%s",st==VINET_AUDIO_BUFFERING?L("Buffering","Буферизация"):st<6?states[st]:L("ERROR","ОШИБКА"),radio_playing&&view_info.codec?(view_info.codec==VINET_CODEC_MP3?"  MP3":"  AAC"):"");
    text(p,pitch,590,210,line,3,st==2?green:(st==4||st==5)?warn:fg);
#else
    text(p,pitch,590,201,st==VINET_AUDIO_BUFFERING?L("Buffering","Буферизация"):st<6?states[st]:L("ERROR","ОШИБКА"),3,st==2?green:(st==4||st==5)?warn:fg);
    if(radio_playing&&view_info.codec){
        const char *codec=view_info.codec==VINET_CODEC_MP3?"MP3":"AAC";
        if(view_info.bitrate_kbps)snprintf(line,sizeof(line),"%s / ~%u KBPS",codec,view_info.bitrate_kbps);
        else snprintf(line,sizeof(line),"%s / -- KBPS",codec);
        text(p,pitch,590,244,line,2,muted);
        if(view_info.sample_rate&&view_info.channels)
            snprintf(line,sizeof(line),"%u.%02u KHZ / %u CH",view_info.sample_rate/1000,(view_info.sample_rate%1000)/10,view_info.channels);
        else snprintf(line,sizeof(line),"-- KHZ");
        text(p,pitch,590,267,line,2,muted);
    }else text(p,pitch,590,244,aac?"AAC / PCM 48 KHZ":local?"MP3 / PCM 48 KHZ":record?"HTTPS / AAC TEST":"PCM 48 KHZ",2,muted);
    text(p,pitch,590,292,state&512u?"UI: 20 FPS":"UI: 15 FPS",2,muted);
#endif
#ifdef VINET_MANAGER_UI
    if(view_manager){
        int i=vinet_groups_selected(&view_manager->groups,view_list);
        text(p,pitch,574,340,i>=0?L("X: PLAY STATION","X: ВОСПРОИЗВЕСТИ"):L("X: OPEN / CLOSE GROUP","X: ОТКРЫТЬ / ЗАКРЫТЬ"),2,muted);
    }else
#endif
    text(p,pitch,574,340,"X: PLAY SELECTED",2,muted);
#ifdef VINET_UI_060_RELEASE
    if(view_load==VINET_LIST_ERROR)text(p,pitch,574,382,L("Playlist error","Ошибка списка"),2,warn);
#else
    text(p,pitch,574,382,(view_load==VINET_LIST_USER||view_load==VINET_LIST_RECOVERED)?L("USER PLAYLIST","СПИСОК ПОЛЬЗОВАТЕЛЯ"):view_load==VINET_LIST_SAVED_DEFAULT?L("PLAYLIST SAVED","СПИСОК СОХРАНЕН"):view_load==VINET_LIST_DEFAULT_ONLY?L("BUILT-IN PLAYLIST","ВСТРОЕННЫЙ СПИСОК"):L("PLAYLIST ERROR","ОШИБКА СПИСКА"),2,view_load?muted:warn);
#endif
    if(view_list->skipped
#ifdef VINET_MANAGER_UI
        && (!view_manager||view_manager->groups.open>=0)
#endif
    ){snprintf(line,sizeof(line),"%s: %u",L("SKIPPED","ПРОПУЩЕНО"),view_list->skipped);text(p,pitch,574,410,line,2,warn);}
    if(!log_ok)text(p,pitch,574,440,L("LOG ERROR","ОШИБКА ЛОГА"),2,warn);
    #ifdef VINET_MANAGER_UI
    if(view_manager&&view_manager->notice){display_name(name,sizeof(name),30,vinet_notice(ui_lang(),view_manager->notice));text(p,pitch,574,462,name,2,warn);}
#endif
    rect(p,pitch,18,483,924,1,muted);
    text(p,pitch,18,491,L("UP/DOWN: SELECT  X: OPEN / PLAY  SQUARE: STOP  O: CLOSE GROUP","ВВЕРХ/ВНИЗ: ВЫБОР  X: ОТКРЫТЬ / СТАРТ  КВАДРАТ: СТОП  O: СВЕРНУТЬ"),2,fg);
#ifdef VINET_MANAGER_UI
    text(p,pitch,18,517,L("START: PLAY / STOP     TRIANGLE: STATISTICS     SELECT: SETTINGS","START: СТАРТ / СТОП     ТРЕУГОЛЬНИК: СТАТИСТИКА     SELECT: НАСТРОЙКИ"),2,muted);
#else
    #if defined(VINET_POWER_PROBE) && !defined(VINET_REPEAT_ADOPT_PROBE)
    text(p,pitch,18,520,"L: LOCAL AAC   SELECT: RECORD AAC / HTTPS   START: SCREEN OFF",2,muted);
#else
    text(p,pitch,18,520,"L: LOCAL AAC    SELECT: RECORD AAC / HTTPS",2,muted);
#endif
#endif
}
#endif
void diagnostic_draw_system(uint32_t *p, unsigned pitch, bool startup_log_ok,
                            unsigned audio_state, unsigned generation)
{
    if (!p || pitch < VINET_WIDTH || pitch > 2048u) return;
#ifdef VINET_BG_CLIENT
    if(view_list){draw_playlist(p,pitch,startup_log_ok,audio_state);return;}
#endif
    const uint32_t bg=rgb(0x101720), panel=rgb(0x192430), fg=rgb(0xedf2f8),
                   sub=rgb(0x91a3b6), green=rgb(0x69d4aa), warn=rgb(0xe4b54e);
    char line[48];
    rect(p,pitch,0,0,VINET_WIDTH,VINET_HEIGHT,bg);
    rect(p,pitch,44,46,8,42,green);
    text(p,pitch,70,50,"VI-NET RADIO",5,fg);
#ifdef VINET_BG_CLIENT
#ifdef VINET_MANAGER_UI
    text(p,pitch,70,116,VINET_UI_VERSION "  /  HTTP(S) MP3 + AAC",3,sub);
#else
#ifdef VINET_REPEAT_ADOPT_PROBE
    text(p,pitch,70,116,"0.4.14 / HTTP(S) MP3 + AAC",3,sub);
#elif defined(VINET_LOCAL_ADOPT_PROBE)
    text(p,pitch,70,116,"0.4.12 / HTTP(S) MP3 + AAC",3,sub);
#elif defined(VINET_BGM_RECOVERY_PROBE)
    text(p,pitch,70,116,"0.4.11 / HTTP(S) MP3 + AAC",3,sub);
#elif defined(VINET_POWER_PROBE)
    text(p,pitch,70,116,"0.4.10 / HTTP(S) MP3 + AAC",3,sub);
#else
    text(p,pitch,70,116,"0.4.9  /  HTTP(S) MP3 + AAC",3,sub);
#endif
#endif
#else
    text(p,pitch,70,116,"0.2.8  /  AUDIO ROUTING TEST",3,sub);
#endif
    rect(p,pitch,44,166,872,232,panel);
    text(p,pitch,72,190,"SYSTEM BUDGET: OK",4,green);
    text(p,pitch,72,238,startup_log_ok ? "START LOG: OK" : "START LOG: ERROR",3,
         startup_log_ok ? green : warn);
    static const char *const states[]={"STOPPED","STARTING","PLAYING","STOPPING","ERROR","RECONNECTING"};
#ifdef VINET_BG_CLIENT
    const char *profile=(audio_state&1024u)?"LOCAL MP3":(audio_state&256u)?"TONE":"HTTP MP3";
#else
    const char *profile=(audio_state&256u)?"MAIN":"BGM";
#endif
    bool fast=(audio_state&512u)!=0;
    audio_state&=255u;
    snprintf(line,sizeof(line),"%s: %s  /  VIEWS: %u",profile,audio_state<6?states[audio_state]:"ERROR",generation);
    text(p,pitch,72,288,line,3,fg);
    text(p,pitch,72,340,fast?"UI TARGET: 20 FPS  /  PCM 48 KHZ":"UI TARGET: 15 FPS  /  PCM 48 KHZ",3,sub);
    rect(p,pitch,44,432,872,1,rgb(0x344150));
#ifdef VINET_BG_CLIENT
    text(p,pitch,70,460,"X: RADIO   SQUARE: STOP",3,fg);
    text(p,pitch,70,502,"TRIANGLE: TONE   R: LOCAL MP3   CIRCLE: FPS",2,sub);
#else
    text(p,pitch,70,460,"X: BGM   SQUARE: STOP",3,fg);
    text(p,pitch,70,502,"TRIANGLE: MAIN   CIRCLE: FPS   PS: SWITCH",2,sub);
#endif
}

#if defined(VINET_UI_065_RELEASE) && defined(__ARM_NEON)
/* Aligned linear bursts, no per-row sceClibMemcpy import calls. Do not
   touch stride padding or read the shared destination. */
static void copy_pixels_neon(uint32_t *dst,const uint32_t *src,size_t count){
    for(size_t i=0;i<count;i+=16){
        uint32x4_t a=vld1q_u32(src+i),b=vld1q_u32(src+i+4);
        uint32x4_t c=vld1q_u32(src+i+8),d=vld1q_u32(src+i+12);
        vst1q_u32(dst+i,a);vst1q_u32(dst+i+4,b);
        vst1q_u32(dst+i+8,c);vst1q_u32(dst+i+12,d);
    }
}
#endif
bool diagnostic_copy_system(uint32_t *dst,unsigned pitch,const uint32_t *src)
{
    if(!dst || !src || pitch<VINET_WIDTH || pitch>2048u)return false;
#if defined(VINET_UI_065_RELEASE) && defined(__ARM_NEON)
    if(!(((uintptr_t)dst|(uintptr_t)src|((uintptr_t)pitch*sizeof(uint32_t)))&15u)){
        if(pitch==VINET_WIDTH)copy_pixels_neon(dst,src,(size_t)VINET_WIDTH*VINET_HEIGHT);
        else for(unsigned y=0;y<VINET_HEIGHT;++y)
            copy_pixels_neon(dst+(size_t)y*pitch,src+(size_t)y*VINET_WIDTH,VINET_WIDTH);
        return true;
    }
#endif
    if(pitch==VINET_WIDTH)memcpy(dst,src,(size_t)VINET_WIDTH*VINET_HEIGHT*sizeof(uint32_t));
    else for(unsigned y=0;y<VINET_HEIGHT;++y)
        memcpy(dst+(size_t)y*pitch,src+(size_t)y*VINET_WIDTH,VINET_WIDTH*sizeof(uint32_t));
    return true;
}
