#include "https_roots.h"
#include <mbedtls/asn1.h>
#include <stdio.h>
#include <stdbool.h>
#include <stdlib.h>
#include <string.h>
/* Candidate filtering mirrors the limited name comparison used by Mbed TLS.
 * Its verifier still checks signatures, identity, dates, path constraints.
 * No server-provided certificate is ever promoted to a trust anchor. */
static bool ascii_equal(const unsigned char *a,const unsigned char *b,size_t n) {
    for(size_t i=0;i<n;i++) {
        unsigned x=a[i],y=b[i];
        if(x>='A'&&x<='Z')x+=32;
        if(y>='A'&&y<='Z')y+=32;
        if(x!=y)return false;
    }
    return true;
}
static bool strname(const mbedtls_x509_buf *a,const mbedtls_x509_buf *b) {
    if(a->len!=b->len)return false;
    if(a->tag==b->tag&&!memcmp(a->p,b->p,a->len))return true;
    return (a->tag==MBEDTLS_ASN1_UTF8_STRING||a->tag==MBEDTLS_ASN1_PRINTABLE_STRING)&&
           (b->tag==MBEDTLS_ASN1_UTF8_STRING||b->tag==MBEDTLS_ASN1_PRINTABLE_STRING)&&
           ascii_equal(a->p,b->p,a->len);
}
static bool names(const mbedtls_x509_name *a,const mbedtls_x509_name *b) {
    while(a&&b) {
        if(a->oid.tag!=b->oid.tag||a->oid.len!=b->oid.len||
           memcmp(a->oid.p,b->oid.p,a->oid.len)||
           a->MBEDTLS_PRIVATE(next_merged)!=b->MBEDTLS_PRIVATE(next_merged)||!strname(&a->val,&b->val))return false;
        a=a->next;b=b->next;
    }
    return !a&&!b;
}
int vinet_ca_lookup(void *ctx,const mbedtls_x509_crt *child,mbedtls_x509_crt **candidates) {
    *candidates=NULL;
    FILE *f=fopen((const char *)ctx,"rb");if(!f)return -1;
    unsigned char hdr[6],der[4096];int rc=-1;
    if(fread(hdr,1,6,f)!=6||memcmp(hdr,"VCA1",4))goto out;
    unsigned count=(unsigned)hdr[4]*256+hdr[5];
    if(!count||count>200)goto out;
    for(unsigned i=0;i<count;i++) {
        if(fread(hdr,1,2,f)!=2)goto out;
        unsigned len=(unsigned)hdr[0]*256+hdr[1];
        if(!len||len>sizeof(der)||fread(der,1,len,f)!=len)goto out;
        mbedtls_x509_crt tmp;mbedtls_x509_crt_init(&tmp);
        int e=mbedtls_x509_crt_parse_der_nocopy(&tmp,der,len);
        bool match=!e&&names(&tmp.subject,&child->issuer);
        mbedtls_x509_crt_free(&tmp);
        if(e)goto out;
        if(match) {
            if(!*candidates) {
                *candidates=calloc(1,sizeof(**candidates));
                if(!*candidates)goto out;
                mbedtls_x509_crt_init(*candidates);
            }
            if(mbedtls_x509_crt_parse_der(*candidates,der,len))goto out;
        }
    }
    if(fgetc(f)!=EOF||ferror(f))goto out;
    rc=0;
out:
    fclose(f);
    if(rc&&*candidates) {mbedtls_x509_crt_free(*candidates);free(*candidates);*candidates=NULL;}
    return rc;
}
