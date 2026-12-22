#include "ime_input.h"
#include "manager.h"
#include <psp2/libime.h>
#include <assert.h>
#include <stdio.h>
#include <string.h>
static SceImeParam p;
static int event=-1,update_rc,opens,closes;
static SceWChar16 external[SCE_IME_MAX_TEXT_LENGTH+SCE_IME_MAX_PREEDIT_LENGTH+1];
static bool alternate;
int sceSysmoduleIsLoaded(int m){(void)m;return 0;}
int sceSysmoduleLoadModule(int m){(void)m;return 0;}
int sceSysmoduleUnloadModule(int m){(void)m;return 0;}
bool vinet_log_event(const char *s,int n){(void)s;(void)n;return true;}
int sceImeOpen(const SceImeParam *param){p=*param;opens++;assert(p.handler&&p.inputTextBuffer&&p.work);return 0;}
int sceImeClose(void){closes++;return 0;}
int sceImeUpdate(void){
    if(update_rc)return update_rc;
    if(event>=0){SceImeEventData e={0};e.id=(unsigned)event;e.param.text.str=alternate?external:p.inputTextBuffer;p.handler(p.arg,&e);event=-1;}
    return 0;
}
static void next(const SceWChar16 *s,bool alt){
    SceWChar16 *dest=alt?external:p.inputTextBuffer;unsigned n=0;
    while(s[n])n++;
    memcpy(dest,s,(n+1)*sizeof(*s));alternate=alt;event=SCE_IME_EVENT_UPDATE_TEXT;
}
int main(void){
    char out[VINET_URL_CAP]="unchanged";
    assert(vinet_ime_begin("",false)&&p.maxTextLength==VINET_NAME_CAP-1);
    assert(vinet_ime_poll(out,VINET_NAME_CAP)==VINET_IME_PENDING&&!strcmp(out,"unchanged"));
    next((SceWChar16[]){'R',0},false);assert(vinet_ime_poll(out,VINET_NAME_CAP)==VINET_IME_CHANGED&&!strcmp(out,"R"));
    next((SceWChar16[]){0x420,0x430,0x434,0x438,0x43e,0},true);assert(vinet_ime_poll(out,VINET_NAME_CAP)==VINET_IME_CHANGED&&!strcmp(out,"Радио"));
    assert(vinet_ime_poll(out,VINET_NAME_CAP)==VINET_IME_PENDING);
    event=SCE_IME_EVENT_PRESS_ENTER;assert(vinet_ime_poll(out,VINET_NAME_CAP)==VINET_IME_ACCEPT&&!strcmp(out,"Радио")&&!vinet_ime_active());
    assert(vinet_ime_begin("https://",true)&&p.maxTextLength==VINET_URL_CAP-1&&(p.option&SCE_IME_OPTION_NO_ASSISTANCE));
    assert(p.initialText[0]=='h'&&p.inputTextBuffer[8]==0);
    /* SDK may update its own buffer with no event; still show the change. */
    p.inputTextBuffer[8]='x';p.inputTextBuffer[9]=0;
    assert(vinet_ime_poll(out,sizeof(out))==VINET_IME_CHANGED&&!strcmp(out,"https://x"));
    next((SceWChar16[]){'x',0},false);assert(vinet_ime_poll(out,sizeof(out))==VINET_IME_CHANGED&&!strcmp(out,"x"));
    event=SCE_IME_EVENT_PRESS_CLOSE;assert(vinet_ime_poll(out,sizeof(out))==VINET_IME_CANCEL&&!vinet_ime_active());
    /* Maximum field plus preedit fits SDK buffer; do not truncate/commit. */
    assert(vinet_ime_begin("",true));
    for(unsigned i=0;i<p.maxTextLength+SCE_IME_MAX_PREEDIT_LENGTH;i++)p.inputTextBuffer[i]='x';
    p.inputTextBuffer[p.maxTextLength+SCE_IME_MAX_PREEDIT_LENGTH]=0;alternate=false;event=SCE_IME_EVENT_UPDATE_TEXT;
    strcpy(out,"safe");assert(vinet_ime_poll(out,sizeof(out))==VINET_IME_PREVIEW_LIMIT&&!strcmp(out,"safe")&&vinet_ime_active());
    p.inputTextBuffer[p.maxTextLength]=0;event=SCE_IME_EVENT_UPDATE_TEXT;
    assert(vinet_ime_poll(out,sizeof(out))==VINET_IME_CHANGED&&strlen(out)==VINET_URL_CAP-1);
    event=SCE_IME_EVENT_PRESS_ENTER;assert(vinet_ime_poll(out,sizeof(out))==VINET_IME_ACCEPT);
    /* UTF-8 byte limit is not the UTF-16 unit limit; no split scalar. */
    assert(vinet_ime_begin("",false));for(unsigned i=0;i<95;i++)p.inputTextBuffer[i]=0x410;p.inputTextBuffer[95]=0;
    assert(vinet_ime_poll(out,VINET_NAME_CAP)==VINET_IME_PREVIEW_LIMIT);
    event=SCE_IME_EVENT_PRESS_ENTER;assert(vinet_ime_poll(out,VINET_NAME_CAP)==VINET_IME_LIMIT);
    assert(vinet_ime_begin("",false));next((SceWChar16[]){0xd83d,0xde00,0},false);
    assert(vinet_ime_poll(out,VINET_NAME_CAP)==VINET_IME_CHANGED&&!strcmp(out,"\xf0\x9f\x98\x80"));
    next((SceWChar16[]){0xd83d,0},false);assert(vinet_ime_poll(out,VINET_NAME_CAP)==VINET_IME_PREVIEW_LIMIT);
    next((SceWChar16[]){0},false);assert(vinet_ime_poll(out,VINET_NAME_CAP)==VINET_IME_CHANGED&&!out[0]);
    update_rc=-1;assert(vinet_ime_poll(out,VINET_NAME_CAP)==VINET_IME_ERROR&&!vinet_ime_active());
    assert(opens==closes);
    puts("PASS: IME live preview, SDK buffer and callback text, Cyrillic, URL, deletion, accept/cancel, preedit capacity, UTF-8 limits, surrogate pairs, error cleanup.");
}
