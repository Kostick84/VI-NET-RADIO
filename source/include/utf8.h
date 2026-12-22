#ifndef VINET_UTF8_H
#define VINET_UTF8_H
#include <stdint.h>
#include <stddef.h>
/* Consume one scalar. On malformed input consume one byte and return U+FFFD.
   Never access beyond n. */
static inline size_t vinet_utf8_next(const uint8_t *s,size_t n,uint32_t *cp) {
    if(!n){*cp=0;return 0;}
    unsigned b=s[0], count;
    uint32_t v,min;
    if(b<128){*cp=b;return 1;}
    if(b>=0xc2&&b<=0xdf){count=2;v=b&31;min=0x80;}
    else if(b>=0xe0&&b<=0xef){count=3;v=b&15;min=0x800;}
    else if(b>=0xf0&&b<=0xf4){count=4;v=b&7;min=0x10000;}
    else goto invalid;
    if(n<count)goto invalid;
    for(unsigned i=1;i<count;i++){if((s[i]&0xc0)!=0x80)goto invalid;v=(v<<6)|(s[i]&63);}
    if(v<min||v>0x10ffff||(v>=0xd800&&v<=0xdfff))goto invalid;
    *cp=v;return count;
invalid:
    *cp=0xfffd;return 1;
}
#endif
