#ifndef VINET_LIFECYCLE_H
#define VINET_LIFECYCLE_H
#include <stdbool.h>
#include <stdint.h>
typedef enum { VINET_ACTIVATE, VINET_DEACTIVATE, VINET_RESUME, VINET_QUIT } VinetEvent;
typedef struct {
    bool active, overlay, state_known, quit;
    unsigned generation;
} VinetLifecycle;
void vinet_lifecycle_event(VinetLifecycle *s, VinetEvent e);
void vinet_lifecycle_observe(VinetLifecycle *s, bool known, bool overlay);
bool vinet_lifecycle_can_present(const VinetLifecycle *s);
#endif
