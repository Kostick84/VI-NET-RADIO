#ifndef VINET_LOG_H
#define VINET_LOG_H
#include <stdbool.h>
#define VINET_DATA_DIR "ux0:/data/VINETRADIO"
/* Persistent requested mode. The application latches it once at startup. */
#define VINET_LOG_SWITCH VINET_DATA_DIR "/enable-logs.txt"
#if defined(VINET_BG_SERVICE) && defined(VINET_RELEASE_100)
#define VINET_LOG_PATH VINET_DATA_DIR "/log-bg-service-100.txt"
#define VINET_OLD_LOG_PATH VINET_DATA_DIR "/log-bg-service-100.old.txt"
#elif defined(VINET_BG_CLIENT) && defined(VINET_RELEASE_100)
#define VINET_LOG_PATH VINET_DATA_DIR "/log-bg-client-100.txt"
#define VINET_OLD_LOG_PATH VINET_DATA_DIR "/log-bg-client-100.old.txt"
#elif defined(VINET_BG_SERVICE) && defined(VINET_UI_0623_RELEASE)
#define VINET_LOG_PATH VINET_DATA_DIR "/log-bg-service-0623.txt"
#define VINET_OLD_LOG_PATH VINET_DATA_DIR "/log-bg-service-0623.old.txt"
#elif defined(VINET_BG_CLIENT) && defined(VINET_UI_0623_RELEASE)
#define VINET_LOG_PATH VINET_DATA_DIR "/log-bg-client-0623.txt"
#define VINET_OLD_LOG_PATH VINET_DATA_DIR "/log-bg-client-0623.old.txt"
#elif defined(VINET_BG_SERVICE) && defined(VINET_UI_0622_RELEASE)
#define VINET_LOG_PATH VINET_DATA_DIR "/log-bg-service-0622.txt"
#define VINET_OLD_LOG_PATH VINET_DATA_DIR "/log-bg-service-0622.old.txt"
#elif defined(VINET_BG_CLIENT) && defined(VINET_UI_0622_RELEASE)
#define VINET_LOG_PATH VINET_DATA_DIR "/log-bg-client-0622.txt"
#define VINET_OLD_LOG_PATH VINET_DATA_DIR "/log-bg-client-0622.old.txt"
#elif defined(VINET_BG_SERVICE) && defined(VINET_UI_0621_RELEASE)
#define VINET_LOG_PATH VINET_DATA_DIR "/log-bg-service-0621.txt"
#define VINET_OLD_LOG_PATH VINET_DATA_DIR "/log-bg-service-0621.old.txt"
#elif defined(VINET_BG_CLIENT) && defined(VINET_UI_0621_RELEASE)
#define VINET_LOG_PATH VINET_DATA_DIR "/log-bg-client-0621.txt"
#define VINET_OLD_LOG_PATH VINET_DATA_DIR "/log-bg-client-0621.old.txt"
#elif defined(VINET_BG_SERVICE) && defined(VINET_UI_0620_RELEASE)
#define VINET_LOG_PATH VINET_DATA_DIR "/log-bg-service-0620.txt"
#define VINET_OLD_LOG_PATH VINET_DATA_DIR "/log-bg-service-0620.old.txt"
#elif defined(VINET_BG_CLIENT) && defined(VINET_UI_0620_RELEASE)
#define VINET_LOG_PATH VINET_DATA_DIR "/log-bg-client-0620.txt"
#define VINET_OLD_LOG_PATH VINET_DATA_DIR "/log-bg-client-0620.old.txt"
#elif defined(VINET_BG_SERVICE) && defined(VINET_UI_0619_RELEASE)
#define VINET_LOG_PATH VINET_DATA_DIR "/log-bg-service-0619.txt"
#define VINET_OLD_LOG_PATH VINET_DATA_DIR "/log-bg-service-0619.old.txt"
#elif defined(VINET_BG_CLIENT) && defined(VINET_UI_0619_RELEASE)
#define VINET_LOG_PATH VINET_DATA_DIR "/log-bg-client-0619.txt"
#define VINET_OLD_LOG_PATH VINET_DATA_DIR "/log-bg-client-0619.old.txt"
#elif defined(VINET_BG_SERVICE) && defined(VINET_UI_0618_RELEASE)
#define VINET_LOG_PATH VINET_DATA_DIR "/log-bg-service-0618.txt"
#define VINET_OLD_LOG_PATH VINET_DATA_DIR "/log-bg-service-0618.old.txt"
#elif defined(VINET_BG_CLIENT) && defined(VINET_UI_0618_RELEASE)
#define VINET_LOG_PATH VINET_DATA_DIR "/log-bg-client-0618.txt"
#define VINET_OLD_LOG_PATH VINET_DATA_DIR "/log-bg-client-0618.old.txt"
#elif defined(VINET_BG_SERVICE) && defined(VINET_UI_0617_RELEASE)
#define VINET_LOG_PATH VINET_DATA_DIR "/log-bg-service-0617.txt"
#define VINET_OLD_LOG_PATH VINET_DATA_DIR "/log-bg-service-0617.old.txt"
#elif defined(VINET_BG_CLIENT) && defined(VINET_UI_0617_RELEASE)
#define VINET_LOG_PATH VINET_DATA_DIR "/log-bg-client-0617.txt"
#define VINET_OLD_LOG_PATH VINET_DATA_DIR "/log-bg-client-0617.old.txt"
#elif defined(VINET_BG_SERVICE) && defined(VINET_MEM5_EXPERIMENT)
#define VINET_LOG_PATH VINET_DATA_DIR "/log-bg-service-0616.txt"
#define VINET_OLD_LOG_PATH VINET_DATA_DIR "/log-bg-service-0616.old.txt"
#elif defined(VINET_BG_CLIENT) && defined(VINET_MEM5_EXPERIMENT)
#define VINET_LOG_PATH VINET_DATA_DIR "/log-bg-client-0616.txt"
#define VINET_OLD_LOG_PATH VINET_DATA_DIR "/log-bg-client-0616.old.txt"
#elif defined(VINET_BG_SERVICE) && defined(VINET_UI_0612_RELEASE)
#define VINET_LOG_PATH VINET_DATA_DIR "/log-bg-service-0612.txt"
#define VINET_OLD_LOG_PATH VINET_DATA_DIR "/log-bg-service-0612.old.txt"
#elif defined(VINET_BG_CLIENT) && defined(VINET_UI_0612_RELEASE)
#define VINET_LOG_PATH VINET_DATA_DIR "/log-bg-client-0612.txt"
#define VINET_OLD_LOG_PATH VINET_DATA_DIR "/log-bg-client-0612.old.txt"
#elif defined(VINET_BG_SERVICE) && defined(VINET_UI_0611_RELEASE)
#define VINET_LOG_PATH VINET_DATA_DIR "/log-bg-service-0611.txt"
#define VINET_OLD_LOG_PATH VINET_DATA_DIR "/log-bg-service-0611.old.txt"
#elif defined(VINET_BG_CLIENT) && defined(VINET_UI_0611_RELEASE)
#define VINET_LOG_PATH VINET_DATA_DIR "/log-bg-client-0611.txt"
#define VINET_OLD_LOG_PATH VINET_DATA_DIR "/log-bg-client-0611.old.txt"
#elif defined(VINET_BG_SERVICE) && defined(VINET_UI_0610_RELEASE)
#define VINET_LOG_PATH VINET_DATA_DIR "/log-bg-service-0610.txt"
#define VINET_OLD_LOG_PATH VINET_DATA_DIR "/log-bg-service-0610.old.txt"
#elif defined(VINET_BG_CLIENT) && defined(VINET_UI_0610_RELEASE)
#define VINET_LOG_PATH VINET_DATA_DIR "/log-bg-client-0610.txt"
#define VINET_OLD_LOG_PATH VINET_DATA_DIR "/log-bg-client-0610.old.txt"
#elif defined(VINET_BG_SERVICE) && defined(VINET_UI_069_RELEASE)
#define VINET_LOG_PATH VINET_DATA_DIR "/log-bg-service-069.txt"
#define VINET_OLD_LOG_PATH VINET_DATA_DIR "/log-bg-service-069.old.txt"
#elif defined(VINET_BG_CLIENT) && defined(VINET_UI_069_RELEASE)
#define VINET_LOG_PATH VINET_DATA_DIR "/log-bg-client-069.txt"
#define VINET_OLD_LOG_PATH VINET_DATA_DIR "/log-bg-client-069.old.txt"
#elif defined(VINET_BG_SERVICE) && defined(VINET_UI_068_RELEASE)
#define VINET_LOG_PATH VINET_DATA_DIR "/log-bg-service-068.txt"
#define VINET_OLD_LOG_PATH VINET_DATA_DIR "/log-bg-service-068.old.txt"
#elif defined(VINET_BG_CLIENT) && defined(VINET_UI_068_RELEASE)
#define VINET_LOG_PATH VINET_DATA_DIR "/log-bg-client-068.txt"
#define VINET_OLD_LOG_PATH VINET_DATA_DIR "/log-bg-client-068.old.txt"
#elif defined(VINET_BG_SERVICE) && defined(VINET_UI_067_RELEASE)
#define VINET_LOG_PATH VINET_DATA_DIR "/log-bg-service-067.txt"
#define VINET_OLD_LOG_PATH VINET_DATA_DIR "/log-bg-service-067.old.txt"
#elif defined(VINET_BG_CLIENT) && defined(VINET_UI_067_RELEASE)
#define VINET_LOG_PATH VINET_DATA_DIR "/log-bg-client-067.txt"
#define VINET_OLD_LOG_PATH VINET_DATA_DIR "/log-bg-client-067.old.txt"
#elif defined(VINET_BG_SERVICE) && defined(VINET_UI_066_RELEASE)
#define VINET_LOG_PATH VINET_DATA_DIR "/log-bg-service-066.txt"
#define VINET_OLD_LOG_PATH VINET_DATA_DIR "/log-bg-service-066.old.txt"
#elif defined(VINET_BG_CLIENT) && defined(VINET_UI_066_RELEASE)
#define VINET_LOG_PATH VINET_DATA_DIR "/log-bg-client-066.txt"
#define VINET_OLD_LOG_PATH VINET_DATA_DIR "/log-bg-client-066.old.txt"
#elif defined(VINET_BG_SERVICE) && defined(VINET_UI_065_RELEASE)
#define VINET_LOG_PATH VINET_DATA_DIR "/log-bg-service-065.txt"
#define VINET_OLD_LOG_PATH VINET_DATA_DIR "/log-bg-service-065.old.txt"
#elif defined(VINET_BG_CLIENT) && defined(VINET_UI_065_RELEASE)
#define VINET_LOG_PATH VINET_DATA_DIR "/log-bg-client-065.txt"
#define VINET_OLD_LOG_PATH VINET_DATA_DIR "/log-bg-client-065.old.txt"
#elif defined(VINET_BG_SERVICE) && defined(VINET_UI_064_RELEASE)
#define VINET_LOG_PATH VINET_DATA_DIR "/log-bg-service-064.txt"
#define VINET_OLD_LOG_PATH VINET_DATA_DIR "/log-bg-service-064.old.txt"
#elif defined(VINET_BG_CLIENT) && defined(VINET_UI_064_RELEASE)
#define VINET_LOG_PATH VINET_DATA_DIR "/log-bg-client-064.txt"
#define VINET_OLD_LOG_PATH VINET_DATA_DIR "/log-bg-client-064.old.txt"
#elif defined(VINET_BG_SERVICE) && defined(VINET_UI_063_RELEASE)
#define VINET_LOG_PATH VINET_DATA_DIR "/log-bg-service-063.txt"
#define VINET_OLD_LOG_PATH VINET_DATA_DIR "/log-bg-service-063.old.txt"
#elif defined(VINET_BG_CLIENT) && defined(VINET_UI_063_RELEASE)
#define VINET_LOG_PATH VINET_DATA_DIR "/log-bg-client-063.txt"
#define VINET_OLD_LOG_PATH VINET_DATA_DIR "/log-bg-client-063.old.txt"
#elif defined(VINET_BG_SERVICE) && defined(VINET_UI_062_RELEASE)
#define VINET_LOG_PATH VINET_DATA_DIR "/log-bg-service-062.txt"
#define VINET_OLD_LOG_PATH VINET_DATA_DIR "/log-bg-service-062.old.txt"
#elif defined(VINET_BG_CLIENT) && defined(VINET_UI_062_RELEASE)
#define VINET_LOG_PATH VINET_DATA_DIR "/log-bg-client-062.txt"
#define VINET_OLD_LOG_PATH VINET_DATA_DIR "/log-bg-client-062.old.txt"
#elif defined(VINET_BG_SERVICE) && defined(VINET_UI_061_RELEASE)
#define VINET_LOG_PATH VINET_DATA_DIR "/log-bg-service-061.txt"
#define VINET_OLD_LOG_PATH VINET_DATA_DIR "/log-bg-service-061.old.txt"
#elif defined(VINET_BG_CLIENT) && defined(VINET_UI_061_RELEASE)
#define VINET_LOG_PATH VINET_DATA_DIR "/log-bg-client-061.txt"
#define VINET_OLD_LOG_PATH VINET_DATA_DIR "/log-bg-client-061.old.txt"
#elif defined(VINET_BG_SERVICE) && defined(VINET_UI_060_RELEASE)
#define VINET_LOG_PATH VINET_DATA_DIR "/log-bg-service-060.txt"
#define VINET_OLD_LOG_PATH VINET_DATA_DIR "/log-bg-service-060.old.txt"
#elif defined(VINET_BG_CLIENT) && defined(VINET_UI_060_RELEASE)
#define VINET_LOG_PATH VINET_DATA_DIR "/log-bg-client-060.txt"
#define VINET_OLD_LOG_PATH VINET_DATA_DIR "/log-bg-client-060.old.txt"
#elif defined(VINET_BG_SERVICE) && defined(VINET_TLS_RECOVERY_RELEASE)
#define VINET_LOG_PATH VINET_DATA_DIR "/log-bg-service-052.txt"
#define VINET_OLD_LOG_PATH VINET_DATA_DIR "/log-bg-service-052.old.txt"
#elif defined(VINET_BG_CLIENT) && defined(VINET_TLS_RECOVERY_RELEASE)
#define VINET_LOG_PATH VINET_DATA_DIR "/log-bg-client-052.txt"
#define VINET_OLD_LOG_PATH VINET_DATA_DIR "/log-bg-client-052.old.txt"
#elif defined(VINET_BG_SERVICE) && defined(VINET_IME_LIVE_RELEASE)
#define VINET_LOG_PATH VINET_DATA_DIR "/log-bg-service-051.txt"
#define VINET_OLD_LOG_PATH VINET_DATA_DIR "/log-bg-service-051.old.txt"
#elif defined(VINET_BG_CLIENT) && defined(VINET_IME_LIVE_RELEASE)
#define VINET_LOG_PATH VINET_DATA_DIR "/log-bg-client-051.txt"
#define VINET_OLD_LOG_PATH VINET_DATA_DIR "/log-bg-client-051.old.txt"
#elif defined(VINET_BG_SERVICE) && defined(VINET_GROUPS_RELEASE)
#define VINET_LOG_PATH VINET_DATA_DIR "/log-bg-service-050.txt"
#define VINET_OLD_LOG_PATH VINET_DATA_DIR "/log-bg-service-050.old.txt"
#elif defined(VINET_BG_CLIENT) && defined(VINET_GROUPS_RELEASE)
#define VINET_LOG_PATH VINET_DATA_DIR "/log-bg-client-050.txt"
#define VINET_OLD_LOG_PATH VINET_DATA_DIR "/log-bg-client-050.old.txt"
#elif defined(VINET_BG_SERVICE) && defined(VINET_REPEAT_ADOPT_PROBE)
#define VINET_LOG_PATH VINET_DATA_DIR "/log-bg-service-0414.txt"
#define VINET_OLD_LOG_PATH VINET_DATA_DIR "/log-bg-service-0414.old.txt"
#elif defined(VINET_BG_CLIENT) && defined(VINET_REPEAT_ADOPT_PROBE)
#define VINET_LOG_PATH VINET_DATA_DIR "/log-bg-client-0414.txt"
#define VINET_OLD_LOG_PATH VINET_DATA_DIR "/log-bg-client-0414.old.txt"
#elif defined(VINET_BG_SERVICE) && defined(VINET_LOCAL_ADOPT_PROBE)
#define VINET_LOG_PATH VINET_DATA_DIR "/log-bg-service-0412.txt"
#define VINET_OLD_LOG_PATH VINET_DATA_DIR "/log-bg-service-0412.old.txt"
#elif defined(VINET_BG_CLIENT) && defined(VINET_LOCAL_ADOPT_PROBE)
#define VINET_LOG_PATH VINET_DATA_DIR "/log-bg-client-0412.txt"
#define VINET_OLD_LOG_PATH VINET_DATA_DIR "/log-bg-client-0412.old.txt"
#elif defined(VINET_BG_SERVICE) && defined(VINET_BGM_RECOVERY_PROBE)
#define VINET_LOG_PATH VINET_DATA_DIR "/log-bg-service-0411.txt"
#define VINET_OLD_LOG_PATH VINET_DATA_DIR "/log-bg-service-0411.old.txt"
#elif defined(VINET_BG_CLIENT) && defined(VINET_BGM_RECOVERY_PROBE)
#define VINET_LOG_PATH VINET_DATA_DIR "/log-bg-client-0411.txt"
#define VINET_OLD_LOG_PATH VINET_DATA_DIR "/log-bg-client-0411.old.txt"
#elif defined(VINET_BG_SERVICE) && defined(VINET_POWER_PROBE)
#define VINET_LOG_PATH VINET_DATA_DIR "/log-bg-service-0410.txt"
#define VINET_OLD_LOG_PATH VINET_DATA_DIR "/log-bg-service-0410.old.txt"
#elif defined(VINET_BG_CLIENT) && defined(VINET_POWER_PROBE)
#define VINET_LOG_PATH VINET_DATA_DIR "/log-bg-client-0410.txt"
#define VINET_OLD_LOG_PATH VINET_DATA_DIR "/log-bg-client-0410.old.txt"
#elif defined(VINET_BG_SERVICE)
#define VINET_LOG_PATH VINET_DATA_DIR "/log-bg-service-049.txt"
#define VINET_OLD_LOG_PATH VINET_DATA_DIR "/log-bg-service-049.old.txt"
#elif defined(VINET_BG_CLIENT)
#define VINET_LOG_PATH VINET_DATA_DIR "/log-bg-client-049.txt"
#define VINET_OLD_LOG_PATH VINET_DATA_DIR "/log-bg-client-049.old.txt"
#elif defined(VINET_SYSTEM_TEST)
#define VINET_LOG_PATH VINET_DATA_DIR "/log-audio-028.txt"
#define VINET_OLD_LOG_PATH VINET_DATA_DIR "/log-audio-028.old.txt"
#else
#define VINET_LOG_PATH VINET_DATA_DIR "/log.txt"
#define VINET_OLD_LOG_PATH VINET_DATA_DIR "/log.old.txt"
#endif
bool vinet_log_init(void);
#ifdef VINET_UI_066_RELEASE
/* Do not change the running logger when the persistent switch is edited. */
bool vinet_log_requested(void);
bool vinet_log_set_requested(bool enabled);
bool vinet_log_session_enabled(void);
/* Service receives the mode latched by its owning UI, not the changed marker. */
bool vinet_log_init_mode(bool enabled);
#endif
bool vinet_log_event(const char *event, int result);
/* Producer is the application main thread. Bounded join on orderly exit. */
bool vinet_log_shutdown(void);
/* Service-only batch flush; no-op for the asynchronous UI logger. */
bool vinet_log_flush(void);
#endif
