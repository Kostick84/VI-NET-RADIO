#include "groups.h"
#include "settings.h"
#include "store.h"
#include <psp2/io/fcntl.h>
#include <psp2/io/stat.h>
#include <string.h>
#include <stdio.h>
static char file_data[VINET_PLAYLIST_BYTES+1];
static VinetPlaylist candidate;
static const char *const paths[VG_COUNT]={VINET_PLAYLIST_USER,VINET_RECORD_USER,VINET_CUSTOM_USER
#ifdef VINET_UI_068_RELEASE
    ,VINET_DFM_USER
#endif
};
static const char *const defaults[VG_COUNT]={VINET_PLAYLIST_DEFAULT,VINET_RECORD_DEFAULT,
#ifdef VINET_UI_0612_RELEASE
    VINET_CUSTOM_DEFAULT
#else
    NULL
#endif
#ifdef VINET_UI_068_RELEASE
    ,VINET_DFM_DEFAULT
#endif
};
VinetListLoad vinet_playlist_load_group(VinetPlaylist *p,unsigned group){
    if(!p||group>=vinet_group_count())return VINET_LIST_ERROR;
    memset(p,0,sizeof(*p));p->group=group;bool recovered=false;
    char external[sizeof(VINET_GROUP_DIR)+VINET_GROUP_FILE_CAP];
    if(group>=VG_COUNT){
        snprintf(external,sizeof(external),"%s%s",VINET_GROUP_DIR,vinet_group_file(group));
        int bytes=vinet_store_read(external,file_data,sizeof(file_data),NULL);
        if(bytes<0)return VINET_LIST_ERROR;
        bool ok=vinet_playlist_parse(p,file_data,(size_t)bytes);
        /* Also accept plain URL-only M3U; never execute playlist directives. */
        if(!ok&&bytes>0&&(size_t)bytes+8<VINET_PLAYLIST_BYTES&&!memchr(file_data,0,(size_t)bytes)){
            memmove(file_data+8,file_data,(size_t)bytes);memcpy(file_data,"#EXTM3U\n",8);
            ok=vinet_playlist_parse(p,file_data,(size_t)bytes+8)&&p->count>0;
        }
        p->group=group;return ok?VINET_LIST_USER:VINET_LIST_ERROR;
    }
    const char *path=paths[group];
    int n=vinet_store_read(path,file_data,sizeof(file_data),&recovered);
    if(n>=0){bool ok=vinet_playlist_parse(p,file_data,(size_t)n);p->group=group;return ok?(recovered?VINET_LIST_RECOVERED:VINET_LIST_USER):VINET_LIST_ERROR;}
    if(n==-2)return VINET_LIST_ERROR;
    if(defaults[group])n=vinet_store_read(defaults[group],file_data,sizeof(file_data),NULL);
    else {memcpy(file_data,"#EXTM3U\n",9);n=8;}
    if(n<0||!vinet_playlist_parse(p,file_data,(size_t)n)){p->group=group;return VINET_LIST_ERROR;}
    p->group=group;
    SceUID fd=sceIoOpen(path,SCE_O_WRONLY|SCE_O_CREAT|SCE_O_EXCL,0666);
    if(fd<0)return VINET_LIST_DEFAULT_ONLY;
    int wr=sceIoWrite(fd,file_data,(unsigned)n),close=sceIoClose(fd);
    if(wr!=n||close<0){sceIoRemove(path);return VINET_LIST_DEFAULT_ONLY;}
    return VINET_LIST_SAVED_DEFAULT;
}
VinetListLoad vinet_playlist_load(VinetPlaylist *p){return vinet_playlist_load_group(p,VG_RUSSIAN);}
unsigned vinet_playlist_search_all(const char *query,VinetSearchHit *out,unsigned cap){
    unsigned n=0;
    if(!query||!out)return 0;
    for(unsigned group=0;group<vinet_group_count()&&n<cap;group++){
        if(vinet_playlist_load_group(&candidate,group)==VINET_LIST_ERROR)continue;
        for(unsigned i=0;i<candidate.count&&n<cap;i++)if(vinet_playlist_match(candidate.items[i].name,query)){
            out[n].group=group;out[n].index=i;memcpy(out[n].name,candidate.items[i].name,VINET_NAME_CAP);n++;
        }
    }
    return n;
}
static VinetEditResult save(VinetPlaylist *p){
    int n=vinet_playlist_format(&candidate,file_data,sizeof(file_data));
    if(n<0||candidate.group>=VG_COUNT)return VINET_EDIT_INVALID;
    if(!vinet_store_replace(paths[candidate.group],file_data,(size_t)n))return VINET_EDIT_IO;
    *p=candidate;return VINET_EDIT_OK;
}
VinetEditResult vinet_playlist_update(VinetPlaylist *p,int index,const char *name,const char *url){
    if(!p||p->group>=VG_COUNT||p->skipped||p->count>VINET_PLAYLIST_MAX)return VINET_EDIT_READ_ONLY;
    if(index>=0&&(unsigned)index>=p->count)return VINET_EDIT_INVALID;
    if(index<0&&p->count>=VINET_PLAYLIST_MAX)return VINET_EDIT_FULL;
    VinetStation station;VinetEditResult r=vinet_station_make(&station,name,url);if(r)return r;
    for(unsigned i=0;i<p->count;i++)if((int)i!=index&&!strcmp(p->items[i].url,station.url))return VINET_EDIT_DUPLICATE;
    candidate=*p;unsigned i=index<0?candidate.count++:(unsigned)index;
    candidate.items[i]=station;vinet_playlist_select(&candidate,i);
    return save(p);
}
VinetEditResult vinet_playlist_delete(VinetPlaylist *p,unsigned index){
    if(!p||p->group>=VG_COUNT||p->skipped||p->count>VINET_PLAYLIST_MAX)return VINET_EDIT_READ_ONLY;
    if(index>=p->count)return VINET_EDIT_INVALID;
    candidate=*p;memmove(candidate.items+index,candidate.items+index+1,(candidate.count-index-1)*sizeof(VinetStation));
    memset(&candidate.items[--candidate.count],0,sizeof(VinetStation));
    candidate.selected=candidate.top=0;vinet_playlist_select(&candidate,index);
    return save(p);
}
static bool settings_new;
bool vinet_settings_new_file(void){return settings_new;}
bool vinet_settings_load(VinetSettings *s){
    vinet_settings_defaults(s);
    int n=vinet_store_read(VINET_SETTINGS_PATH,file_data,8193,NULL);
    settings_new=n==-1;
    return settings_new||(n>=0&&vinet_settings_parse(s,file_data,(size_t)n));
}
bool vinet_settings_save(const VinetSettings *s){
    int n=vinet_settings_format(s,file_data,8193);
    return n>=0&&vinet_store_replace(VINET_SETTINGS_PATH,file_data,(size_t)n);
}
