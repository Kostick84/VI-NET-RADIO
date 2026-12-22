#include "quick_runtime.h"
#include "radio_url.h"
#include <psp2/io/fcntl.h>
#include <psp2/io/stat.h>
#include <string.h>
#include <stdint.h>
#define VQ_TEMP VQ_QUEUE ".tmp"
#ifdef VINET_BG_CLIENT
_Static_assert(VINET_URL_CAP==VQ_URL_CAP && VINET_NAME_CAP==VQ_NAME_CAP,"playlist ABI");
void vq_clear_queue(void){sceIoRemove(VQ_QUEUE);sceIoRemove(VQ_TEMP);}
bool vq_write_queue(const VinetPlaylist *p,unsigned group,unsigned index,uint32_t owner,uint64_t revision){
    if(!p||!owner||index>=p->count||!p->count||p->count>256)return false;
    VqQueue h={.magic=VQ_MAGIC,.owner=owner,.group=group,.count=p->count,.index=index,.revision=revision};
    SceUID f=sceIoOpen(VQ_TEMP,SCE_O_WRONLY|SCE_O_CREAT|SCE_O_TRUNC,0666);if(f<0){vq_clear_queue();return false;}
    bool ok=sceIoWrite(f,&h,sizeof(h))==sizeof(h);
    for(unsigned i=0;ok&&i<p->count;i++){
        VqStation s={0};memcpy(s.url,p->items[i].url,sizeof(s.url));memcpy(s.name,p->items[i].name,sizeof(s.name));
        ok=sceIoWrite(f,&s,sizeof(s))==sizeof(s);
    }
    if(sceIoClose(f)<0)ok=false;
    /* Remove and rename only after the new complete file exists. A concurrent
       reader may miss one click; no partial queue can be accepted. */
    if(ok){sceIoRemove(VQ_QUEUE);ok=sceIoRename(VQ_TEMP,VQ_QUEUE)>=0;}
    if(!ok)vq_clear_queue();
    return ok;
}
#endif
#ifdef VINET_BG_SERVICE
static bool read_at(SceUID f,unsigned idx,VqStation *s){
    SceOff pos=(SceOff)sizeof(VqQueue)+(SceOff)idx*sizeof(*s);
    return sceIoLseek(f,pos,SCE_SEEK_SET)==pos&&sceIoRead(f,s,sizeof(*s))==sizeof(*s)&&memchr(s->url,0,sizeof(s->url))&&memchr(s->name,0,sizeof(s->name));
}
static bool read_station(uint32_t owner,const char *url,uint32_t action,VqStation *out,uint32_t *group){
    SceUID f=sceIoOpen(VQ_QUEUE,SCE_O_RDONLY,0);if(f<0)return false;
    VqQueue h={0};SceIoStat st={0};VqStation s;bool ok=false;
    if(sceIoRead(f,&h,sizeof(h))!=sizeof(h)||h.magic!=VQ_MAGIC||h.owner!=owner||!h.count||h.count>256||h.index>=h.count||h.group>=17||sceIoGetstatByFd(f,&st)<0||st.st_size!=(SceOff)(sizeof(h)+h.count*sizeof(s)))goto done;
    /* First try the selected index. After an external switch, scan this same
       immutable snapshot; at most 156 KiB read with one descriptor. */
    unsigned idx=h.index;
    if(!read_at(f,idx,&s))goto done;
    if(strcmp(s.url,url)){
        if(sceIoLseek(f,sizeof(h),SCE_SEEK_SET)!=(SceOff)sizeof(h))goto done;
        for(idx=0;idx<h.count;idx++){
            if(sceIoRead(f,&s,sizeof(s))!=sizeof(s)||!memchr(s.url,0,sizeof(s.url))||!memchr(s.name,0,sizeof(s.name)))goto done;
            if(!strcmp(s.url,url))break;
        }
        if(idx==h.count)goto done;
    }
    if(action && (!vq_neighbor(h.count,idx,action,&idx)||!read_at(f,idx,&s)))goto done;
    if(!vinet_url_type(s.url,sizeof(s.url)))goto done;
    *out=s;*group=h.group;ok=true;
    done:sceIoClose(f);return ok;
}
bool vq_read_neighbor(uint32_t owner,const char *url,uint32_t action,VqStation *out,uint32_t *group){return read_station(owner,url,action,out,group);}
bool vq_read_current(uint32_t owner,const char *url,VqStation *out,uint32_t *group){return read_station(owner,url,0,out,group);}
#endif
