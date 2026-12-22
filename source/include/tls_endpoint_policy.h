#ifndef VINET_TLS_ENDPOINT_POLICY_H
#define VINET_TLS_ENDPOINT_POLICY_H
#include <stdint.h>
#include <stdbool.h>
#include <string.h>
/* Private, bounded, in-memory hints. A successful authenticated HTTP 200
   can seed the next connection to the SAME DNS host and port. Never
   replaces URL/SNI or certificate verification; expiry forces DNS again. */
#define VINET_TLS_ORIGIN_CAP 260u
#define VINET_TLS_IP_CAP 16u
#define VINET_TLS_HINT_COUNT 8u
#define VINET_TLS_HINT_MS 180000ull
typedef struct {
    char origin[VINET_TLS_ORIGIN_CAP], ip[VINET_TLS_IP_CAP];
    uint64_t verified_at, dns_at;
    unsigned version;
} VinetTlsHint;
typedef struct { VinetTlsHint entry[VINET_TLS_HINT_COUNT]; } VinetTlsHints;
static inline VinetTlsHint *vinet_tls_hint_find(VinetTlsHints *h,const char *origin,uint64_t now){
    if(!origin||!*origin)return NULL;
    for(unsigned i=0;i<VINET_TLS_HINT_COUNT;i++){
        VinetTlsHint *e=&h->entry[i];
        if(!strcmp(e->origin,origin)&&now>=e->verified_at&&now-e->verified_at<VINET_TLS_HINT_MS)return e;
    }
    return NULL;
}
static inline bool vinet_tls_hint_address(const VinetTlsHint *e,uint64_t now){
    return e&&e->ip[0]&&now>=e->dns_at&&now-e->dns_at<VINET_TLS_HINT_MS;
}
static inline void vinet_tls_hint_verified(VinetTlsHints *h,const char *origin,const char *ip,
                                           unsigned version,uint64_t now,bool reused){
    if(!origin||!*origin||strlen(origin)>=VINET_TLS_ORIGIN_CAP||
       (ip&&strlen(ip)>=VINET_TLS_IP_CAP))return;
    VinetTlsHint *e=NULL;
    for(unsigned i=0;i<VINET_TLS_HINT_COUNT;i++){
        VinetTlsHint *candidate=&h->entry[i];
        if(!strcmp(candidate->origin,origin)){e=candidate;break;}
        if(!e||!candidate->origin[0]||candidate->verified_at<e->verified_at)e=candidate;
    }
    if(!e)return;
    uint64_t dns_at=reused&&!strcmp(e->origin,origin)&&ip&&!strcmp(e->ip,ip)?e->dns_at:now;
    memset(e,0,sizeof(*e));strcpy(e->origin,origin);
    if(ip)strcpy(e->ip,ip);
    e->verified_at=now;e->dns_at=dns_at;e->version=version;
}
/* Forget just the failed address, not the previously verified TLS version.
   Never blacklist an origin or a different station merely for an HTTP error. */
static inline void vinet_tls_hint_forget_address(VinetTlsHints *h,const char *origin,const char *ip,uint64_t now){
    VinetTlsHint *e=vinet_tls_hint_find(h,origin,now);
    if(e&&ip&&!strcmp(e->ip,ip))e->ip[0]=0;
}
#endif
