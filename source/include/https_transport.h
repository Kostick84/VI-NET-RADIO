#ifndef VINET_HTTPS_TRANSPORT_H
#define VINET_HTTPS_TRANSPORT_H
#include <stdatomic.h>
#include <stddef.h>
#include <stdint.h>
#include <stdbool.h>
typedef struct VinetHttps VinetHttps;
/* Native SceNet/NetCtl must already be initialized. The caller owns them. */
VinetHttps *vinet_https_open(const char *url, const atomic_bool *cancel,
                            void (*event)(const char *,int), const char **headers,
                            unsigned *header_len);
VinetHttps *vinet_https_open_retry(const char *url,const atomic_bool *cancel,void (*event)(const char *,int),const char **headers,unsigned *header_len,bool *retryable);
/* round>=2 is a fresh, fully torn-down native network attempt. */
VinetHttps *vinet_https_open_round(const char *url,const atomic_bool *cancel,void (*event)(const char *,int),const char **headers,unsigned *header_len,bool *retryable,unsigned round);
/* Plain HTTP may redirect to HTTP or verified HTTPS, never the reverse. */
VinetHttps *vinet_http_open_round(const char *url,const atomic_bool *cancel,void (*event)(const char *,int),const char **headers,unsigned *header_len,bool *retryable,unsigned round);
/* Recovery is scoped to this playback token. TLS 1.2/1.3 only; certificates
   always verified. 0 = normal; 12/13 = previously stalled body profile. */
VinetHttps *vinet_transport_open_recovery(const char *url,const atomic_bool *cancel,void (*event)(const char *,int),const char **headers,unsigned *header_len,bool *retryable,unsigned round,unsigned stalled_profile);
/* Stage 1: bounded compressed read-ahead, stage 2: additionally request
   no ICY and optional receive socket tuning. socket_allowed is native-pool-budget-gated. */
VinetHttps *vinet_transport_open_receive_profile(const char *url,const atomic_bool *cancel,void (*event)(const char *,int),const char **headers,unsigned *header_len,bool *retryable,unsigned round,unsigned stalled_profile,unsigned receive_stage,bool socket_allowed);
/* Optional TCP MSS on recovery only; ordinary body and metadata handling. */
VinetHttps *vinet_transport_open_segment_profile(const char *url,const atomic_bool *cancel,void (*event)(const char *,int),const char **headers,unsigned *header_len,bool *retryable,unsigned round,unsigned stalled_profile,unsigned segment_stage);
bool vinet_transport_prefill(VinetHttps *s);
void vinet_transport_pump(VinetHttps *s);
#ifdef VINET_UI_0615_RELEASE
bool vinet_transport_attach_buffer(VinetHttps *s,void *memory,size_t bytes);
unsigned vinet_transport_buffered(const VinetHttps *s);
uint64_t vinet_transport_received(const VinetHttps *s);
void vinet_transport_stream_prefill(VinetHttps *s);
#ifdef VINET_UI_0619_RELEASE
/* Single-owner, one ring; a boundary separates old and new HTTP/ICY epochs. */
void vinet_transport_enable_fast(VinetHttps *s);
bool vinet_transport_fast_used(const VinetHttps *s);
bool vinet_transport_take_reconnected(VinetHttps *s,const char **headers,unsigned *header_len);
#endif
#endif
/* Early stall: 1 = plain HTTP, 12/13 = negotiated TLS version. */
unsigned vinet_transport_early_stall_profile(const VinetHttps *s);
int vinet_https_read(VinetHttps *s, void *buf, unsigned len);
void vinet_https_close(VinetHttps *s);
#endif
