#ifndef VINET_STREAM_RING_H
#define VINET_STREAM_RING_H
#include <stdbool.h>
#include <stddef.h>
#include <string.h>
/* Single owner: libcurl callbacks run synchronously on the same producer.
   Back-pressure must not discard or reorder bytes (including ICY metadata). */
typedef struct { unsigned char *data; size_t cap, pos, len; } VinetStreamRing;
static inline void vinet_ring_reset(VinetStreamRing *r){r->pos=r->len=0;}
static inline bool vinet_ring_write(VinetStreamRing *r,const void *src,size_t n){
    if(n>r->cap-r->len)return false;
    size_t off=(r->pos+r->len)%r->cap,first=r->cap-off;
    if(first>n)first=n;
    memcpy(r->data+off,src,first);
    memcpy(r->data,(const unsigned char *)src+first,n-first);
    r->len+=n;return true;
}
static inline size_t vinet_ring_read(VinetStreamRing *r,void *dst,size_t n){
    if(n>r->len)n=r->len;
    size_t first=r->cap-r->pos;if(first>n)first=n;
    memcpy(dst,r->data+r->pos,first);
    memcpy((unsigned char *)dst+first,r->data,n-first);
    r->pos=(r->pos+n)%r->cap;r->len-=n;return n;
}
#endif
