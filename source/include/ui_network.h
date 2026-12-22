#ifndef VINET_UI_NETWORK_H
#define VINET_UI_NETWORK_H
#include <stdbool.h>
#include <stdint.h>
typedef struct {
    bool loaded,module_owned,net_owned,ctl_owned,poisoned;
    int pool;
    uint64_t retry_at;
    int last_state,last_device,last_wifi,last_kind;
} VinetUiNetwork;
#define VINET_UI_NETWORK_INIT {.pool=-1,.last_state=-999,.last_device=-999,.last_wifi=-999,.last_kind=-999}
unsigned vinet_ui_network_poll(VinetUiNetwork *n,uint64_t now);
void vinet_ui_network_end(VinetUiNetwork *n);
#endif
