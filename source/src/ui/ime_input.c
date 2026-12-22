#include "ime_input.h"
#include "playlist.h"
#include "utf8.h"
#include "log.h"
#include <psp2/libime.h>
#include <psp2/sysmodule.h>
#include <string.h>
#include <stdint.h>

#define IME_UNITS (SCE_IME_MAX_TEXT_LENGTH+SCE_IME_MAX_PREEDIT_LENGTH+1u)
static _Alignas(64) uint8_t work[SCE_IME_WORK_BUFFER_SIZE];
/* SDK output includes composition/preedit space beyond maxTextLength.
   Keep the work and UTF-16 buffers alive across every sceImeUpdate. */
static SceWChar16 initial[VINET_URL_CAP],input[IME_UNITS],previous[IME_UNITS];
static bool opened,owned,unsafe,dirty,bad_event;
static int result;
static unsigned caret;
static unsigned max_units,text_events,preview_updates;
static size_t buffer_units(void){return max_units+SCE_IME_MAX_PREEDIT_LENGTH+1u;}

static void handle(void *arg,const SceImeEventData *e){
    (void)arg;
    if(e->id==SCE_IME_EVENT_UPDATE_TEXT){
        ++text_events;dirty=true;bad_event=false;caret=e->param.text.caretIndex;
        const SceWChar16 *s=e->param.text.str;
        if(s&&s!=input){
            size_t n=0,cap=buffer_units();
            while(n<cap&&s[n])++n;
            if(n==cap){bad_event=true;return;}
            memmove(input,s,(n+1)*sizeof(*input));
        }
    }
    if(e->id==SCE_IME_EVENT_UPDATE_CARET)caret=e->param.caretIndex;
    if(e->id==SCE_IME_EVENT_PRESS_ENTER)result=VINET_IME_ACCEPT;
    if(e->id==SCE_IME_EVENT_PRESS_CLOSE)result=VINET_IME_CANCEL;
}
static bool encode16(const char *s){
    size_t n=strlen(s),i=0;unsigned j=0;
    while(i<n){
        uint32_t cp;i+=vinet_utf8_next((const uint8_t*)s+i,n-i,&cp);
        unsigned k=cp<=0xffff?1u:2u;
        if(j+k>max_units)return false;
        if(k==1)initial[j++]=(SceWChar16)cp;
        else {cp-=0x10000;initial[j++]=(SceWChar16)(0xd800+(cp>>10));initial[j++]=(SceWChar16)(0xdc00+(cp&1023));}
    }
    initial[j]=0;return true;
}
static bool decode16(char *out,unsigned cap){
    size_t i=0,j=0,lim=buffer_units();char temp[VINET_URL_CAP];
    if(!out||!cap||cap>sizeof(temp)||bad_event)return false;
    while(i<lim&&input[i]){
        uint32_t c=input[i++];
        if(c>=0xd800&&c<=0xdbff){
            if(i>=lim||input[i]<0xdc00||input[i]>0xdfff)return false;
            c=0x10000+((c-0xd800)<<10)+(input[i++]-0xdc00);
        }else if(c>=0xdc00&&c<=0xdfff)return false;
        unsigned k=c<128?1:c<2048?2:c<65536?3:4;
        if(j+k>=cap)return false;
        if(k==1)temp[j++]=(char)c;
        else {temp[j++]=(char)((k==2?0xc0:k==3?0xe0:0xf0)|(c>>(6*(k-1))));
            for(unsigned a=k-1;a;a--)temp[j++]=(char)(0x80|((c>>(6*(a-1)))&63));}
    }
    if(i==lim)return false;
    temp[j]=0;memcpy(out,temp,j+1);return true;
}
bool vinet_ime_active(void){return opened;}
void vinet_ime_cancel(void){
    if(opened){
        vinet_log_event("IME_TEXT_EVENTS",(int)text_events);
        vinet_log_event("IME_PREVIEW_UPDATES",(int)preview_updates);
        vinet_log_event("IME_RESULT",result);
        int rc=sceImeClose();vinet_log_event("IME_CLOSE",rc);
        opened=false;if(rc<0){unsafe=true;owned=false;}
    }
    if(owned){vinet_log_event("IME_UNLOAD",sceSysmoduleUnloadModule(SCE_SYSMODULE_IME));owned=false;}
}
bool vinet_ime_begin(const char *text,bool url){
    if(opened||unsafe||!text)return false;
    max_units=url?VINET_URL_CAP-1:VINET_NAME_CAP-1;
    memset(initial,0,sizeof(initial));memset(input,0,sizeof(input));memset(previous,0,sizeof(previous));
    if(!encode16(text))return false;
    memcpy(input,initial,sizeof(initial));memcpy(previous,input,sizeof(input));
    caret=0;while(input[caret])caret++;
    int rc=sceSysmoduleIsLoaded(SCE_SYSMODULE_IME);
    if(rc<0){rc=sceSysmoduleLoadModule(SCE_SYSMODULE_IME);vinet_log_event("IME_LOAD",rc);if(rc<0)return false;owned=true;}
    SceImeParam p;sceImeParamInit(&p);p.supportedLanguages=SCE_IME_LANGUAGE_ENGLISH|SCE_IME_LANGUAGE_RUSSIAN;
    p.type=url?SCE_IME_TYPE_URL:SCE_IME_TYPE_DEFAULT;
    p.option=SCE_IME_OPTION_NO_AUTO_CAPITALIZATION|(url?SCE_IME_OPTION_NO_ASSISTANCE:0);
    p.work=work;p.handler=handle;p.initialText=initial;p.inputTextBuffer=input;p.maxTextLength=max_units;
    result=VINET_IME_PENDING;dirty=bad_event=false;text_events=preview_updates=0;
    rc=sceImeOpen(&p);vinet_log_event("IME_OPEN",rc);
    if(rc<0){vinet_ime_cancel();return false;}opened=true;vinet_ime_set(caret);return true;
}
int vinet_ime_poll(char *out,unsigned cap){
    if(!opened)return VINET_IME_CANCEL;
    int rc=sceImeUpdate();
    if(rc<0){vinet_log_event("IME_UPDATE",rc);result=VINET_IME_ERROR;}
    if(result!=VINET_IME_PENDING){
        if(result==VINET_IME_ACCEPT&&!decode16(out,cap))result=VINET_IME_LIMIT;
        const int r=result;vinet_ime_cancel();return r;
    }
    const size_t bytes=buffer_units()*sizeof(*input);
    if(!dirty&&!memcmp(previous,input,bytes))return VINET_IME_PENDING;
    dirty=false;memcpy(previous,input,bytes);
    if(!decode16(out,cap))return VINET_IME_PREVIEW_LIMIT;
    ++preview_updates;return VINET_IME_CHANGED;
}

unsigned vinet_ime_caret(void){return caret;}
void vinet_ime_set(unsigned index){
 if(!opened)return;
 unsigned n=0;while(n<buffer_units()&&input[n])n++; if(index>n)index=n;
 if(index<n&&input[index]>=0xdc00&&input[index]<=0xdfff&&index)index--;
 SceImeCaret c={.x=52,.y=119,.height=24,.index=index}; if(sceImeSetCaret(&c)>=0)caret=index;
}
void vinet_ime_move(int delta){unsigned i=caret;if(delta<0&&i){i--;if(i&&input[i]>=0xdc00&&input[i]<=0xdfff)i--;}else if(delta>0&&i<buffer_units()&&input[i]){if(input[i]>=0xd800&&input[i]<=0xdbff)i++;i++;}vinet_ime_set(i);}
