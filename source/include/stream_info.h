#ifndef VINET_STREAM_INFO_H
#define VINET_STREAM_INFO_H
#include <stdbool.h>
#include <stdint.h>
#include <string.h>
#define VINET_TITLE_CAP 192u
enum { VNET_UNKNOWN,VNET_OFF,VNET_CONNECTING,VNET_ON,VNET_WIFI,VNET_MOBILE };
enum { VINET_CODEC_UNKNOWN=0, VINET_CODEC_MP3=1, VINET_CODEC_AAC=2 };
typedef struct {
    uint32_t codec, sample_rate, bitrate_kbps, channels;
    char title[VINET_TITLE_CAP]; /* sanitized, NUL-terminated UTF-8 */
} VinetStreamInfo;
_Static_assert(sizeof(VinetStreamInfo)==208,"stream IPC layout");
static inline bool vinet_stream_info_valid(const VinetStreamInfo *s) {
    return s && s->codec<=VINET_CODEC_AAC && s->channels<=2 &&
        (!s->sample_rate || (s->sample_rate>=7350 && s->sample_rate<=96000)) &&
        s->bitrate_kbps<=2500 && memchr(s->title,0,sizeof(s->title))!=NULL;
}
#endif
