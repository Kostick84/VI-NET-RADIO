#include "lifecycle.h"
void vinet_lifecycle_event(VinetLifecycle *s, VinetEvent e)
{
    switch(e) {
    case VINET_ACTIVATE:
        if (!s->active) ++s->generation;
        s->active = true;
        break;
    case VINET_DEACTIVATE:
        s->active = false;
        break;
    case VINET_RESUME:
        /* Resume from sleep does not itself grant foreground ownership. */
        if (s->active) ++s->generation;
        break;
    case VINET_QUIT:
        s->quit = true;
        s->active = false;
        break;
    }
}
void vinet_lifecycle_observe(VinetLifecycle *s, bool known, bool overlay)
{
    if (known && !overlay && (!s->state_known || s->overlay))
        ++s->generation;
    s->state_known = known;
    s->overlay = overlay;
}
bool vinet_lifecycle_can_present(const VinetLifecycle *s)
{
    return s->active && s->state_known && !s->overlay && !s->quit;
}
