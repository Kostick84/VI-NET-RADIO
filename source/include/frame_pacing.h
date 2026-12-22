#ifndef VINET_FRAME_PACING_H
#define VINET_FRAME_PACING_H
#include <stdint.h>
#define VINET_FRAME_15_US 66667ull
#define VINET_FRAME_20_US 50000ull
/* Compare 15/20 directly on the same hardware and build. */
static inline uint64_t vinet_frame_toggle(uint64_t period)
{
    return period==VINET_FRAME_15_US?VINET_FRAME_20_US:VINET_FRAME_15_US;
}
static inline unsigned vinet_frame_fps(uint64_t period)
{
    return period==VINET_FRAME_20_US?20u:15u;
}
/* No catch-up burst after a lengthy driver call. Period is measured from
   actual start of presentation, not from end of prior frame. */
static inline uint64_t vinet_frame_next(uint64_t start,uint64_t end,uint64_t period)
{
    uint64_t next=start+period;
    return next>end?next:end+period;
}
#endif
