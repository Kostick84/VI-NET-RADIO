#ifndef VINET_BG_MEMORY_PROBE_H
#define VINET_BG_MEMORY_PROBE_H
/* Once at valid service startup; diagnostic only, never blocks playback
   because a memory grow was denied. No repeated requests on reconnect. */
void vinet_bg_memory_probe(void);
#endif
