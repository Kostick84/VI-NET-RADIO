#include "shared_guard.h"
#include "diagnostic.h"

size_t vinet_shared_frame_bytes(int width, int height, int stride)
{
    if (width != VINET_WIDTH || height != VINET_HEIGHT ||
        stride < width || stride > 2048)
        return 0;
    return (size_t)stride * (size_t)height * sizeof(uint32_t);
}

bool vinet_shared_layout(uintptr_t base, uintptr_t second, int bytes,
                         int width, int height, int stride)
{
    size_t frame = vinet_shared_frame_bytes(width, height, stride);
    if (!base || !second || (base & 3u) || (second & 3u) || !frame ||
        bytes <= 0 || (size_t)bytes > 16u * 1024u * 1024u)
        return false;
    /* The SharedFb size limits total frame storage, not the order or
       distance of two virtual mappings. Never add unchecked pointers. */
    if (frame > (size_t)bytes / 2u ||
        frame > UINTPTR_MAX - base || frame > UINTPTR_MAX - second)
        return false;
    uintptr_t gap = base > second ? base - second : second - base;
    return gap >= frame;
}

bool vinet_shared_candidate(int index, uintptr_t base, uintptr_t second,
                            int bytes, int width, int height, int stride)
{
    return (index == 1 || index == 2) &&
           vinet_shared_layout(base, second, bytes, width, height, stride);
}

bool vinet_shared_handshake_candidate(int index,int bytes,
                                      int width,int height,int stride)
{
    size_t frame=vinet_shared_frame_bytes(width,height,stride);
    return (index==1 || index==2) && frame && bytes>0 &&
           (size_t)bytes<=16u*1024u*1024u && frame<=(size_t)bytes/2u;
}

bool vinet_shared_range_valid(uintptr_t ptr, size_t frame_bytes,
                             uintptr_t mapped_base, size_t mapped_bytes,
                             bool writable)
{
    if (!writable || !ptr || !mapped_base || !frame_bytes ||
        ptr < mapped_base || mapped_bytes > UINTPTR_MAX - mapped_base ||
        frame_bytes > UINTPTR_MAX - ptr || frame_bytes > mapped_bytes)
        return false;
    return ptr - mapped_base <= mapped_bytes - frame_bytes;
}

bool vinet_shared_same_pair(uintptr_t a, uintptr_t b, uintptr_t c, uintptr_t d)
{
    return a != b && ((a == c && b == d) || (a == d && b == c));
}

int vinet_shared_back_slot(int index)
{
    switch (index) {
    case 1: return 0;
    case 2: return 1;
    default: return -1;
    }
}

VinetPairResult vinet_shared_resolve_pair(VinetSharedPair cache,
    VinetSharedPair observed,int bytes,int width,int height,int stride,
    VinetSharedPair *result)
{
    if (!result) return VINET_PAIR_INVALID;
    *result=(VinetSharedPair){0};
    bool observed_valid=vinet_shared_layout(observed.first,observed.second,
                                           bytes,width,height,stride);
    bool cache_valid=vinet_shared_layout(cache.first,cache.second,
                                       bytes,width,height,stride);
    if (!cache_valid) {
        if (observed_valid) {
            *result=observed;
            return VINET_PAIR_FRESH;
        }
        /* Missing/duplicated pointers are a transient state, not a pair. */
        if (!observed.first || !observed.second || observed.first==observed.second)
            return VINET_PAIR_WAIT;
        return VINET_PAIR_INVALID;
    }
    if (observed_valid) {
        /* Slot identities are stable for the open handle. Reopen if the SDK
           reports another distinct pair or an unexpected reversed ordering. */
        if (observed.first!=cache.first || observed.second!=cache.second)
            return VINET_PAIR_INVALID;
    } else {
        /* Known aliases are typical at index 1. Reject new pointers and
           partial data containing no known nonzero address. */
        if ((!observed.first && !observed.second) ||
            (observed.first && observed.first!=cache.first && observed.first!=cache.second) ||
            (observed.second && observed.second!=cache.first && observed.second!=cache.second))
            return VINET_PAIR_INVALID;
    }
    *result=cache;
    return VINET_PAIR_CACHED;
}
