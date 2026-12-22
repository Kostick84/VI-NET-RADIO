#include "settings.h"
#include <stdio.h>
#include <string.h>
void vinet_settings_defaults(VinetSettings *s){
    *s=(VinetSettings){.touch_enabled=1,.compressed_buffer_kib=256,.reconnect_attempts=-1
#ifdef VINET_UI_0615_RELEASE
        ,.reconnect_seconds=3
#endif
    };
}
static bool number(const char *v,int *out){
    if(!strcmp(v,"-1")){*out=-1;return true;}
    if(!*v)return false;
    int n=0;for(;*v;v++){if(*v<'0'||*v>'9'||n>2048)return false;n=n*10+(*v-'0');}
    *out=n;return true;
}
bool vinet_settings_parse(VinetSettings *s,const char *data,size_t len){
    VinetSettings t;vinet_settings_defaults(&t);
    if(!s||!data||len>8192||memchr(data,0,len))return false;
    size_t i=len>=3&&!memcmp(data,"\xef\xbb\xbf",3)?3:0;unsigned section=0;bool version=false,touch_configured=false;
    while(i<len){
        size_t a=i;while(i<len&&data[i]!='\n')i++;size_t b=i;if(i<len)i++;
        while(a<b&&(data[a]==' '||data[a]=='\t'))a++;
        while(b>a&&(data[b-1]==' '||data[b-1]=='\t'||data[b-1]=='\r'))b--;
        if(a==b||data[a]==';'||data[a]=='#')continue;
        if(data[a]=='['){section=(b-a==9&&!memcmp(data+a,"[general]",9))?1:(b-a==9&&!memcmp(data+a,"[network]",9))?2:0;continue;}
        const char *eq=memchr(data+a,'=',b-a);if(!eq)continue;
        size_t k=(size_t)(eq-data),v=k+1;while(k>a&&(data[k-1]==' '||data[k-1]=='\t'))k--;
        while(v<b&&(data[v]==' '||data[v]=='\t'))v++;
        if(b-v>=VINET_URL_CAP)continue;
        char value[VINET_URL_CAP];memcpy(value,data+v,b-v);value[b-v]=0;int x=0;
        #define KEY(str) (k-a==sizeof(str)-1&&!memcmp(data+a,str,sizeof(str)-1))
        if(section==1){
            if(KEY("config_version")){if(strcmp(value,"1"))return false;version=true;}
            if(KEY("language")){if(!strcmp(value,"ru"))t.language=VLANG_RU;else if(!strcmp(value,"en"))t.language=VLANG_EN;else t.language=VLANG_AUTO;}
            if(KEY("last_group")&&number(value,&x)&&x>=0&&x<(int)VINET_GROUP_MAX)t.last_group=(unsigned)x;
            if(KEY("last_group_file")&&strlen(value)<sizeof(t.last_group_file))strcpy(t.last_group_file,value);
            if(KEY("theme")){if(!strcmp(value,"light"))t.light=1;else if(!strcmp(value,"dark"))t.light=0;}
            if(KEY("touch_configured")&&!strcmp(value,"1"))touch_configured=true;
#ifdef VINET_UI_0622_RELEASE
#ifdef VINET_UI_0623_RELEASE
            if(KEY("show_clock")&&number(value,&x)&&(x==0||x==1))t.show_clock=(unsigned)x;
#endif
            if(KEY("quick_control")&&number(value,&x)&&(x==0||x==1))t.quick_control=(unsigned)x;
#endif
            if(KEY("touch_enabled")&&number(value,&x)&&(x==0||x==1))t.touch_enabled=(unsigned)x;
            if(KEY("last_station_url")&&(!*value||vinet_url_type(value,sizeof(value))))memcpy(t.last_station_url,value,strlen(value)+1);
        }else if(section==2){
#ifdef VINET_UI_0615_RELEASE
            if(KEY("compressed_buffer_kib")&&number(value,&x)&&(x==64||x==128||x==256||x==512||x==1024||x==2048))t.compressed_buffer_kib=x==64?128:
#ifdef VINET_UI_0617_RELEASE
                x==2048?512:
#endif
                (unsigned)x;
            if(KEY("reconnect_seconds")&&number(value,&x)&&(x==3||x==5||x==10))t.reconnect_seconds=(unsigned)x;
#else
            if(KEY("compressed_buffer_kib")&&number(value,&x)&&(x==64||x==128||x==256||x==512||x==1024))t.compressed_buffer_kib=x<=128?128:x>=512?512:256;
#endif
            if(KEY("reconnect_attempts")&&number(value,&x)&&(x==-1||x==0||x==3||x==5||x==10))t.reconnect_attempts=x;
        }
        #undef KEY
    }
    if(!version)return false;
    if(!touch_configured)t.touch_enabled=1; /* migrate the unused setting from older versions */
    *s=t;return true;
}
int vinet_settings_format(const VinetSettings *s,char *data,size_t cap){
    if(!s||!data||!cap||!memchr(s->last_station_url,0,sizeof(s->last_station_url))||
       (*s->last_station_url&&!vinet_url_type(s->last_station_url,sizeof(s->last_station_url))))return -1;
#ifdef VINET_UI_0617_RELEASE
    if(s->compressed_buffer_kib!=128&&s->compressed_buffer_kib!=256&&
       s->compressed_buffer_kib!=512&&s->compressed_buffer_kib!=1024)return -1;
#endif
#ifdef VINET_UI_0622_RELEASE
    if(s->quick_control>1)return -1;
#ifdef VINET_UI_0623_RELEASE
    if(s->show_clock>1)return -1;
#endif
#endif
    int n=snprintf(data,cap,"[general]\nconfig_version=1\ntheme=%s\ntouch_enabled=%u\ntouch_configured=1\n"
#ifdef VINET_UI_0622_RELEASE
       "quick_control=%u\n"
#ifdef VINET_UI_0623_RELEASE
       "show_clock=%u\n"
#endif
#endif
       "language=%s\nlast_group=%u\nlast_group_file=%s\nlast_station_url=%s\n\n[network]\ncompressed_buffer_kib=%u\nreconnect_attempts=%d\n",
       s->light?"light":"dark",s->touch_enabled,
#ifdef VINET_UI_0622_RELEASE
       s->quick_control,
#ifdef VINET_UI_0623_RELEASE
       s->show_clock,
#endif
#endif
       s->language==VLANG_RU?"ru":s->language==VLANG_EN?"en":"auto",s->last_group,s->last_group_file,s->last_station_url,s->compressed_buffer_kib,s->reconnect_attempts);
#ifdef VINET_UI_0615_RELEASE
    if(n<0||(size_t)n>=cap)return -1;
    int more=snprintf(data+n,cap-(size_t)n,"reconnect_seconds=%u\n",s->reconnect_seconds);
    if(more<0||(size_t)more>=cap-(size_t)n)return -1;
    n+=more;
#endif
    return n>=0&&(size_t)n<cap?n:-1;
}
