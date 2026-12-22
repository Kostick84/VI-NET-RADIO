#ifndef VINET_QUICK_TEXT_H
#define VINET_QUICK_TEXT_H
#include "quick_control.h"
#include <stddef.h>
/* Small UTF-8 -> UTF-16 formatter, no heap, no PAF dependency.
   A conservative proportional-width estimate reserves space for the suffix.
   Native PAF clipping/actual font metrics still need a device check. */
#define VQ_LINE_UNITS 48u
#define VQ_LINE_CAP 64u
static inline uint32_t vq_decode(const char **at){
    const unsigned char *p=(const unsigned char*)*at;
    unsigned b=*p;
    if(!b)return 0;
    ++p;
    if(b<128){*at=(const char*)p;return b;}
    unsigned n=b>=0xc2&&b<=0xdf?1:b>=0xe0&&b<=0xef?2:b>=0xf0&&b<=0xf4?3:0;
    if(!n){*at=(const char*)p;return 0xfffd;}
    uint32_t c=b&((1u<<(6u-n))-1u);
    for(unsigned i=0;i<n;++i){
        unsigned x=*p;
        if(!x||(x&0xc0)!=0x80){*at=(const char*)p;return 0xfffd;}
        c=(c<<6)|(x&63u);++p;
    }
    *at=(const char*)p;
    if((n==2&&c<0x800)||(n==3&&c<0x10000)||(c>=0xd800&&c<=0xdfff)||c>0x10ffff)return 0xfffd;
    return c;
}
static inline unsigned vq_units(uint32_t c){
    if(c==' '||c=='.'||c==','||c=='i'||c=='l'||c=='I'||c=='!'||c=='\''||c==':'||c=='|')return 1;
    if(c=='M'||c=='W'||c=='m'||c=='w'||c==0x416||c==0x428||c==0x429||c==0x42e||c==0x436||c==0x448||c==0x449)return 3;
    if((c>=0x300&&c<=0x36f)||(c>=0xfe00&&c<=0xfe0f))return 0;
    if(c>=0x2e80)return c==0xfffd?2:4;
    return 2;
}
static inline unsigned vq_measure(const char *s){
    unsigned n=0;uint32_t c;while((c=vq_decode(&s)))n+=vq_units(c);return n;
}
static inline void vq_emit(uint16_t *out,unsigned *n,uint32_t c){
    if(c<0x20||c==0x7f)c=' ';
    if(c<=0xffff){if(*n+1<VQ_LINE_CAP)out[(*n)++]=(uint16_t)c;}
    else if(*n+2<VQ_LINE_CAP){c-=0x10000;out[(*n)++]=(uint16_t)(0xd800+(c>>10));out[(*n)++]=(uint16_t)(0xdc00+(c&1023));}
}
static inline const char *vq_state_text(uint32_t state,uint32_t language){
    static const char *const ru[]={"Стоп","Подкл.","Эфир","Стоп","Недост.","Переподкл.","Буфер"};
    static const char *const en[]={"Stop","Connect","Live","Stop","Unavail.","Reconn.","Buffer"};
    return state<7?(language==VQ_LANG_RU?ru[state]:en[state]):"";
}
static inline void vq_make_line(uint16_t out[VQ_LINE_CAP],const char *name,uint32_t state,uint32_t language){
    unsigned n=0;const char *status=vq_state_text(state,language);uint32_t c;
    unsigned suffix=vq_measure(status),separator=4; // space + middle dot + space
    if(name&&*name){
        unsigned budget=VQ_LINE_UNITS-suffix-separator;
        bool shortened=vq_measure(name)>budget;
        unsigned limit=shortened&&budget>=3?budget-3:budget,used=0;
        while((c=vq_decode(&name))){
            unsigned w=vq_units(c);
            if(used+w>limit||n+16>=VQ_LINE_CAP){shortened=true;break;}
            used+=w;vq_emit(out,&n,c);
        }
        while(n&&out[n-1]==' ')--n;
        if(shortened)vq_emit(out,&n,0x2026);
        if(n&&*status){vq_emit(out,&n,' ');vq_emit(out,&n,0xb7);vq_emit(out,&n,' ');}
    }
    while((c=vq_decode(&status)))vq_emit(out,&n,c);
    out[n]=0;
}
#endif
