#ifndef VINET_AUDIO_PROBE_H
#define VINET_AUDIO_PROBE_H
#include <stdbool.h>
#include "stream_info.h"
typedef enum { VINET_AUDIO_STOPPED=0,VINET_AUDIO_STARTING,VINET_AUDIO_PLAYING,
               VINET_AUDIO_STOPPING,VINET_AUDIO_ERROR,VINET_AUDIO_RECONNECTING,VINET_AUDIO_BUFFERING } VinetAudioState;
/* Main-thread commands; worker owns AppMgr BGM and AudioOut port. */
bool vinet_audio_init(void);
bool vinet_audio_play(void);
enum { VINET_SOURCE_RADIO=0, VINET_SOURCE_TONE=1, VINET_SOURCE_LOCAL_MP3=2, VINET_SOURCE_LOCAL_AAC=3 };
bool vinet_audio_play_profile(bool main_test);
bool vinet_audio_play_source(unsigned source);
unsigned vinet_audio_source(void);
#ifdef VINET_BG_CLIENT
bool vinet_audio_play_url(const char *url);
#ifdef VINET_UI_0615_RELEASE
void vinet_audio_buffer_policy(unsigned kib,unsigned seconds);
bool vinet_audio_buffer_oom(void);
#endif
const char *vinet_audio_station_url(void);
const VinetStreamInfo *vinet_audio_stream_info(void);
unsigned vinet_audio_network_kind(void);
uint64_t vinet_audio_received_bytes(void);
uint64_t vinet_audio_played_seconds(void);
#endif
/* The selected test profile is encoded with the command. */
bool vinet_audio_main_test(void);
bool vinet_audio_stop(void);
bool vinet_audio_shutdown(void);
#ifdef VINET_OWNER_EXIT_PROBE
/* Confirmed destruction of the UI owner only; never on ordinary suspend. */
void vinet_audio_owner_terminated(void);
#endif
/* Only true after worker initialization and no unreleased resources. */
bool vinet_audio_retryable(void);
void vinet_audio_drain_log(void);
VinetAudioState vinet_audio_state(void);
unsigned vinet_audio_blocks(void);
unsigned vinet_audio_content_blocks(void);
#endif
