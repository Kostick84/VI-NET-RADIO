#ifndef VINET_SETTINGS_H
#define VINET_SETTINGS_H
#include "i18n.h"
#define VINET_SETTINGS_PATH "ux0:/data/VINETRADIO/settings.ini"
typedef struct {
    char last_station_url[VINET_URL_CAP],last_group_file[VINET_GROUP_FILE_CAP];
    unsigned light, touch_enabled, compressed_buffer_kib, language, last_group;
    int reconnect_attempts;
#ifdef VINET_UI_0622_RELEASE
    unsigned quick_control;
#ifdef VINET_UI_0623_RELEASE
    unsigned show_clock;
#endif
#endif
#ifdef VINET_UI_0615_RELEASE
    unsigned reconnect_seconds;
#endif
} VinetSettings;
void vinet_settings_defaults(VinetSettings *s);
bool vinet_settings_parse(VinetSettings *s,const char *data,size_t len);
int vinet_settings_format(const VinetSettings *s,char *data,size_t cap);
/* false = existing file unreadable/incompatible; do not overwrite. */
bool vinet_settings_load(VinetSettings *s);
bool vinet_settings_new_file(void);
bool vinet_settings_save(const VinetSettings *s);
#endif
