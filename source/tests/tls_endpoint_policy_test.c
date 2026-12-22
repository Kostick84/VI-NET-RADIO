#include "tls_endpoint_policy.h"
#include <assert.h>
#include <stdio.h>
int main(void){
    VinetTlsHints h={0};
    const char *a="a.example:443",*b="b.example:443",*ip="192.0.2.5";
    vinet_tls_hint_verified(&h,a,ip,13,100,false);
    VinetTlsHint *e=vinet_tls_hint_find(&h,a,101);
    assert(e&&e->version==13&&vinet_tls_hint_address(e,101));
    assert(!vinet_tls_hint_find(&h,b,101));
    assert(!vinet_tls_hint_find(&h,"a.example:8443",101));
    vinet_tls_hint_verified(&h,b,"192.0.2.6",12,200,false);
    assert(vinet_tls_hint_find(&h,a,201)->version==13);
    vinet_tls_hint_verified(&h,a,ip,13,100100,true);
    e=vinet_tls_hint_find(&h,a,180100);
    assert(e&&e->version==13&&!vinet_tls_hint_address(e,180100));
    vinet_tls_hint_verified(&h,a,ip,13,180200,false);
    vinet_tls_hint_forget_address(&h,a,"192.0.2.1",180201);
    assert(vinet_tls_hint_address(vinet_tls_hint_find(&h,a,180201),180201));
    vinet_tls_hint_forget_address(&h,a,ip,180201);
    e=vinet_tls_hint_find(&h,a,180201);
    assert(e&&e->version==13&&!vinet_tls_hint_address(e,180201));
    assert(vinet_tls_hint_address(vinet_tls_hint_find(&h,b,201),201));
    for(unsigned i=0;i<12;i++){
        char key[32];snprintf(key,sizeof(key),"station%u:443",i);
        vinet_tls_hint_verified(&h,key,ip,13,200000+i,false);
    }
    assert(!vinet_tls_hint_find(&h,a,200012));
    assert(vinet_tls_hint_find(&h,"station11:443",200012));
    puts("PASS: bounded origin hints, port isolation, TTL, independent failure, renewal and eviction");
}
