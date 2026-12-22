#include "playlist.h"
#include <string.h>
/* Parse an extended M3U without in-place mutation. Skip malformed entries
   rather than truncating URLs. The parser preserves UTF-8 bytes in names;
   the current ASCII diagnostic renderer is deliberately temporary. */
static bool utf8(const unsigned char *s,size_t n){
    for(size_t i=0;i<n;){
        unsigned c=s[i++];
        if(c<0x80){if(c<32||c==127)return false;continue;}
        unsigned len;uint32_t v,min;
        if(c>=0xc2&&c<=0xdf){len=1;v=c&31;min=0x80;}
        else if(c>=0xe0&&c<=0xef){len=2;v=c&15;min=0x800;}
        else if(c>=0xf0&&c<=0xf4){len=3;v=c&7;min=0x10000;}
        else return false;
        if(n-i<len)return false;
        while(len--){unsigned b=s[i++];if((b&0xc0)!=0x80)return false;v=(v<<6)|(b&63);}
        if(v<min||v>0x10ffff||(v>=0xd800&&v<=0xdfff))return false;
    }return true;
}
bool vinet_playlist_parse(VinetPlaylist *p,const char *data,size_t size){
    if(!p)return false;
    memset(p,0,sizeof(*p));
    if(!data||size>VINET_PLAYLIST_BYTES||memchr(data,0,size))return false;
    size_t pos=(size>=3&&!memcmp(data,"\xef\xbb\xbf",3))?3:0;
    char name[VINET_NAME_CAP]={0};bool header=false;
    while(pos<size){
        const char *a=data+pos,*b=a;
        while(pos<size&&data[pos]!='\n'){pos++;b++;}
        if(pos<size)pos++;
        while(a<b&&(*a==' '||*a=='\t'))a++;
        while(b>a&&(b[-1]=='\r'||b[-1]==' '||b[-1]=='\t'))b--;
        size_t n=(size_t)(b-a);if(!n)continue;
        if(!header){if(n==7&&!memcmp(a,"#EXTM3U",7)){header=true;continue;}return false;}
        if(n>=8&&!memcmp(a,"#EXTINF:",8)){
            name[0]=0;const char *comma=memchr(a,',',n);
            if(comma){
                const char *s=comma+1;while(s<b&&(*s==' '||*s=='\t'))s++;
                size_t len=(size_t)(b-s);
                if(len&&len<VINET_NAME_CAP&&utf8((const unsigned char*)s,len)){memcpy(name,s,len);name[len]=0;}
            }
            continue;
        }
        if(*a=='#')continue; /* VLC options etc. never executed. */
        if(n>=VINET_URL_CAP||p->count>=VINET_PLAYLIST_MAX){p->skipped++;name[0]=0;continue;}
        char url[VINET_URL_CAP];memcpy(url,a,n);url[n]=0;
        unsigned type=vinet_url_type(url,sizeof(url));
        if(!type){p->skipped++;name[0]=0;continue;}
        VinetStation *s=&p->items[p->count++];
        memcpy(s->url,url,n+1);s->type=type;
        if(name[0])memcpy(s->name,name,strlen(name)+1);
        else {const char *host=url+(type==1?7:8);size_t l=strcspn(host,"/?#");if(l>=VINET_NAME_CAP)l=VINET_NAME_CAP-1;memcpy(s->name,host,l);s->name[l]=0;}
        name[0]=0;
    }
    return header;
}
int vinet_playlist_find(const VinetPlaylist *p,const char *url){
    if(!p||!url||!*url)return -1;
    for(unsigned i=0;i<p->count;i++)if(!strcmp(p->items[i].url,url))return (int)i;
    return -1;
}
void vinet_playlist_select(VinetPlaylist *p,unsigned index){
    if(!p||!p->count)return;
    if(index>=p->count)index=p->count-1;
    p->selected=index;
    if(index<p->top)p->top=index;
    if(index>=p->top+VINET_PLAYLIST_VISIBLE)p->top=index-VINET_PLAYLIST_VISIBLE+1;
}
bool vinet_playlist_move(VinetPlaylist *p,int delta){
    if(!p||!p->count)return false;
    unsigned old=p->selected;
    if(delta<0&&old)vinet_playlist_select(p,old-1);
    else if(delta>0&&old+1<p->count)vinet_playlist_select(p,old+1);
    return p->selected!=old;
}

#include "utf8.h"
#include <stdio.h>
VinetEditResult vinet_station_make(VinetStation *s,const char *name,const char *url){
    if(!s||!name||!url)return VINET_EDIT_INVALID;
    size_t n=0,u=0;while(n<VINET_NAME_CAP&&name[n])n++;while(u<VINET_URL_CAP&&url[u])u++;
    if(!n||n>=VINET_NAME_CAP||u>=VINET_URL_CAP||!utf8((const unsigned char*)name,n))return VINET_EDIT_INVALID;
    while(n&&name[n-1]==' ')n--;
    while(n&&*name==' '){name++;n--;}
    unsigned type=vinet_url_type(url,VINET_URL_CAP);
    if(!n||!type)return VINET_EDIT_INVALID;
    *s=(VinetStation){.type=type};memcpy(s->name,name,n);memcpy(s->url,url,u+1);
    return VINET_EDIT_OK;
}
static uint32_t fold(uint32_t c){
    if(c>='A'&&c<='Z')return c+32;
    if(c>=0x410&&c<=0x42f)return c+32;
    return c==0x401?0x451:c;
}
bool vinet_playlist_match(const char *name,const char *query){
    if(!name||!query)return false;
    size_t qlen=strlen(query),len=strlen(name);
    if(!qlen)return true;
    for(size_t i=0;i<len;){
        size_t a=i,b=0;uint32_t x,y;
        while(a<len&&b<qlen){
            a+=vinet_utf8_next((const uint8_t*)name+a,len-a,&x);
            b+=vinet_utf8_next((const uint8_t*)query+b,qlen-b,&y);
            if(fold(x)!=fold(y)){b=0;break;}
        }
        if(b==qlen)return true;
        i+=vinet_utf8_next((const uint8_t*)name+i,len-i,&x);
    }
    return false;
}
int vinet_playlist_format(const VinetPlaylist *p,char *data,size_t cap){
    if(!p||!data||cap<9||p->count>VINET_PLAYLIST_MAX||p->skipped)return -1;
    memcpy(data,"#EXTM3U\n",9);size_t pos=8;
    for(unsigned i=0;i<p->count;i++){
        const VinetStation *s=&p->items[i];VinetStation check;
        if(vinet_station_make(&check,s->name,s->url)!=VINET_EDIT_OK)return -1;
        int n=snprintf(data+pos,cap-pos,"#EXTINF:-1,%s\n%s\n",s->name,s->url);
        if(n<0||(size_t)n>=cap-pos)return -1;
        pos+=(size_t)n;
    }
    return (int)pos;
}
