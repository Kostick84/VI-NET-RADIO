#ifndef VINET_RADIO_URL_H
#define VINET_RADIO_URL_H
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>
#define VINET_URL_CAP 512u
/* Returns 1 for HTTP, 2 for HTTPS, 0 for an invalid/unsupported address.
   Never scan beyond the supplied bounded buffer. No credentials. */
static inline unsigned vinet_url_type(const char *s,size_t cap){
    if(!s||!cap)return 0;
    size_t n=0,off=0;
    while(n<cap&&s[n])n++;
    if(n==cap)return 0;
    if(n>7&&!memcmp(s,"http://",7))off=7;
    else if(n>8&&!memcmp(s,"https://",8))off=8;
    if(!off||s[off]=='/'||s[off]=='?'||s[off]=='#'||s[off]==':')return 0;
    for(size_t i=off;i<n;i++)if((unsigned char)s[i]<=32||(unsigned char)s[i]>=127||s[i]=='@'||s[i]=='\\')return 0;
    return off==7?1:2;
}
/* Diagnostic correlation only; never log a URL or its query string.
   This is a short non-cryptographic identifier, not authentication. */
static inline int vinet_url_tag(const char *url){
    uint32_t h=2166136261u;
    if(!url)return 0;
    for(size_t i=0;i<VINET_URL_CAP&&url[i];++i)h=(h^(unsigned char)url[i])*16777619u;
    return (int)(h&0x7fffffffu);
}
#endif
