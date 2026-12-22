#include "lifecycle.h"
#include "shared_guard.h"
#include "diagnostic.h"
#include <assert.h>
#include <stdlib.h>
#include <stdio.h>
#include <string.h>
int main(void) {
    VinetLifecycle s={.active=true};
    assert(!vinet_lifecycle_can_present(&s));
    vinet_lifecycle_observe(&s,true,false);
    assert(vinet_lifecycle_can_present(&s) && s.generation==1);
    vinet_lifecycle_event(&s,VINET_DEACTIVATE);
    assert(!vinet_lifecycle_can_present(&s));
    vinet_lifecycle_event(&s,VINET_RESUME);
    assert(!vinet_lifecycle_can_present(&s));
    vinet_lifecycle_event(&s,VINET_ACTIVATE);
    assert(vinet_lifecycle_can_present(&s) && s.generation==2);
    vinet_lifecycle_observe(&s,true,true);
    assert(!vinet_lifecycle_can_present(&s));
    vinet_lifecycle_observe(&s,true,false);
    assert(vinet_lifecycle_can_present(&s) && s.generation==3);
    vinet_lifecycle_observe(&s,false,true);
    assert(!vinet_lifecycle_can_present(&s));
    vinet_lifecycle_event(&s,VINET_QUIT);
    vinet_lifecycle_event(&s,VINET_ACTIVATE);
    vinet_lifecycle_observe(&s,true,false);
    assert(!vinet_lifecycle_can_present(&s));
    assert(vinet_shared_layout(0x10000000,0x10200000,0x500000,960,544,960));
    assert(vinet_shared_layout(0x10000000,0x10220000,0x500000,960,544,1024));
    assert(!vinet_shared_layout(0,0x10200000,0x500000,960,544,960));
    assert(!vinet_shared_layout(0x10000001,0x10200000,0x500000,960,544,960));
    assert(!vinet_shared_layout(0x10000000,0x10100000,0x500000,960,544,960));
    assert(vinet_shared_layout(0x10000000,0x0fe00000,0x500000,960,544,960));
    assert(!vinet_shared_layout(0x10000000,0x10200000,0x300000,960,544,960));
    assert(!vinet_shared_layout(0x10000000,0x10200000,0x500000,960,544,959));
    assert(!vinet_shared_layout(0x10000000,0x10200000,0x500000,960,544,2049));
    assert(!vinet_shared_layout(0x10000000,0x10200000,0x500000,959,544,960));
    assert(!vinet_shared_layout(0x10000000,0x10200000,0x500000,960,545,960));
    assert(!vinet_shared_layout(0x10000000,0x10200000,-1,960,544,960));
    assert(!vinet_shared_layout(0x10000000,0x10200000,0x1100000,960,544,960));
    assert(!vinet_shared_layout(UINTPTR_MAX-0x3fffff,UINTPTR_MAX-0xfffff,0x500000,960,544,960));
    /* Regressions: both observed indices 1/2, both address orders.
       Synthetic addresses: exact device positions are not yet known. */
    assert(vinet_shared_candidate(2,0x10000000,0x10200000,0x500000,960,544,960));
    assert(vinet_shared_candidate(1,0x10200000,0x10000000,0x500000,960,544,960));
    assert(vinet_shared_candidate(1,0x70000000,0x10000000,0x500000,960,544,960));
    assert(!vinet_shared_candidate(0,0x10000000,0x10200000,0x500000,960,544,960));
    assert(!vinet_shared_candidate(3,0x10000000,0x10200000,0x500000,960,544,960));
    assert(!vinet_shared_candidate(2,0x10000000,0x10100000,0x500000,960,544,960));
    assert(!vinet_shared_candidate(2,0x10000000,0x10000000,0x500000,960,544,960));
    assert(!vinet_shared_candidate(2,0,0x10200000,0x500000,960,544,960));
    /* Initial pointers can be invalid, so geometry/index alone may request
       the SDK handshake; the separate post-Begin gate still refuses writes. */
    assert(vinet_shared_handshake_candidate(1,0x500000,960,544,960));
    assert(vinet_shared_handshake_candidate(2,0x500000,960,544,960));
    assert(!vinet_shared_handshake_candidate(0,0x500000,960,544,960));
    assert(!vinet_shared_handshake_candidate(1,0x300000,960,544,960));
    assert(!vinet_shared_handshake_candidate(2,0x500000,960,544,959));
    assert(!vinet_shared_layout(0x10000000,0x10000000,0x500000,960,544,960));
    size_t bytes=vinet_shared_frame_bytes(960,544,960);
    assert(bytes==2088960);
    assert(vinet_shared_range_valid(0x10200000,bytes,0x10000000,0x500000,true));
    assert(vinet_shared_range_valid(0x10000000,bytes,0x10000000,0x200000,true));
    assert(vinet_shared_range_valid(0x70000000,bytes,0x70000000,0x200000,true));
    assert(!vinet_shared_range_valid(0x10200000,bytes,0x10000000,0x300000,true));
    assert(!vinet_shared_range_valid(0x10000000,bytes,0x10000000,0x500000,false));
    assert(!vinet_shared_range_valid(0x10000000,bytes,0x10100000,0x500000,true));
    assert(!vinet_shared_range_valid(UINTPTR_MAX-0x1000,bytes,UINTPTR_MAX-0x1000,0x500000,true));
    assert(!vinet_shared_range_valid(0,bytes,0x10000000,0x500000,true));
    assert(vinet_shared_same_pair(0x10000000,0x10200000,0x10200000,0x10000000));
    assert(vinet_shared_same_pair(0x10000000,0x10200000,0x10000000,0x10200000));
    assert(!vinet_shared_same_pair(0x10000000,0x10200000,0x10200000,0x10000000+4));
    assert(!vinet_shared_same_pair(1,1,1,1));
    /* Device regression: first frame 2 has exact frame-distance; next
       Begin index 1 aliases both pointers. Retain validated pair for handle. */
    VinetSharedPair known={0x10000000,0x101fe000}, empty={0}, resolved={0};
    VinetSharedPair alias0={known.first,known.first}, alias1={known.second,known.second};
    assert(vinet_shared_resolve_pair(empty,known,0x500000,960,544,960,&resolved)==VINET_PAIR_FRESH);
    assert(resolved.first==known.first && resolved.second==known.second);
    assert(vinet_shared_resolve_pair(known,alias0,0x500000,960,544,960,&resolved)==VINET_PAIR_CACHED);
    assert(resolved.first==known.first && resolved.second==known.second);
    assert(vinet_shared_resolve_pair(known,alias1,0x500000,960,544,960,&resolved)==VINET_PAIR_CACHED);
    assert(vinet_shared_resolve_pair(empty,alias0,0x500000,960,544,960,&resolved)==VINET_PAIR_WAIT);
    assert(!resolved.first && !resolved.second);
    assert(vinet_shared_resolve_pair(known,(VinetSharedPair){0x20000000,0x20000000},0x500000,960,544,960,&resolved)==VINET_PAIR_INVALID);
    assert(vinet_shared_resolve_pair(known,(VinetSharedPair){known.second,known.first},0x500000,960,544,960,&resolved)==VINET_PAIR_INVALID);
    assert(vinet_shared_resolve_pair(known,(VinetSharedPair){known.first,0},0x500000,960,544,960,&resolved)==VINET_PAIR_CACHED);
    assert(vinet_shared_resolve_pair(known,empty,0x500000,960,544,960,&resolved)==VINET_PAIR_INVALID);
    assert(vinet_shared_back_slot(1)==0);
    assert(vinet_shared_back_slot(2)==1);
    assert(vinet_shared_back_slot(0)==-1);
    assert(vinet_shared_back_slot(-1)==-1);
    assert(vinet_shared_back_slot(3)==-1);
    assert(vinet_shared_back_slot(INT32_MAX)==-1);
    const size_t pitch=1024, n=pitch*VINET_HEIGHT;
    uint32_t *buf=malloc((n+2)*sizeof(*buf)); assert(buf);
    for(size_t i=0;i<n+2;++i) buf[i]=0xdeadbeef;
    diagnostic_draw_system(buf+1,pitch,true,1,2);
    assert(buf[0]==0xdeadbeef && buf[n+1]==0xdeadbeef);
    for(size_t y=0;y<VINET_HEIGHT;++y) {
        for(size_t x=0;x<VINET_WIDTH;++x) assert((buf[1+y*pitch+x]>>24)==0xff);
        for(size_t x=VINET_WIDTH;x<pitch;++x) assert(buf[1+y*pitch+x]==0xdeadbeef);
    }
    diagnostic_draw_system(buf+1,959,false,UINT32_MAX,UINT32_MAX);
    assert(buf[1]==0xff201710);
    diagnostic_draw_system(buf+1,pitch,true,256u|2u,3);
    assert(buf[0]==0xdeadbeef && buf[n+1]==0xdeadbeef);
    diagnostic_draw_system(buf+1,pitch,false,UINT32_MAX,UINT32_MAX);
    assert(buf[0]==0xdeadbeef && buf[n+1]==0xdeadbeef);
    free(buf);
    puts("PASS: lifecycle gating, SharedFb indices 1/2, swapped and separate layouts, writable kernel range checks, alias regression and same-handle pair cache, back-slot selection, padded framebuffer and renderer bounds.");
}
