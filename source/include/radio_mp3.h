#ifndef VINET_RADIO_MP3_H
#define VINET_RADIO_MP3_H
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include "stream_info.h"
#define VINET_RADIO_URL_FILE "ux0:/data/VINETRADIO/radio-test-url.txt"
#define VINET_RADIO_DEFAULT_URL "http://ep256.hostingradio.ru:8052/europaplus256.mp3"
#define VINET_RADIO_BASE_FRAMES 32768u
#define VINET_RADIO_BASE_PREFILL_FRAMES 16384u
#define VINET_RADIO_QUEUE_FRAMES 65536u
#define VINET_RADIO_PREFILL_FRAMES 49152u
#define VINET_RADIO_RETRY_US 7000000u
#define VINET_RADIO_LOCAL_MP3 "app0:/diagnostic.mp3"
#define VINET_RADIO_LOCAL_AAC "app0:/diagnostic.aac"
#define VINET_RADIO_TEST_AAC_URL "https://radiorecord.hostingradio.ru/rr_main96.aacp"
#define VINET_RADIO_JOIN_US 16000000u
/* Service command owner configures only while the producer is joined. */
bool vinet_radio_set_policy(unsigned buffer_kib,int reconnect_attempts);
#ifdef VINET_UI_0615_RELEASE
bool vinet_radio_set_stream_policy(unsigned kib,int retries,unsigned seconds);
bool vinet_radio_buffer_oom(void);
#endif
bool vinet_radio_set_url(const char *url);
bool vinet_radio_start(void);
bool vinet_radio_start_local(void);
bool vinet_radio_start_local_aac(void);
bool vinet_radio_end(void);
#ifdef VINET_UI_0622_RELEASE
bool vinet_radio_end_keep(void);
bool vinet_radio_release_reserve(void);
#endif
bool vinet_radio_failed(void);
bool vinet_radio_reconnecting(void);
#ifdef VINET_UI_0619_RELEASE
bool vinet_radio_initial_buffering(void);
#endif
unsigned vinet_radio_buffered(void);
unsigned vinet_radio_prefill_frames(void);
bool vinet_radio_take(int16_t *dst,unsigned frames);
unsigned vinet_radio_network_kind(void);
uint64_t vinet_radio_traffic_bytes(void);
bool vinet_radio_stream_info(VinetStreamInfo *out);
void vinet_radio_events(void (*sink)(const char *,int));
#endif
