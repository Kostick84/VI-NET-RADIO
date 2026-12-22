#ifndef VINET_SHARED_GUARD_H
#define VINET_SHARED_GUARD_H
#include <stdint.h>
#include <stdbool.h>
#include <stddef.h>
/* A preliminary check, never evidence that a pointer can be written.
   Two slots may be in either virtual address order or separate mappings. */
bool vinet_shared_layout(uintptr_t base, uintptr_t second, int bytes,
                         int width, int height, int stride);
size_t vinet_shared_frame_bytes(int width, int height, int stride);
/* Both indices observed on the device may be candidates; only a successful
   Begin, followed by the access/range checks, permits a CPU write. */
bool vinet_shared_candidate(int index, uintptr_t base, uintptr_t second,
                            int bytes, int width, int height, int stride);
/* Begin itself does not perform a CPU write. Allow the SDK handshake even
   if GetInfo's pre-handoff pointers are incomplete or overlap. */
bool vinet_shared_handshake_candidate(int index, int bytes,
                                      int width, int height, int stride);
/* Validate containment in actual kernel-reported mapped memory. */
bool vinet_shared_range_valid(uintptr_t ptr, size_t frame_bytes,
                              uintptr_t mapped_base, size_t mapped_bytes,
                              bool writable);
bool vinet_shared_same_pair(uintptr_t a, uintptr_t b,
                            uintptr_t c, uintptr_t d);
typedef struct { uintptr_t first, second; } VinetSharedPair;
typedef enum { VINET_PAIR_INVALID=-1, VINET_PAIR_WAIT=0,
               VINET_PAIR_FRESH=1, VINET_PAIR_CACHED=2 } VinetPairResult;
/* Resolve Begin's reported slots using only a pair previously verified within
   the SAME open handle. This is a structural decision, not permission to write.
   If no complete pair has ever been seen, an alias is a wait, not permission. */
VinetPairResult vinet_shared_resolve_pair(VinetSharedPair cache,
    VinetSharedPair observed, int bytes, int width, int height, int stride,
    VinetSharedPair *result);
/* After successful Begin, indices 1 and 2 select the opposite slot. */
int vinet_shared_back_slot(int index);
#endif
