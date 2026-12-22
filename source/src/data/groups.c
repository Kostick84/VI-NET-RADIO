#include "groups.h"
#include <string.h>
#include <strings.h>
#ifdef VINET_UI_063_RELEASE
#include <psp2/io/dirent.h>
#include <psp2/io/stat.h>
#endif
static unsigned catalog_count=VG_COUNT;
static char files[VINET_GROUP_MAX-VG_COUNT][VINET_GROUP_FILE_CAP];
static char names[VINET_GROUP_MAX-VG_COUNT][VINET_GROUP_FILE_CAP];
unsigned vinet_group_count(void){return catalog_count;}
const char *vinet_group_file(unsigned k){
#ifdef VINET_UI_068_RELEASE
    if(k==VG_DFM)return VINET_DFM_FILE;
#endif
    return k>=VG_COUNT&&k<catalog_count?files[k-VG_COUNT]:"";
}
const char *vinet_group_external_name(unsigned k){return k>=VG_COUNT&&k<catalog_count?names[k-VG_COUNT]:"?";}
int vinet_group_find_file(const char *file){
#ifdef VINET_UI_068_RELEASE
    if(!strcasecmp(file,VINET_DFM_FILE))return VG_DFM;
#endif
    for(unsigned k=VG_COUNT;k<catalog_count;k++)if(!strcasecmp(file,vinet_group_file(k)))return (int)k;
    return -1;
}
static void discover(void){
    catalog_count=VG_COUNT;
#ifdef VINET_UI_063_RELEASE
    SceUID fd=sceIoDopen(VINET_GROUP_DIR);if(fd<0)return;
    SceIoDirent e;
    for(;;){
        memset(&e,0,sizeof(e));if(sceIoDread(fd,&e)<=0)break;
        if(!SCE_S_ISREG(e.d_stat.st_mode)||!memchr(e.d_name,0,sizeof(e.d_name))||e.d_name[0]=='.')continue;
        const char *f=e.d_name,*ext=strrchr(f,'.');size_t len=strlen(f);
        if(!ext||ext==f||len>=VINET_GROUP_FILE_CAP||(strcasecmp(ext,".m3u")&&strcasecmp(ext,".m3u8")))continue;
        if(!strcasecmp(f,"playlist.m3u")||!strcasecmp(f,"record_radio.m3u")||!strcasecmp(f,"custom.m3u"))continue;
        bool safe=true;for(size_t i=0;i<len;i++)if((unsigned char)f[i]<32||f[i]=='/'||f[i]=='\\'||f[i]==':')safe=false;
        if(!safe||vinet_group_find_file(f)>=0)continue;
        unsigned n=catalog_count-VG_COUNT,i=0;
        while(i<n&&strcasecmp(files[i],f)<0)i++;
        if(i>=VINET_GROUP_MAX-VG_COUNT)continue;
        if(n<VINET_GROUP_MAX-VG_COUNT){n++;catalog_count++;}
        for(unsigned j=n-1;j>i;j--){memcpy(files[j],files[j-1],sizeof(files[j]));memcpy(names[j],names[j-1],sizeof(names[j]));}
        strcpy(files[i],f);memcpy(names[i],f,(size_t)(ext-f));names[i][ext-f]=0;
    }
    sceIoDclose(fd);
#endif
}
unsigned vinet_groups_rows(const VinetGroups *g,const VinetPlaylist *p){return vinet_group_count()+((g->open>=0&&g->open<(int)vinet_group_count())?p->count:0);}
bool vinet_groups_row(const VinetGroups *g,const VinetPlaylist *p,unsigned row,unsigned *group,int *index){
    for(unsigned pos=0;pos<vinet_group_count();pos++){
        unsigned k=vinet_group_at_position(pos);
        if(!row){*group=k;*index=-1;return true;}row--;
        if(g->open==(int)k){if(row<p->count){*group=k;*index=(int)row;return true;}row-=p->count;}
    }return false;
}
static void focus(VinetGroups *g,VinetPlaylist *p,unsigned row){
    unsigned n=vinet_groups_rows(g,p);if(row>=n)row=n-1;g->focus=row;
    if(g->top>row)g->top=row;
    if(row>=g->top+VINET_PLAYLIST_VISIBLE)g->top=row-VINET_PLAYLIST_VISIBLE+1;
    unsigned max_top=n>VINET_PLAYLIST_VISIBLE?n-VINET_PLAYLIST_VISIBLE:0;
    if(g->top>max_top)g->top=max_top;
    unsigned k;int i;if(vinet_groups_row(g,p,row,&k,&i)&&i>=0)vinet_playlist_select(p,(unsigned)i);
}
void vinet_groups_init(VinetGroups *g,VinetPlaylist *p){
    memset(g,0,sizeof(*g));g->open=-1;discover();
    for(unsigned k=0;k<vinet_group_count();k++){g->load[k]=vinet_playlist_load_group(p,k);g->count[k]=p->count;g->skipped[k]=p->skipped;}
    memset(p,0,sizeof(*p));
}
bool vinet_groups_open(VinetGroups *g,VinetPlaylist *p,unsigned group){
    if(group>=vinet_group_count())return false;
    g->load[group]=vinet_playlist_load_group(p,group);g->count[group]=p->count;g->skipped[group]=p->skipped;
    g->open=(int)group;g->top=0;focus(g,p,vinet_group_position(group));return g->load[group]!=VINET_LIST_ERROR;
}
void vinet_groups_close(VinetGroups *g,VinetPlaylist *p){
    unsigned row=g->open>=0?vinet_group_position((unsigned)g->open):g->focus;
    g->open=-1;g->top=0;focus(g,p,row);
}
bool vinet_groups_scroll(VinetGroups *g,VinetPlaylist *p,int rows){
    unsigned n=vinet_groups_rows(g,p),max_top=n>VINET_PLAYLIST_VISIBLE?n-VINET_PLAYLIST_VISIBLE:0;
    int target=(int)g->top+rows;
    if(target<0)target=0;
    if((unsigned)target>max_top)target=(int)max_top;
    if(g->top==(unsigned)target)return false;
    g->top=(unsigned)target;
    unsigned row=g->focus;
    if(row<g->top)row=g->top;
    if(row>=g->top+VINET_PLAYLIST_VISIBLE)row=g->top+VINET_PLAYLIST_VISIBLE-1;
    focus(g,p,row);
    return true;
}
bool vinet_groups_move(VinetGroups *g,VinetPlaylist *p,int delta){
    unsigned row=g->focus;if(delta<0&&row)row--;if(delta>0&&row+1<vinet_groups_rows(g,p))row++;
    if(row==g->focus)return false;
    focus(g,p,row);return true;
}
bool vinet_groups_toggle_header(VinetGroups *g,VinetPlaylist *p){
    unsigned k;int i;if(!vinet_groups_row(g,p,g->focus,&k,&i)||i>=0)return false;
    if(g->open==(int)k)vinet_groups_close(g,p);else vinet_groups_open(g,p,k);
    return true;
}
bool vinet_groups_select(VinetGroups *g,VinetPlaylist *p,unsigned group,unsigned index){
    if(group>=vinet_group_count())return false;
    if(g->open!=(int)group&&!vinet_groups_open(g,p,group))return false;
    if(index>=p->count)return false;
    focus(g,p,vinet_group_position(group)+1+index);return true;
}
void vinet_groups_refresh(VinetGroups *g,VinetPlaylist *p){
    if(g->open<0||g->open>=(int)vinet_group_count())return;
    unsigned group=(unsigned)g->open;g->count[group]=p->count;g->skipped[group]=p->skipped;g->load[group]=VINET_LIST_USER;
    if(p->count)focus(g,p,vinet_group_position(group)+1+p->selected);else focus(g,p,vinet_group_position(group));
}
int vinet_groups_selected(const VinetGroups *g,const VinetPlaylist *p){
    unsigned k;int i;return vinet_groups_row(g,p,g->focus,&k,&i)?i:-1;
}
