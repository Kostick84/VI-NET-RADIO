#include "icy_metadata.h"
#include "utf8.h"
#include <string.h>
static bool space(unsigned x){return x==' '||x=='\t'||x=='\r'||x=='\n';}
static unsigned lower(unsigned x){return x>='A'&&x<='Z'?x+32:x;}
static bool title_key(const uint8_t *p,size_t n) {
    static const char key[]="streamtitle";
    if(n!=sizeof(key)-1)return false;
    for(size_t i=0;i<n;i++)if(lower(p[i])!=(unsigned char)key[i])return false;
    return true;
}
static void sanitize(const uint8_t *p,size_t n,char out[VINET_TITLE_CAP]) {
    size_t i=0,j=0;
    memset(out,0,VINET_TITLE_CAP);
    while(i<n&&j<VINET_TITLE_CAP-1){
        /* Recognize backslash escapes for quote/backslash only. */
        if(p[i]=='\\'&&i+1<n&&(p[i+1]=='\\'||p[i+1]=='\''||p[i+1]=='"'))i++;
        uint32_t cp;size_t k=vinet_utf8_next(p+i,n-i,&cp);
        if(cp<32||cp==127||(cp>=0x80&&cp<0xa0)){out[j++]=' ';}
        else if(cp==0xfffd){out[j++]='?';}
        else {if(k>VINET_TITLE_CAP-1-j)break;memcpy(out+j,p+i,k);j+=k;}
        i+=k;
    }
    while(j&&out[j-1]==' ')out[--j]=0;
    size_t lead=0;while(out[lead]==' ')lead++;
    if(lead){memmove(out,out+lead,j-lead+1);memset(out+j-lead+1,0,VINET_TITLE_CAP-(j-lead+1));}
}
bool vinet_icy_title(const uint8_t *data,size_t size,char out[VINET_TITLE_CAP]) {
    if(!data||!out||!size||size>VINET_ICY_MAX_BYTES)return false;
    /* NUL is padding or end of metadata; do not inspect anything after it. */
    const uint8_t *nul=memchr(data,0,size);if(nul)size=(size_t)(nul-data);
    size_t pos=0;
    while(pos<size) {
        while(pos<size&&(space(data[pos])||data[pos]==';'))pos++;
        size_t key=pos;
        while(pos<size&&((lower(data[pos])>='a'&&lower(data[pos])<='z')||
                         (data[pos]>='0'&&data[pos]<='9')||data[pos]=='_'||data[pos]=='-'))pos++;
        size_t kn=pos-key;
        while(pos<size&&space(data[pos]))pos++;
        if(!kn||pos==size||data[pos++]!='=')return false;
        while(pos<size&&space(data[pos]))pos++;
        unsigned quote=(pos<size&&(data[pos]=='\''||data[pos]=='"'))?data[pos++]:0;
        size_t first=pos,end=pos;
        if(quote) {
            bool closed=false;
            while(pos<size) {
                if(data[pos]=='\\'&&pos+1<size&&(data[pos+1]=='\\'||data[pos+1]==quote)){pos+=2;continue;}
                if(data[pos]==quote) {
                    size_t tail=pos+1;while(tail<size&&space(data[tail]))tail++;
                    /* Internal apostrophes are valid unless followed by a delimiter. */
                    if(tail==size||data[tail]==';'){end=pos;pos=tail;closed=true;break;}
                }
                pos++;
            }
            if(!closed)return false;
        }else{
            while(pos<size&&data[pos]!=';')pos++;
            end=pos;
        }
        if(title_key(data+key,kn)){sanitize(data+first,end-first,out);return true;}
        if(pos<size&&data[pos]==';')pos++;
    }
    return false;
}
unsigned vinet_bitrate_add(VinetBitrate *m,unsigned bytes,unsigned samples,unsigned rate) {
    if(!m||!bytes||!samples||rate<7350||rate>96000)return 0;
    if(m->rate!=rate)*m=(VinetBitrate){.rate=rate};
    m->bytes+=bytes;m->samples+=samples;
    /* ~2 seconds of media time, not wall/network time. */
    if(m->samples<(uint64_t)rate*2u)return 0;
    uint64_t divisor=m->samples*1000u;
    uint64_t kbps=(m->bytes*8u*rate+divisor/2u)/divisor;
    m->bytes=m->samples=0;
    return kbps>0&&kbps<=2500?(unsigned)kbps:0;
}
