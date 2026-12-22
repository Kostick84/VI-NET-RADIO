#include "radio_mp3.h"
#include "net_status.h"
#include "radio_url.h"
#include "mp3_stream.h"
#include "mp3_decoder.h"
#include "aac_decoder.h"
#include "icy_metadata.h"
#ifdef VINET_MODERN_TLS
#include "https_transport.h"
#include <malloc.h>
#endif
#include <psp2/libssl.h>
#include <psp2/sysmodule.h>
#include <psp2/net/net.h>
#include <psp2/net/netctl.h>
#include <psp2/net/http.h>
#include <psp2/io/fcntl.h>
#include <psp2/kernel/cpu.h>
#include <psp2/kernel/threadmgr.h>
#include <psp2/kernel/processmgr.h>
#include <psp2/kernel/sysmem.h>
#include <psp2/kernel/error.h>
#include <psp2/appmgr.h>
#include <stdatomic.h>
#include <stdint.h>
#include <string.h>
#include <strings.h>
#include <stdlib.h>
#include <limits.h>

enum { NET_MAX_BYTES=1024*1024, HTTP_BYTES=128*1024, SSL_BYTES=512*1024, URL_BYTES=512, INPUT_BYTES=8192, EVENTS=256 };
/* Keep the proven 128 KiB static queue for TLS. An optional separate
 * 128 KiB memblock extends it for HTTP/local only; it is never allocated
 * from the TLS/AAC heap. Capacity and pointer are immutable between
 * starting the producer and joining it. */
static _Alignas(64) int16_t queue[VINET_RADIO_BASE_FRAMES*2];
static int16_t *queue_extra;
static SceUID queue_mem=-1;
static unsigned queue_frames=VINET_RADIO_BASE_FRAMES;
static char active_url[URL_BYTES];
static atomic_uint head,tail,ev_head,ev_tail;
static atomic_bool cancel,failed,reconnecting;
#ifdef VINET_UI_0619_RELEASE
static atomic_bool initial_buffering;
bool vinet_radio_initial_buffering(void){return atomic_load(&initial_buffering);}
#endif
typedef struct {const char *name;int code;} Ev;
static Ev events[EVENTS];
static SceUID thread=-1;
static char selected_url[VINET_URL_CAP];
static unsigned preferred_pcm_kib=256;
static int max_retries=-1;
#ifdef VINET_UI_0615_RELEASE
static unsigned compressed_kib=256,retry_seconds=3;
static atomic_bool buffer_oom;
#if defined(VINET_UI_0622_RELEASE) && defined(VINET_MODERN_TLS)
static SceUID reserve_mem=-1;
static void *reserve_base;
static unsigned reserve_bytes;
static bool reserve_poisoned;
#endif
bool vinet_radio_buffer_oom(void){return atomic_load(&buffer_oom);}
bool vinet_radio_set_stream_policy(unsigned kib,int retries,unsigned seconds){
    if(thread>=0||queue_mem>=0||(kib!=128&&kib!=256&&kib!=512&&kib!=1024
#ifndef VINET_UI_0617_RELEASE
       &&kib!=2048
#endif
       )||
       (retries!=-1&&retries!=0&&retries!=3&&retries!=5&&retries!=10)||
       (seconds!=3&&seconds!=5&&seconds!=10))return false;
    compressed_kib=kib;retry_seconds=seconds;max_retries=retries;
    /* Preserve the proven default PCM queue independently of compressed bytes. */
    preferred_pcm_kib=256;
    return true;
}
#endif
static unsigned attempt_pcm_frames; /* producer only */
#ifdef VINET_UI_068_RELEASE
#define MEDIA_STALL_US 20000000ull
#endif
bool vinet_radio_set_policy(unsigned buffer_kib,int reconnect_attempts){
    if(thread>=0||queue_mem>=0||(buffer_kib!=128&&buffer_kib!=256&&buffer_kib!=512)||
       (reconnect_attempts!=-1&&reconnect_attempts!=0&&reconnect_attempts!=3&&reconnect_attempts!=5&&reconnect_attempts!=10))return false;
    preferred_pcm_kib=buffer_kib;max_retries=reconnect_attempts;return true;
}
bool vinet_radio_set_url(const char *url){
    if(!url||thread>=0||(*url&&!vinet_url_type(url,VINET_URL_CAP)))return false;
    memcpy(selected_url,url,strlen(url)+1);return true;
}
/* Single producer owns the ordinary structure. Publish an atomic word
 * snapshot on title/format/bitrate changes only; service can read without
 * locking or ever delaying the audio producer. */
static void ev(const char *name,int value);
static VinetStreamInfo stream_info;
static atomic_uint info_sequence;
/* Cumulative HTTP body bytes, including ICY. Only the network producer
 * writes; the service reads a consistent snapshot without a lock. */
static atomic_uint traffic_seq,traffic_lo,traffic_hi,network_kind;
unsigned vinet_radio_network_kind(void){return atomic_load(&network_kind);}
static void traffic_add(unsigned n){
    atomic_fetch_add(&traffic_seq,1);
    unsigned before=atomic_fetch_add(&traffic_lo,n);
    if(before>UINT_MAX-n)atomic_fetch_add(&traffic_hi,1);
    atomic_fetch_add(&traffic_seq,1);
}
uint64_t vinet_radio_traffic_bytes(void){
    static uint64_t last;
    for(unsigned attempt=0;attempt<3;attempt++){
        unsigned seq=atomic_load(&traffic_seq);
        if(seq&1u)continue;
        unsigned lo=atomic_load(&traffic_lo),hi=atomic_load(&traffic_hi);
        if(seq==atomic_load(&traffic_seq)){last=((uint64_t)hi<<32)|lo;break;}
    }
    return last;
}
static atomic_uint info_words[sizeof(VinetStreamInfo)/sizeof(uint32_t)];
static void info_publish(void){
    uint32_t words[sizeof(VinetStreamInfo)/sizeof(uint32_t)];
    memcpy(words,&stream_info,sizeof(words));
    atomic_fetch_add(&info_sequence,1);
    for(unsigned i=0;i<sizeof(words)/sizeof(words[0]);i++)atomic_store(&info_words[i],words[i]);
    atomic_fetch_add(&info_sequence,1);
}
bool vinet_radio_stream_info(VinetStreamInfo *out){
    if(!out)return false;
    for(unsigned attempt=0;attempt<3;attempt++){
        unsigned seq=atomic_load(&info_sequence);
        if(seq&1u)continue;
        uint32_t words[sizeof(VinetStreamInfo)/sizeof(uint32_t)];
        for(unsigned i=0;i<sizeof(words)/sizeof(words[0]);i++)words[i]=atomic_load(&info_words[i]);
        if(seq==atomic_load(&info_sequence)){memcpy(out,words,sizeof(words));return true;}
    }
    return false;
}
static void info_format(unsigned codec,unsigned rate,unsigned channels,unsigned bitrate){
    if(stream_info.codec==codec&&stream_info.sample_rate==rate&&
       stream_info.channels==channels&&(!bitrate||stream_info.bitrate_kbps==bitrate))return;
    if(stream_info.codec!=codec||stream_info.sample_rate!=rate||stream_info.channels!=channels)
        stream_info.bitrate_kbps=0;
    stream_info.codec=codec;stream_info.sample_rate=rate;stream_info.channels=channels;
    if(bitrate&&bitrate!=stream_info.bitrate_kbps){stream_info.bitrate_kbps=bitrate;ev("RADIO_INFO_KBPS",(int)bitrate);}
    info_publish();
}
static unsigned local_source; /* Set before thread creation, immutable until join. */
static void ev(const char *name,int value){
    unsigned h=atomic_load_explicit(&ev_head,memory_order_relaxed),t=atomic_load_explicit(&ev_tail,memory_order_acquire);
    if(h-t<EVENTS){events[h%EVENTS]=(Ev){name,value};atomic_store_explicit(&ev_head,h+1,memory_order_release);}
}
void vinet_radio_events(void (*sink)(const char *,int)){
    unsigned t=atomic_load_explicit(&ev_tail,memory_order_relaxed),h=atomic_load_explicit(&ev_head,memory_order_acquire);
    while(t!=h){Ev e=events[t%EVENTS];sink(e.name,e.code);t++;}
    atomic_store_explicit(&ev_tail,t,memory_order_release);
}
bool vinet_radio_reconnecting(void){return atomic_load_explicit(&reconnecting,memory_order_acquire);}
bool vinet_radio_failed(void){return atomic_load_explicit(&failed,memory_order_acquire);}
unsigned vinet_radio_buffered(void){
    unsigned t=atomic_load_explicit(&tail,memory_order_relaxed);
    return atomic_load_explicit(&head,memory_order_acquire)-t;
}
unsigned vinet_radio_prefill_frames(void){
    return queue_frames>=VINET_RADIO_QUEUE_FRAMES?VINET_RADIO_PREFILL_FRAMES:VINET_RADIO_BASE_PREFILL_FRAMES;
}
static int16_t *queue_slot(unsigned pos){
    unsigned index=pos&(queue_frames-1u);
    return index<VINET_RADIO_BASE_FRAMES?queue+2*index:queue_extra+2*(index-VINET_RADIO_BASE_FRAMES);
}
bool vinet_radio_take(int16_t *dst,unsigned frames){
    if(!dst||!frames||frames>queue_frames)return false;
    unsigned t=atomic_load_explicit(&tail,memory_order_relaxed),h=atomic_load_explicit(&head,memory_order_acquire);
    if(h-t<frames)return false;
    for(unsigned i=0;i<frames;i++){const int16_t *slot=queue_slot(t+i);dst[2*i]=slot[0];dst[2*i+1]=slot[1];}
    atomic_store_explicit(&tail,t+frames,memory_order_release);return true;
}
#if defined(VINET_MODERN_TLS) && (defined(VINET_UI_0615_RELEASE) || (defined(VINET_UI_0611_RELEASE) && !defined(VINET_UI_0612_RELEASE)))
/* Only the serialized producer touches this pointer; clear before closing
 * the transport on every path. No new task or shared socket ownership. */
static VinetHttps *pump_transport;
#ifdef VINET_UI_0615_RELEASE
static uint64_t transport_counted;
static void count_transport(void){
    if(!pump_transport)return;
    uint64_t total=vinet_transport_received(pump_transport);
    /* Delta is bounded by the exact ring capacity and recent libcurl reads. */
    if(total>=transport_counted)traffic_add((unsigned)(total-transport_counted));
    transport_counted=total;
}
#endif
#endif
static bool push(const int16_t *pcm,unsigned count){
#if defined(VINET_MODERN_TLS) && (defined(VINET_UI_0615_RELEASE) || (defined(VINET_UI_0611_RELEASE) && !defined(VINET_UI_0612_RELEASE)))
    unsigned wait_ticks=0;
#endif
    while(count && !atomic_load(&cancel)){
        unsigned h=atomic_load_explicit(&head,memory_order_relaxed),t=atomic_load_explicit(&tail,memory_order_acquire);
        unsigned room=queue_frames-(h-t);if(!room){
#if defined(VINET_MODERN_TLS) && (defined(VINET_UI_0615_RELEASE) || (defined(VINET_UI_0611_RELEASE) && !defined(VINET_UI_0612_RELEASE)))
            if(pump_transport&&!(wait_ticks++%4)){
                vinet_transport_pump(pump_transport);
#ifdef VINET_UI_0615_RELEASE
                count_transport();
#endif
            }
#endif
            sceKernelDelayThread(10000);continue;
        }
        unsigned n=count<room?count:room;
        for(unsigned i=0;i<n;i++){int16_t *slot=queue_slot(h+i);slot[0]=pcm[2*i];slot[1]=pcm[2*i+1];}
        atomic_store_explicit(&head,h+n,memory_order_release);
        if(attempt_pcm_frames<vinet_radio_prefill_frames()){
            attempt_pcm_frames+=n;
#if defined(VINET_UI_0619_RELEASE) && defined(VINET_MODERN_TLS)
            if(pump_transport&&max_retries!=0&&attempt_pcm_frames>=vinet_radio_prefill_frames())
                vinet_transport_enable_fast(pump_transport);
#endif
        }
        if(h+n-t>=vinet_radio_prefill_frames())atomic_store_explicit(&reconnecting,false,memory_order_release);
        pcm+=2*n;count-=n;
    }
    return count==0;
}
static bool get_url(char url[URL_BYTES]){
    if(selected_url[0]){memcpy(url,selected_url,strlen(selected_url)+1);ev("RADIO_URL_SELECTED",0);return true;}
    SceUID fd=sceIoOpen(VINET_RADIO_URL_FILE,SCE_O_RDONLY,0);
    if(fd<0){memcpy(url,VINET_RADIO_DEFAULT_URL,sizeof(VINET_RADIO_DEFAULT_URL));ev("RADIO_URL_DEFAULT",0);return true;}
    int n=sceIoRead(fd,url,URL_BYTES-1);sceIoClose(fd);
    if(n<=0||n>=URL_BYTES-1)return false;
    while(n>0&&(url[n-1]=='\r'||url[n-1]=='\n'))n--;
    url[n]=0;
    if(!vinet_url_type(url,URL_BYTES))return false;
    ev("RADIO_URL_CUSTOM",0);return true;
}
/* Case-insensitive header lookup, bounded by the API-returned length. */
static bool field(const char *hdr,size_t sz,const char *name,const char **v,size_t *vn){
    size_t nl=strlen(name),pos=0;
    while(pos<sz){
        size_t begin=pos;while(pos<sz&&hdr[pos]!='\n'&&hdr[pos]!='\0')pos++;
        size_t end=pos; if(pos<sz)pos++;
        if(end-begin>nl && !strncasecmp(hdr+begin,name,nl)&&hdr[begin+nl]==':'){
            begin+=nl+1;while(begin<end&&(hdr[begin]==' '||hdr[begin]=='\t'))begin++;
            while(end>begin&&(hdr[end-1]=='\r'||hdr[end-1]==' '||hdr[end-1]=='\t'))end--;
            *v=hdr+begin;*vn=end-begin;return true;
        }
    }return false;
}
typedef struct {int req;unsigned meta_interval,to_meta;uint64_t bytes,title_log_after;bool local,eof,transport_ended;int transport_rc;
#ifdef VINET_UI_068_RELEASE
    bool media_error;
    uint64_t last_pcm_at;
#endif
#ifdef VINET_MODERN_TLS
    VinetHttps *https;
#endif
} Reader;
static int raw_read(Reader *r,void *dst,unsigned len){
    if(atomic_load(&cancel))return -1;
#ifdef VINET_UI_068_RELEASE
    /* A trickle of data or metadata must not keep a silent stream alive
       forever. A bounded read can return, then the producer tears down
       its entire network session. No forced thread termination. */
    if(!r->local){
        uint64_t now=(uint64_t)sceKernelGetSystemTimeWide();
        if(now>=r->last_pcm_at&&now-r->last_pcm_at>=MEDIA_STALL_US){
            r->transport_ended=true;r->transport_rc=-1;
            ev("RADIO_MEDIA_STALL_RESTART",20);return -1;
        }
    }
#endif
    int n;
#ifdef VINET_MODERN_TLS
    if(r->https)n=vinet_https_read(r->https,dst,len);else
#endif
    n=r->local?sceIoRead((SceUID)r->req,dst,len):sceHttpReadData(r->req,dst,len);
    if(r->local && n==0)r->eof=true;
    if(!r->local&&n<=0){r->transport_ended=true;r->transport_rc=n;}
#if defined(VINET_UI_0615_RELEASE) && defined(VINET_MODERN_TLS)
    if(r->https&&r->https==pump_transport)count_transport();
#endif
    if(n>0){if((unsigned)n>len)return -1;r->bytes+=(unsigned)n;if(!r->local
#if defined(VINET_UI_0615_RELEASE) && defined(VINET_MODERN_TLS)
        &&(!r->https||r->https!=pump_transport)
#endif
        )traffic_add((unsigned)n);}
    else if(!atomic_load(&cancel))ev(r->local?"RADIO_LOCAL_READ_RC":"RADIO_HTTP_READ_RC",n);
    return n;
}
static bool exact(Reader *r,void *dst,unsigned n){
    unsigned i=0;while(i<n){int k=raw_read(r,(uint8_t *)dst+i,n-i);if(k<=0)return false;i+=(unsigned)k;}return true;
}
static int audio_read(Reader *r,uint8_t *dst,unsigned len){
    if(r->meta_interval && !r->to_meta){
        uint8_t n=0;
        static uint8_t block[VINET_ICY_MAX_BYTES]; /* single producer */
        if(!exact(r,&n,1))return -1;
        unsigned length=(unsigned)n*16u;
        if(length){
            if(!exact(r,block,length))return -1;
            char title[VINET_TITLE_CAP];
            if(vinet_icy_title(block,length,title)){
                if(strcmp(stream_info.title,title)){
                    memcpy(stream_info.title,title,sizeof(title));
                    info_publish();
                    uint64_t now=(uint64_t)sceKernelGetSystemTimeWide();
                    if(now>=r->title_log_after){
                        ev("RADIO_ICY_TITLE",title[0]?(int)strlen(title):0);
                        r->title_log_after=now+1000000ull;
                    }
                }
            }
        }
        r->to_meta=r->meta_interval;
    }
    if(r->meta_interval && len>r->to_meta)len=r->to_meta;
    int n=raw_read(r,dst,len);if(n>0&&r->meta_interval)r->to_meta-=(unsigned)n;return n;
}
#ifdef VINET_UI_068_RELEASE
static void media_error(Reader *r){if(!r->local)r->media_error=true;}
static void pcm_progress(Reader *r){if(!r->local)r->last_pcm_at=(uint64_t)sceKernelGetSystemTimeWide();}
#else
static void media_error(Reader *r){(void)r;}
static void pcm_progress(Reader *r){(void)r;}
#endif
/* Bounded PCM buffers; software decoder owns the reservoir. */
static _Alignas(64) int16_t decoded[VINET_MP3_PCM_SAMPLES];
static int16_t converted[2304*2];
static uint8_t input[INPUT_BYTES];
static bool decode_stream(Reader *reader){
    /* Require two matching MPEG-1 Layer III frame headers before locking.
       Once locked, consume complete buffered frames before asking HTTP
       for more; native reads may block and the reservoir must stay alive. */
    size_t used=0;unsigned scanned=0;VinetMp3Header fmt={0};bool locked=false;
    uint64_t start=(uint64_t)sceKernelGetSystemTimeWide(),next_stats=start+5000000ull;
    unsigned bad=0,frames=0;VinetResample rs={0};VinetBitrate meter={0};
    while(!atomic_load(&cancel)){
        if(!locked && (scanned>65536u||(uint64_t)sceKernelGetSystemTimeWide()-start>12000000ull)){media_error(reader);ev("RADIO_MP3_SYNC_TIMEOUT",-1);return false;}
        bool need_read=used<4;
        VinetMp3Header h={0},next={0};
        if(!need_read){
            if(!vinet_mp3_header(input,&h)){
                if(locked){media_error(reader);ev("RADIO_MP3_SYNC_LOST",(int)frames);break;}
                memmove(input,input+1,--used);++scanned;continue;
            }
            size_t needed=h.bytes+(locked?0u:4u);
            need_read=used<needed;
            if(!need_read && !locked &&
               (!vinet_mp3_header(input+h.bytes,&next)||next.rate!=h.rate||next.channels!=h.channels)){
                memmove(input,input+1,--used);++scanned;continue;
            }
        }
        if(need_read){
            int n=audio_read(reader,input+used,(unsigned)(sizeof(input)-used));
            if(n<=0)break;
            used+=(size_t)n;continue;
        }
        if(!locked){
            fmt=h;locked=true;ev("RADIO_MP3_RATE",(int)fmt.rate);ev("RADIO_MP3_CHANNELS",(int)fmt.channels);ev("RADIO_MP3_KBPS",(int)fmt.kbps);
            vinet_mp3_decoder_reset();ev("RADIO_SW_DEC_INIT",0);
            if(!reader->local)info_format(VINET_CODEC_MP3,h.rate,h.channels,h.kbps);
        }
        if(h.rate!=fmt.rate||h.channels!=fmt.channels){media_error(reader);ev("RADIO_MP3_FORMAT_CHANGE",-1);break;}
        int samples=vinet_mp3_decoder_frame(input,used,&h,decoded,VINET_MP3_PCM_SAMPLES);
        memmove(input,input+h.bytes,used-h.bytes);used-=h.bytes;
        if(samples<0){media_error(reader);ev("RADIO_SW_DEC_FRAME_ERROR",samples);break;}
        if(!samples){
            if(++bad==1)ev("RADIO_SW_DEC_RESERVOIR_WAIT",0);
            if(bad>=12){media_error(reader);ev("RADIO_SW_DEC_NO_PCM",(int)bad);break;}
            continue;
        }
        bad=0;
        unsigned bitrate=reader->local?0:vinet_bitrate_add(&meter,h.bytes,(unsigned)samples,h.rate);
        if(!reader->local&&bitrate)info_format(VINET_CODEC_MP3,h.rate,h.channels,bitrate);
        size_t output=vinet_resample48(&rs,decoded,(unsigned)samples,h.rate,h.channels,converted,2304);
        if(!output||!push(converted,(unsigned)output))break;
        if(!frames)ev("RADIO_FIRST_PCM_FRAMES",(int)output);
        ++frames;pcm_progress(reader);
        uint64_t wall=(uint64_t)sceKernelGetSystemTimeWide();
        if(wall>=next_stats){ev("RADIO_BYTES",(int)(reader->bytes>INT_MAX?INT_MAX:reader->bytes));ev("RADIO_DECODED_FRAMES",(int)frames);ev("RADIO_BUFFER_FRAMES",(int)vinet_radio_buffered());next_stats=wall+5000000ull;
#if defined(VINET_UI_0615_RELEASE) && defined(VINET_MODERN_TLS)
            if(reader->https){
                unsigned fill=vinet_transport_buffered(reader->https);
                ev("RADIO_COMPRESSED_BUFFERED_BYTES",(int)fill);
#ifdef VINET_UI_0619_RELEASE
                ev("RADIO_COMPRESSED_PERCENT",(int)((uint64_t)fill*100u/(compressed_kib*1024u)));
                if(stream_info.bitrate_kbps)ev("RADIO_COMPRESSED_EST_MS",(int)((uint64_t)fill*8u/stream_info.bitrate_kbps));
#endif
            }
#endif
        }
    }
    return reader->local && reader->eof && locked && frames>0 && used==0;
}
/* Separate AAC path: the proven MP3 parser/decoder remains unchanged.
   Never guess SBR rate from an extension or a low ADTS core sample rate. */
static int16_t aac_pcm[VINET_AAC_PCM_SAMPLES];
static bool decode_aac_stream(Reader *reader,bool *clean){
    size_t used=0;unsigned scanned=0,frames=0,bad=0;bool locked=false;
    VinetAdts fmt={0};VinetAacResample rs={0};VinetAacOutput active={0};VinetBitrate meter={0};
    uint64_t start=(uint64_t)sceKernelGetSystemTimeWide(),next_stats=start+5000000ull;
    while(!atomic_load(&cancel)){
        if(!locked&&(scanned>65536u||(uint64_t)sceKernelGetSystemTimeWide()-start>12000000ull)){media_error(reader);ev("AAC_SYNC_TIMEOUT",-1);break;}
        bool need_read=used<7;VinetAdts h={0},next={0};
        if(!need_read){
            if(!vinet_adts_header(input,used,&h)||(!locked&&h.bytes>INPUT_BYTES-7u)){
                if(locked){media_error(reader);ev("AAC_SYNC_LOST",frames);break;}
                memmove(input,input+1,--used);scanned++;continue;
            }
            size_t needed=h.bytes+(locked?0u:7u);need_read=used<needed;
            if(!need_read&&!locked&&(!vinet_adts_header(input+h.bytes,used-h.bytes,&next)||
                next.rate!=h.rate||next.channels!=h.channels||next.object_type!=h.object_type)){
                memmove(input,input+1,--used);scanned++;continue;
            }
        }
        if(need_read){
            if(used==sizeof(input)){media_error(reader);ev("AAC_FRAME_TOO_LARGE",-1);break;}
            int n=audio_read(reader,input+used,(unsigned)(sizeof(input)-used));
            if(n<=0)break;
            used+=(size_t)n;continue;
        }
        if(!locked){
            fmt=h;locked=true;ev("AAC_ADTS_RATE",h.rate);ev("AAC_ADTS_CHANNELS",h.channels);
            ev("AAC_ADTS_OBJECT_TYPE",h.object_type);ev("AAC_ADTS_BLOCKS",h.blocks);
            if(!vinet_adts_supported(&h)){ev("AAC_ADTS_UNSUPPORTED",h.rate);break;}
            if(!vinet_aac_open(&h,ev))break;
#ifdef VINET_MODERN_TLS
            if(reader->https)ev("RADIO_TLS_HEAP_WITH_AAC",mallinfo().uordblks);
#endif
        }
        if(!vinet_adts_supported(&h)||h.rate!=fmt.rate||h.channels!=fmt.channels){media_error(reader);ev("AAC_FORMAT_CHANGE",-1);break;}
        VinetAacOutput output={0};
        int samples=vinet_aac_frame(input,used,&h,aac_pcm,VINET_AAC_PCM_SAMPLES,&output);
        memmove(input,input+h.bytes,used-h.bytes);used-=h.bytes;
        if(samples<0){if(frames)media_error(reader);break;}
        if(!samples){if(++bad>=12){media_error(reader);ev("AAC_NO_PCM",bad);break;}continue;}
        bad=0;
        if((output.channels!=1&&output.channels!=2)||output.rate<7350||output.rate>96000||samples>2048){media_error(reader);ev("AAC_PCM_INVALID",-1);break;}
        if(active.rate!=output.rate||active.channels!=output.channels){
            active=output;rs=(VinetAacResample){0};
            ev("AAC_PCM_RATE",active.rate);ev("AAC_PCM_CHANNELS",active.channels);
            ev("AAC_PCM_SAMPLES",samples);
            if(!reader->local)info_format(VINET_CODEC_AAC,active.rate,active.channels,0);
        }
        unsigned bitrate=reader->local?0:vinet_bitrate_add(&meter,h.bytes,(unsigned)samples,output.rate);
        if(!reader->local&&bitrate)info_format(VINET_CODEC_AAC,output.rate,output.channels,bitrate);
        unsigned total=0;bool ok=true;
        /* 256 input frames -> <=1672 output frames even at 7350 Hz.
           Keep the existing bounded MP3 conversion buffer unchanged. */
        for(unsigned off=0;off<(unsigned)samples;){
            unsigned count=(unsigned)samples-off;if(count>256)count=256;
            size_t out=vinet_aac_resample48(&rs,aac_pcm+off*active.channels,count,
                                            active.rate,active.channels,converted,2304);
            if((!out&&count>1)||!push(converted,(unsigned)out)){ok=false;break;}
            off+=count;total+=(unsigned)out;
        }
        if(!ok)break;
        if(!frames)ev("AAC_FIRST_PCM_FRAMES",(int)total);
        frames++;pcm_progress(reader);
        uint64_t wall=(uint64_t)sceKernelGetSystemTimeWide();
        if(wall>=next_stats){ev("RADIO_BYTES",(int)(reader->bytes>INT_MAX?INT_MAX:reader->bytes));ev("AAC_DECODED_FRAMES",frames);ev("RADIO_BUFFER_FRAMES",vinet_radio_buffered());next_stats=wall+5000000ull;
#if defined(VINET_UI_0615_RELEASE) && defined(VINET_MODERN_TLS)
            if(reader->https){
                unsigned fill=vinet_transport_buffered(reader->https);
                ev("RADIO_COMPRESSED_BUFFERED_BYTES",(int)fill);
#ifdef VINET_UI_0619_RELEASE
                ev("RADIO_COMPRESSED_PERCENT",(int)((uint64_t)fill*100u/(compressed_kib*1024u)));
                if(stream_info.bitrate_kbps)ev("RADIO_COMPRESSED_EST_MS",(int)((uint64_t)fill*8u/stream_info.bitrate_kbps));
#endif
            }
#endif
        }
    }
    *clean=vinet_aac_close();
    return *clean&&reader->local&&reader->eof&&locked&&frames&&used==0;
}
/* The packaged MP3 is an original synthetic tone. The local path uses the
   same frame parser, decoder, resampler and queue as HTTP, without networking.
   Restart the decoder at every file boundary (do not reuse its reservoir). */
static int local_producer(void){
    bool aac=local_source==2;
    SceUID fd=sceIoOpen(aac?VINET_RADIO_LOCAL_AAC:VINET_RADIO_LOCAL_MP3,SCE_O_RDONLY,0);
    ev("RADIO_LOCAL_OPEN",fd);
    bool clean=true;
    if(fd>=0){
        Reader reader={.req=fd,.local=true};
        while(!atomic_load(&cancel)){
            reader.eof=false;
            if(!(aac?decode_aac_stream(&reader,&clean):decode_stream(&reader))||atomic_load(&cancel))break;
            int64_t seek=sceIoLseek(fd,0,SCE_SEEK_SET);
            if(seek!=0){ev("RADIO_LOCAL_SEEK_ERROR",(int)seek);break;}
            ev("RADIO_LOCAL_LOOP",0);
        }
        int rc=sceIoClose(fd);ev("RADIO_LOCAL_CLOSE",rc);clean=clean&&rc>=0;
    }
    if(!atomic_load(&cancel)){ev("RADIO_LOCAL_ENDED",-1);atomic_store_explicit(&failed,true,memory_order_release);}
    ev("RADIO_CLEANUP_OK",clean);
    return clean?0:-1;
}
/* BG is capped at 4 MiB. AAC's reserved heap and code/data occupy some of
   that budget even during MP3. Do not request extra system memory, change
   mode or throw away the proven decoder. Prefer the original 1 MiB network
   pool; downshift only within a bounded set when memory is tight. */
static bool budget(const char *label,unsigned *free_bytes){
    SceAppMgrBudgetInfo b={.size=sizeof(b)};
    int rc=sceAppMgrGetBudgetInfo(&b);
    ev("RADIO_BUDGET_QUERY",rc);
    if(rc<0)return false;
    ev("RADIO_BUDGET_TOTAL",(int)b.total_user_rw_mem);
    ev(label,(int)b.free_user_rw);
    if(free_bytes)*free_bytes=b.free_user_rw;
    return b.total_user_rw_mem!=0&&b.free_user_rw<=b.total_user_rw_mem;
}
#if defined(VINET_UI_0622_RELEASE) && defined(VINET_MODERN_TLS)
/* Only the audio owner (before creating producer/after join), or the BG
 * owner after STOPPED/ERROR acknowledgement may change this reservation.
 * No transport/decoder state survives a station switch. */
bool vinet_radio_release_reserve(void){
    if(thread>=0||queue_mem>=0||reserve_poisoned)return false;
    if(reserve_mem<0)return true;
    int rc=sceKernelFreeMemBlock(reserve_mem);ev("RADIO_COMPRESSED_FREE",rc);
    if(rc<0){reserve_poisoned=true;return false;}
    reserve_mem=-1;reserve_base=NULL;reserve_bytes=0;return true;
}
static bool reserve_compressed(void){
    unsigned bytes=compressed_kib*1024u;
    ev("RADIO_COMPRESSED_REQUEST_BYTES",(int)bytes);
    (void)budget("RADIO_MEM_BEFORE_COMPRESSED",NULL);
    if(reserve_poisoned)goto fail;
    if(reserve_mem>=0&&reserve_bytes==bytes&&reserve_base){
        ev("RADIO_COMPRESSED_REUSE_BYTES",(int)bytes);return true;
    }
    if(!vinet_radio_release_reserve())goto fail;
    reserve_mem=sceKernelAllocMemBlock("vinet_compressed",SCE_KERNEL_MEMBLOCK_TYPE_USER_RW,bytes,NULL);
    ev("RADIO_COMPRESSED_ALLOC",reserve_mem);
    if(reserve_mem<0)goto fail;
    if(sceKernelGetMemBlockBase(reserve_mem,&reserve_base)<0||!reserve_base){
        (void)vinet_radio_release_reserve();goto fail;
    }
    reserve_bytes=bytes;
    (void)budget("RADIO_MEM_AFTER_COMPRESSED",NULL);
    return true;
fail:
    atomic_store(&buffer_oom,true);ev("RADIO_COMPRESSED_OOM",(int)bytes);return false;
}
#endif
static bool memory_error(int rc){
    return rc==(int)SCE_KERNEL_ERROR_NO_FREE_PHYSICAL_PAGE||
           rc==(int)SCE_KERNEL_ERROR_NO_FREE_PHYSICAL_PAGE_UNIT||
           rc==(int)SCE_KERNEL_ERROR_NO_MEMORY;
}
static SceUID alloc_network(bool tls,unsigned *chosen,bool early_recovery){
    static const unsigned sizes[]={NET_MAX_BYTES,768*1024,512*1024,384*1024,256*1024,128*1024};
    unsigned free_bytes=0;
    bool known=budget("RADIO_MEM_BEFORE_NET_POOL",&free_bytes);
    /* Keep room for firmware HTTP/SSL and their additional allocations.
       If the query is unavailable, use allocation results only. The last
       pool is still attempted: budget is informational, not authoritative. */
    unsigned reserve=HTTP_BYTES+128*1024+(tls?SSL_BYTES:0);
    SceUID mem=-1;
    for(unsigned i=0;i<sizeof(sizes)/sizeof(sizes[0]);i++){
        if(atomic_load(&cancel))break;
        unsigned n=sizes[i];
#ifdef VINET_UI_0617_RELEASE
        /* With 1 MiB opted in, keep the original device-tested 128 KiB
           SceNet pool: do not let adaptive pool growth consume the new MiB.
           The compressed capacity itself is never reduced. */
        if(compressed_kib==1024&&n!=128*1024){
            ev("RADIO_NET_POOL_LARGE_BUFFER_SKIP",(int)n);continue;
        }
#endif
        /* Only a recovery from early body starvation may try 256 KiB
           instead of 128 KiB; retain at least 512 KiB free. Normal
           connection and PCM budgets do not change. */
        unsigned required_reserve=early_recovery&&n==256*1024?512*1024:reserve;
        if(known&&i+1<sizeof(sizes)/sizeof(sizes[0])&&
           (free_bytes<n||free_bytes-n<required_reserve)){
            ev("RADIO_NET_POOL_SKIP",(int)n);continue;
        }
        ev("RADIO_NET_POOL_TRY",(int)n);
        mem=sceKernelAllocMemBlock("vinet_net",SCE_KERNEL_MEMBLOCK_TYPE_USER_RW,n,NULL);
        ev("RADIO_NET_MEM",mem);
        if(mem>=0){
            *chosen=n;ev("RADIO_NET_POOL_BYTES",(int)n);
            (void)budget("RADIO_MEM_AFTER_NET_POOL",NULL);
            return mem;
        }
        if(!memory_error(mem))break;
    }
    ev("RADIO_NET_POOL_FAILED",mem);
    return mem;
}
/* Only transport failures are retried. Configuration, resource, malformed
   response and certificate failures stay terminal; never bypass TLS checks. */
static bool transient_native(int rc){
    unsigned r=(unsigned)rc;
    return (r&0xffff0000u)==0x80410000u || /* SceNet socket/network */
           r==0x80431063u || r==0x80431068u || /* HTTP network/timeout */
           (r>=0x80436001u&&r<=0x8043600au); /* resolver (includes DNS unavailable) */
}
#ifdef VINET_UI_068_RELEASE
/* Whitelist temporary errors in session initialization; never retry
   invalid configuration, out-of-memory, unsupported SDK APIs, or certs. */
static bool transient_setup(int rc){
    switch((unsigned)rc){
        case 0x80410104u: case 0x80410123u: case 0x80410132u:
        case 0x80410133u: case 0x80410136u: case 0x80410137u:
        case 0x80410139u: case 0x8041013cu: case 0x80410140u:
        case 0x80410141u: return true;
        default:return false;
    }
}
#endif
static bool transient_status(unsigned s){return s==408||s==429||(s>=500&&s<=599);}
/* One attempt owns the complete native network session. */
static int network_attempt(const char *url,bool *can_retry,int *last_rc,unsigned attempt
#ifdef VINET_UI_0619_RELEASE
                           ,bool *fast_used
#endif
#ifdef VINET_UI_068_RELEASE
                           ,bool had_audio
#endif
#if defined(VINET_MODERN_TLS) && defined(VINET_UI_0610_RELEASE)
                           ,unsigned *early_profile
#ifdef VINET_UI_0611_RELEASE
                           ,unsigned *receive_stage,bool *early_round
#endif
#endif
                           ){
#ifndef VINET_MODERN_TLS
    (void)attempt;
#endif
    *can_retry=false;*last_rc=-1;
#ifdef VINET_UI_0619_RELEASE
    *fast_used=false;
#endif
    bool net_mod=false,http_mod=false,net=false,ctl=false,http=false;
    bool tls=false,ssl_mod=false,https_mod=false,ssl=false,aac_clean=true;
    SceUID mem=-1;unsigned net_bytes=0;void *pool=NULL;int tmpl=-1,conn=-1,req=-1,rc=-1;
    const char *headers=NULL;unsigned hdrsz=0;
#ifdef VINET_MODERN_TLS
    VinetHttps *modern=NULL;
#ifdef VINET_UI_0615_RELEASE
#ifdef VINET_UI_0622_RELEASE
    bool compressed_attached=false;
#else
    SceUID compressed_mem=-1;
#endif
#endif
#endif
    if(atomic_load(&cancel))goto done;
    tls=vinet_url_type(url,URL_BYTES)==2;ev("RADIO_TLS_SELECTED",tls);
#ifdef VINET_MODERN_TLS
#ifdef VINET_UI_069_RELEASE
    const bool modern_transport=true;
    ev("RADIO_HTTP_CURL_SELECTED",!tls);
#else
    const bool modern_transport=tls;
#endif
#endif
#define CALL(expr,label) do{rc=(expr);ev(label,rc);if(rc<0)goto done;}while(0)
    (void)budget("RADIO_MEM_BEFORE_MODULES",NULL);
    CALL(sceSysmoduleLoadModule(SCE_SYSMODULE_NET),"RADIO_NET_MODULE");net_mod=true;if(atomic_load(&cancel))goto done;
    #ifdef VINET_MODERN_TLS
    if(!modern_transport) {
#endif
    CALL(sceSysmoduleLoadModule(SCE_SYSMODULE_HTTP),"RADIO_HTTP_MODULE");http_mod=true;if(atomic_load(&cancel))goto done;
    if(tls){
        CALL(sceSysmoduleLoadModule(SCE_SYSMODULE_SSL),"RADIO_SSL_MODULE");ssl_mod=true;
        CALL(sceSysmoduleLoadModule(SCE_SYSMODULE_HTTPS),"RADIO_HTTPS_MODULE");https_mod=true;
    }
#ifdef VINET_MODERN_TLS
    }
#endif
#if defined(VINET_MODERN_TLS) && defined(VINET_UI_069_RELEASE)
    /* Also reserve room for HTTP -> HTTPS redirections. */
#if defined(VINET_UI_0610_RELEASE) && !defined(VINET_UI_0612_RELEASE)
    mem=alloc_network(true,&net_bytes,*early_profile!=0);
#else
    mem=alloc_network(true,&net_bytes,false);
#endif
#else
    mem=alloc_network(tls,&net_bytes,false);
#endif
    if(mem<0)goto done;
    CALL(sceKernelGetMemBlockBase(mem,&pool),"RADIO_NET_BASE");if(!pool)goto done;
    SceNetInitParam init={.memory=pool,.size=net_bytes,.flags=0};
#ifdef VINET_UI_068_RELEASE
#define INIT_ROUTE(expr,label) do{rc=(expr);ev(label,rc);if(rc<0){*can_retry=transient_setup(rc);if(*can_retry)ev("RADIO_ROUTE_INIT_RETRY",rc);goto done;}}while(0)
    INIT_ROUTE(sceNetInit(&init),"RADIO_NET_INIT");net=true;
    INIT_ROUTE(sceNetCtlInit(),"RADIO_NETCTL_INIT");ctl=true;
#undef INIT_ROUTE
#else
    CALL(sceNetInit(&init),"RADIO_NET_INIT");net=true;
    CALL(sceNetCtlInit(),"RADIO_NETCTL_INIT");ctl=true;
#endif
    if(atomic_load(&cancel))goto done;
    int wifi=-1;rc=sceNetCtlInetGetState(&wifi);ev("RADIO_NETCTL_QUERY",rc);ev("RADIO_NETCTL_STATE",wifi);
    /* NetCtl state is a snapshot, not a permission gate. A configured 3G
       route may need the actual DNS/socket request to bring up data.
       Never toggle Wi-Fi, SIM, APN or system mobile-data settings. */
    if(rc<0||wifi!=SCE_NETCTL_STATE_CONNECTED){
        ev("RADIO_ROUTE_PROBE",wifi);atomic_store(&reconnecting,true);
    }
    if(atomic_load(&cancel))goto done;
    #ifdef VINET_MODERN_TLS
    if(modern_transport){
        (void)budget(tls?"RADIO_MEM_BEFORE_TLS":"RADIO_MEM_BEFORE_CURL_HTTP",NULL);
#if defined(VINET_UI_0612_RELEASE)
        modern=vinet_transport_open_segment_profile(url,&cancel,ev,&headers,&hdrsz,can_retry,attempt,*early_profile,*receive_stage?*receive_stage:(attempt>1?1:0));
#elif defined(VINET_UI_0611_RELEASE)
        modern=vinet_transport_open_receive_profile(url,&cancel,ev,&headers,&hdrsz,can_retry,attempt,*early_profile,*receive_stage,net_bytes>=256u*1024u);
#elif defined(VINET_UI_0610_RELEASE)
        modern=vinet_transport_open_recovery(url,&cancel,ev,&headers,&hdrsz,can_retry,attempt,*early_profile);
#elif defined(VINET_UI_069_RELEASE)
        modern=tls?vinet_https_open_round(url,&cancel,ev,&headers,&hdrsz,can_retry,attempt):
                   vinet_http_open_round(url,&cancel,ev,&headers,&hdrsz,can_retry,attempt);
#else
        modern=vinet_https_open_round(url,&cancel,ev,&headers,&hdrsz,can_retry,attempt);
#endif
        if(!modern)goto done;
#if defined(VINET_UI_0611_RELEASE) && !defined(VINET_UI_0612_RELEASE)
        if(!vinet_transport_prefill(modern)){
            if(!atomic_load(&cancel)){
                *can_retry=true;
                rc=-1;
                ev("RADIO_PREFILL_RETRY",1);
            }
            goto done;
        }
        if(*receive_stage)pump_transport=modern;
#endif
        (void)budget(tls?"RADIO_MEM_AFTER_TLS":"RADIO_MEM_AFTER_CURL_HTTP",NULL);
        goto response;
    }
#endif
    if(tls){CALL(sceSslInit(SSL_BYTES),"RADIO_SSL_INIT");ssl=true;}
    CALL(sceHttpInit(HTTP_BYTES),"RADIO_HTTP_INIT");http=true;
    (void)budget("RADIO_MEM_AFTER_HTTP",NULL);
    /* Never disable CA, identity or time checks, even in a diagnostic.
       Use the firmware trust store; old TLS/CA compatibility is unverified. */
    if(tls)CALL(sceHttpsEnableOption(SCE_HTTPS_FLAG_SERVER_VERIFY|SCE_HTTPS_FLAG_CN_CHECK|
        SCE_HTTPS_FLAG_NOT_AFTER_CHECK|SCE_HTTPS_FLAG_NOT_BEFORE_CHECK|SCE_HTTPS_FLAG_KNOWN_CA_CHECK),"RADIO_HTTPS_VERIFY");
    tmpl=sceHttpCreateTemplate("VI-NET-RADIO/0.4.3",SCE_HTTP_VERSION_1_1,0);
    ev("RADIO_HTTP_TEMPLATE",tmpl);if(tmpl<0)goto done;
    CALL(sceHttpSetResolveTimeOut(tmpl,2000000),"RADIO_DNS_TIMEOUT");
    /* 0.3.0 hardware: 0 returned SCE_HTTP_ERROR_INVALID_VALUE.
       Try one retry. If this optional override is rejected, preserve the
       SDK default; do not abort before sending a request. */
    rc=sceHttpSetResolveRetry(tmpl,1);ev("RADIO_DNS_RETRY",rc);
    if(rc==(int)SCE_HTTP_ERROR_INVALID_VALUE)ev("RADIO_DNS_RETRY_DEFAULT",rc);
    else if(rc<0)goto done;
    CALL(sceHttpSetConnectTimeOut(tmpl,10000000),"RADIO_CONNECT_TIMEOUT");
    CALL(sceHttpSetSendTimeOut(tmpl,6000000),"RADIO_SEND_TIMEOUT");
    CALL(sceHttpSetRecvTimeOut(tmpl,10000000),"RADIO_RECV_TIMEOUT");
    CALL(sceHttpSetAutoRedirect(tmpl,0),"RADIO_NO_REDIRECT");
    CALL(sceHttpSetResponseHeaderMaxSize(tmpl,8192),"RADIO_HEADER_LIMIT");
    conn=sceHttpCreateConnectionWithURL(tmpl,url,0);ev("RADIO_HTTP_CONNECTION",conn);if(conn<0){rc=conn;*can_retry=transient_native(rc);goto done;}if(atomic_load(&cancel))goto done;
    req=sceHttpCreateRequestWithURL(conn,SCE_HTTP_METHOD_GET,url,0);ev("RADIO_HTTP_REQUEST",req);if(req<0){rc=req;*can_retry=transient_native(rc);goto done;}
    CALL(sceHttpAddRequestHeader(req,"Icy-MetaData","1",SCE_HTTP_HEADER_OVERWRITE),"RADIO_HTTP_ICY");
    if(atomic_load(&cancel))goto done;
    ev("RADIO_CONNECT_LIMIT_MS",10000);ev("RADIO_SEND_LIMIT_MS",6000);ev("RADIO_RECV_LIMIT_MS",10000);
    uint64_t send_start=(uint64_t)sceKernelGetSystemTimeWide();
    rc=sceHttpSendRequest(req,NULL,0);
    ev("RADIO_HTTP_SEND",rc);
    ev("RADIO_HTTP_SEND_ELAPSED_MS",(int)(((uint64_t)sceKernelGetSystemTimeWide()-send_start)/1000));
    if(rc<0){
        if(!tls&&transient_native(rc)&&!atomic_load(&cancel)){
            *can_retry=true;ev("RADIO_HTTP_TRANSIENT",rc);
        }
        if(tls){int err=0;unsigned detail=0;int sslrc=sceHttpsGetSslError(req,&err,&detail);
            ev("RADIO_HTTPS_ERROR_QUERY",sslrc);if(sslrc>=0){ev("RADIO_HTTPS_ERROR",err);ev("RADIO_HTTPS_DETAIL",(int)detail);}}
        goto done;
    }
    if(atomic_load(&cancel))goto done;
    int status=0;rc=sceHttpGetStatusCode(req,&status);ev("RADIO_HTTP_STATUS_QUERY",rc);
    if(rc<0){*can_retry=transient_native(rc);goto done;}
    ev("RADIO_HTTP_STATUS",status);if(status!=200){*can_retry=transient_status((unsigned)status);rc=status;goto done;}
    char *native_headers=NULL;
    rc=sceHttpGetAllResponseHeaders(req,&native_headers,&hdrsz);ev("RADIO_HTTP_HEADERS",rc);if(rc<0){*can_retry=transient_native(rc);goto done;}
    headers=native_headers;
#ifdef VINET_MODERN_TLS
response:
    {int state,device,wifi;unsigned network=vinet_network_query(&state,&device,&wifi);atomic_store(&network_kind,network);ev("RADIO_NETWORK_STATE",state);ev("RADIO_NETWORK_DEVICE",device);ev("RADIO_NETWORK_WIFI_EVIDENCE",wifi);}
#endif
    if(!headers||!hdrsz||hdrsz>8192){ev("RADIO_HEADER_INVALID",-1);goto done;}
    const char *v=NULL;size_t vn=0;bool aac=false;
    if(field(headers,hdrsz,"Content-Type",&v,&vn)){
        bool mp3=(vn>=10&&!strncasecmp(v,"audio/mpeg",10))||(vn>=9&&!strncasecmp(v,"audio/mp3",9))||(vn>=24&&!strncasecmp(v,"application/octet-stream",24));
        size_t mime=0;while(mime<vn&&v[mime]!=';'&&v[mime]!=' '&&v[mime]!='\t')mime++;
        aac=(mime==9&&!strncasecmp(v,"audio/aac",9))||
            (mime==10&&!strncasecmp(v,"audio/aacp",10))||
            (mime==11&&!strncasecmp(v,"audio/x-aac",11));
        ev("RADIO_CONTENT_TYPE_MP3",mp3);ev("RADIO_CONTENT_TYPE_AAC",aac);if(!mp3&&!aac)goto done;
    }
    Reader reader={.req=req
#ifdef VINET_UI_068_RELEASE
        ,.last_pcm_at=(uint64_t)sceKernelGetSystemTimeWide()
#endif
#ifdef VINET_MODERN_TLS
        ,.https=modern
#endif
    };
    if(field(headers,hdrsz,"icy-metaint",&v,&vn)){
        unsigned val=0;if(!vn||vn>8)goto done;
        for(size_t i=0;i<vn;i++){if(v[i]<'0'||v[i]>'9'||val>10000000u)goto done;val=val*10u+(unsigned)(v[i]-'0');}
        if(val>10000000u)goto done;
        reader.to_meta=reader.meta_interval=val;ev("RADIO_ICY_INTERVAL",(int)val);
    }
#if defined(VINET_UI_0615_RELEASE) && defined(VINET_MODERN_TLS)
#ifdef VINET_UI_0622_RELEASE
    if(modern&&!compressed_attached){
        unsigned bytes=compressed_kib*1024u;
        if(!reserve_base||reserve_bytes!=bytes||!vinet_transport_attach_buffer(modern,reserve_base,bytes)){
            atomic_store(&buffer_oom,true);ev("RADIO_COMPRESSED_OOM",(int)bytes);*can_retry=false;goto done;
        }
        compressed_attached=true;
#else
    if(modern&&compressed_mem<0){
        unsigned bytes=compressed_kib*1024u;void *compressed=NULL;
        ev("RADIO_COMPRESSED_REQUEST_BYTES",(int)bytes);
        (void)budget("RADIO_MEM_BEFORE_COMPRESSED",NULL);
        compressed_mem=sceKernelAllocMemBlock("vinet_compressed",SCE_KERNEL_MEMBLOCK_TYPE_USER_RW,bytes,NULL);
        ev("RADIO_COMPRESSED_ALLOC",compressed_mem);
        if(compressed_mem<0){
            atomic_store(&buffer_oom,true);ev("RADIO_COMPRESSED_OOM",(int)bytes);*can_retry=false;goto done;
        }
        rc=sceKernelGetMemBlockBase(compressed_mem,&compressed);
        if(rc<0||!compressed||!vinet_transport_attach_buffer(modern,compressed,bytes)){
            atomic_store(&buffer_oom,true);ev("RADIO_COMPRESSED_OOM",(int)bytes);*can_retry=false;goto done;
        }
#endif
        ev("RADIO_COMPRESSED_ACTUAL_BYTES",(int)bytes);
        (void)budget("RADIO_MEM_AFTER_COMPRESSED",NULL);
        pump_transport=modern;transport_counted=0;
#ifdef VINET_UI_0619_RELEASE
        if(!had_audio){
            atomic_store(&initial_buffering,true);
            vinet_transport_stream_prefill(modern);
            atomic_store(&initial_buffering,false);
        }else ev("RADIO_COMPRESSED_SKIP_REPREFILL",1);
        count_transport();
#else
        vinet_transport_stream_prefill(modern);count_transport();
#endif
        reader.last_pcm_at=(uint64_t)sceKernelGetSystemTimeWide();
    }
#endif
    if(aac)(void)decode_aac_stream(&reader,&aac_clean);else (void)decode_stream(&reader);
#if defined(VINET_UI_0619_RELEASE) && defined(VINET_MODERN_TLS)
    if(modern&&aac_clean&&reader.transport_ended&&!atomic_load(&cancel)&&vinet_transport_take_reconnected(modern,&headers,&hdrsz)){
        /* Preserve queued PCM. The old reader/decoder may end with a partial
           frame or ICY item; never carry those bytes into the new stream. */
        attempt_pcm_frames=0;
        ev("RADIO_FAST_EPOCH_SWITCH",1);
        goto response;
    }
#endif
    if(reader.transport_ended&&!atomic_load(&cancel)){
        *can_retry=true;rc=reader.transport_rc;ev("RADIO_STREAM_RECONNECT",rc);
    }
#ifdef VINET_UI_068_RELEASE
    else if(reader.media_error&&(had_audio||attempt_pcm_frames>0)&&!atomic_load(&cancel)){
        /* A stream that was actually decoded may be interrupted in the
           middle of a frame or resume with damaged bytes. Restart the full
           network + decoder path rather than ending the playback token. */
        *can_retry=true;rc=-1;
        ev("RADIO_MEDIA_RESTART",0);
    }
#endif
done:
#if defined(VINET_MODERN_TLS) && defined(VINET_UI_0610_RELEASE)
    {
        unsigned stalled=vinet_transport_early_stall_profile(modern);
        if(stalled&&!atomic_load(&cancel)){
            *early_profile=stalled;
            ev("RADIO_EARLY_RETRY_PROFILE",(int)stalled);
#ifdef VINET_UI_0611_RELEASE
            *early_round=true;
            if(*receive_stage<2)++*receive_stage;
            ev("RADIO_RECEIVE_NEXT_STAGE",(int)*receive_stage);
#endif
        }
    }
#if (defined(VINET_UI_0615_RELEASE) || (defined(VINET_UI_0611_RELEASE) && !defined(VINET_UI_0612_RELEASE)))
#ifdef VINET_UI_0615_RELEASE
    count_transport();
#endif
    pump_transport=NULL;
#endif
#endif
    atomic_store(&network_kind,VNET_UNKNOWN);
    *last_rc=rc;
    /* A recoverable stream error is only safe to retry if native resources
       were fully released. If a release fails, leave its dependencies alone;
       the service will refuse replay and exit, letting the OS reclaim them. */
    bool net_clean=true;
#ifdef VINET_MODERN_TLS
#ifdef VINET_UI_0619_RELEASE
    *fast_used=vinet_transport_fast_used(modern);
#endif
    vinet_https_close(modern);
#if defined(VINET_UI_0615_RELEASE) && !defined(VINET_UI_0622_RELEASE)
    if(compressed_mem>=0){
        int freed=sceKernelFreeMemBlock(compressed_mem);ev("RADIO_COMPRESSED_FREE",freed);
        if(freed<0)net_clean=false;
    }
#endif
#endif
#define RELEASE(ok,expr,label) do{if(ok){int code=(expr);ev(label,code);if(code<0)ok=false;}}while(0)
    if(req>=0)RELEASE(net_clean,sceHttpDeleteRequest(req),"RADIO_REQUEST_DELETE");
    if(conn>=0)RELEASE(net_clean,sceHttpDeleteConnection(conn),"RADIO_CONNECTION_DELETE");
    if(tmpl>=0)RELEASE(net_clean,sceHttpDeleteTemplate(tmpl),"RADIO_TEMPLATE_DELETE");
    if(http)RELEASE(net_clean,sceHttpTerm(),"RADIO_HTTP_TERM");
    if(ssl)RELEASE(net_clean,sceSslTerm(),"RADIO_SSL_TERM");
    if(ctl && net_clean){sceNetCtlTerm();ev("RADIO_NETCTL_TERM",0);}
    if(net)RELEASE(net_clean,sceNetTerm(),"RADIO_NET_TERM");
    if(mem>=0)RELEASE(net_clean,sceKernelFreeMemBlock(mem),"RADIO_NET_MEM_FREE");
    if(https_mod)RELEASE(net_clean,sceSysmoduleUnloadModule(SCE_SYSMODULE_HTTPS),"RADIO_HTTPS_UNLOAD");
    if(ssl_mod)RELEASE(net_clean,sceSysmoduleUnloadModule(SCE_SYSMODULE_SSL),"RADIO_SSL_UNLOAD");
    if(http_mod)RELEASE(net_clean,sceSysmoduleUnloadModule(SCE_SYSMODULE_HTTP),"RADIO_HTTP_UNLOAD");
    if(net_mod)RELEASE(net_clean,sceSysmoduleUnloadModule(SCE_SYSMODULE_NET),"RADIO_NET_UNLOAD");
    ev("RADIO_CLEANUP_OK",net_clean&&aac_clean);
    return net_clean&&aac_clean?0:-1;
#undef RELEASE
#undef CALL
}
/* Retry indefinitely on safe, temporary transport loss. The command
   token remains the same, with cancel checked every 50 ms in backoff.
   Do not reset PCM counters between attempts; queued audio can drain. */
static int producer(SceSize argc,void *argv){
    (void)argc;(void)argv;
    if(local_source)return local_producer();
    int result=0,last_rc=-1;
    if(atomic_load(&cancel))return 0;
    if(!active_url[0]){
        ev("RADIO_URL_INVALID",-1);
        ev("RADIO_CLEANUP_OK",1);
        atomic_store_explicit(&failed,true,memory_order_release);
        return 0;
    }
    unsigned retries=0;
#ifdef VINET_UI_068_RELEASE
    bool had_audio=false;
#endif
#if defined(VINET_MODERN_TLS) && defined(VINET_UI_0610_RELEASE)
    unsigned early_profile=0;
#ifdef VINET_UI_0611_RELEASE
    unsigned receive_stage=0;
#endif
#endif
#ifdef VINET_UI_069_RELEASE
    ev("RADIO_URL_TAG",vinet_url_tag(active_url));
#endif
    for(unsigned attempt=1;!atomic_load(&cancel);attempt=attempt==INT_MAX?1:attempt+1){
        attempt_pcm_frames=0;
        bool can_retry=false;
        ev("RADIO_HTTP_ATTEMPT",(int)attempt);
        memset(&stream_info,0,sizeof(stream_info));info_publish();
#ifdef VINET_UI_068_RELEASE
#if defined(VINET_MODERN_TLS) && defined(VINET_UI_0611_RELEASE)
        bool early_round=false;
#endif
#ifdef VINET_UI_0619_RELEASE
        bool fast_used=false;
#endif
        result=network_attempt(active_url,&can_retry,&last_rc,attempt
#ifdef VINET_UI_0619_RELEASE
                               ,&fast_used
#endif
                               ,had_audio
#if defined(VINET_MODERN_TLS) && defined(VINET_UI_0610_RELEASE)
                               ,&early_profile
#ifdef VINET_UI_0611_RELEASE
                               ,&receive_stage,&early_round
#endif
#endif
                               );
        had_audio=had_audio||attempt_pcm_frames>0;
#else
        result=network_attempt(active_url,&can_retry,&last_rc,attempt);
#endif
        if(result<0||!can_retry||atomic_load(&cancel))break;
        if(attempt_pcm_frames>=vinet_radio_prefill_frames()
#if defined(VINET_MODERN_TLS) && defined(VINET_UI_0611_RELEASE)
           &&!early_round
#endif
          )retries=0;
#ifdef VINET_UI_0619_RELEASE
        if(fast_used)retries=1;
#endif
        if(max_retries>=0&&retries>=(unsigned)max_retries){ev("RADIO_RETRY_LIMIT",max_retries);break;}
        if(retries<UINT_MAX)retries++;
        atomic_store_explicit(&reconnecting,true,memory_order_release);
#ifdef VINET_UI_0615_RELEASE
        unsigned delay_us=retry_seconds*1000000u;
#else
        unsigned delay_us=VINET_RADIO_RETRY_US;
#endif
        ev("RADIO_RECONNECT_WAIT_MS",delay_us/1000);
        for(unsigned tick=0;tick<delay_us/50000&&!atomic_load(&cancel);tick++)
            sceKernelDelayThread(50000);
        if(atomic_load(&cancel))ev("RADIO_HTTP_RETRY_CANCELLED",0);
    }
    atomic_store(&reconnecting,false);
    if(!atomic_load(&cancel)){
        ev("RADIO_SOURCE_ENDED",last_rc);
        atomic_store_explicit(&failed,true,memory_order_release);
    }
    return result;
}
/* Called only by the audio owner after join (or before thread creation).
 * A failed free is a terminal cleanup fault, not permission to reuse. */
static bool free_pcm_extra(void){
    if(queue_mem<0)return true;
    int rc=sceKernelFreeMemBlock(queue_mem);ev("RADIO_PCM_EXT_FREE",rc);
    if(rc<0)return false;
    queue_mem=-1;queue_extra=NULL;queue_frames=VINET_RADIO_BASE_FRAMES;
    return true;
}
static bool setup_pcm(bool extend){
    unsigned target=extend?preferred_pcm_kib:128;
    ev("RADIO_PCM_REQUEST_KIB",(int)preferred_pcm_kib);
    ev("RADIO_RETRY_POLICY",max_retries);
    /* 512 KiB is opt-in. If the budget is unknown or tight, retain
       the proven 256/128 KiB fallbacks. TLS stays at its tested 128 KiB. */
    if(target==512){
        unsigned free_bytes=0;
        if(!budget("RADIO_PCM_BUDGET",&free_bytes)||free_bytes<1536u*1024u)target=256;
    }
#if defined(VINET_UI_0622_RELEASE) && defined(VINET_MODERN_TLS)
    /* The compressed reservation has priority. The existing PCM extension
       is optional: don't consume space needed by SceNet, thread stack,
       transport/module overhead. No compressed-size downgrade. */
    if(target>128&&reserve_mem>=0&&compressed_kib>=512){
        unsigned free_bytes=0;
        if(budget("RADIO_PCM_AFTER_RESERVE",&free_bytes)&&free_bytes<416u*1024u){
            target=128;ev("RADIO_PCM_RESERVE_BASE",1);
        }
    }
#endif
    for(;target>128;target/=2){
        unsigned extra_bytes=(target-128)*1024;
        queue_mem=sceKernelAllocMemBlock("vinet_pcm_extra",SCE_KERNEL_MEMBLOCK_TYPE_USER_RW,extra_bytes,NULL);
        ev("RADIO_PCM_EXT_ALLOC",queue_mem);
        if(queue_mem>=0){
            void *base=NULL;int rc=sceKernelGetMemBlockBase(queue_mem,&base);
            ev("RADIO_PCM_EXT_BASE",rc);
            if(rc>=0&&base){queue_extra=base;queue_frames=(target*1024)/4;break;}
            else if(!free_pcm_extra())return false;
        }
    }
    ev("RADIO_PCM_CAPACITY_BYTES",(int)(queue_frames*2u*sizeof(int16_t)));
    ev("RADIO_PCM_PREFILL_FRAMES",(int)vinet_radio_prefill_frames());
    return true;
}
static bool radio_start(unsigned local){
    if(thread>=0||queue_mem>=0)return false;
    local_source=local;
    memset(&stream_info,0,sizeof(stream_info));info_publish();
    atomic_store(&head,0);atomic_store(&tail,0);atomic_store(&ev_head,0);atomic_store(&ev_tail,0);
    atomic_store(&cancel,false);atomic_store(&failed,false);atomic_store(&reconnecting,false);
#ifdef VINET_UI_0615_RELEASE
    atomic_store(&buffer_oom,false);
#endif
    active_url[0]=0;
    if(!local&&!get_url(active_url))active_url[0]=0;
#if defined(VINET_UI_0622_RELEASE) && defined(VINET_MODERN_TLS)
    if(!local&&active_url[0]&&!reserve_compressed())return false;
    if(local&&!vinet_radio_release_reserve())return false;
#endif
    if(!setup_pcm(local||vinet_url_type(active_url,URL_BYTES)==1)){
#if defined(VINET_UI_0622_RELEASE) && defined(VINET_MODERN_TLS)
        (void)vinet_radio_release_reserve();
#endif
        return false;
    }
    thread=sceKernelCreateThread("vinet_mp3",producer,0x10000110,64*1024,0,SCE_KERNEL_CPU_MASK_SYSTEM,NULL);
    if(thread<0){(void)free_pcm_extra();
#if defined(VINET_UI_0622_RELEASE) && defined(VINET_MODERN_TLS)
        (void)vinet_radio_release_reserve();
#endif
        return false;}
    if(sceKernelStartThread(thread,0,NULL)<0){sceKernelDeleteThread(thread);thread=-1;(void)free_pcm_extra();
#if defined(VINET_UI_0622_RELEASE) && defined(VINET_MODERN_TLS)
        (void)vinet_radio_release_reserve();
#endif
        return false;}
    return true;
}
bool vinet_radio_start(void){return radio_start(0);}
bool vinet_radio_start_local(void){return radio_start(1);}
bool vinet_radio_start_local_aac(void){return radio_start(2);}
static bool radio_end_join(void){
    if(thread<0)return true;
    atomic_store(&cancel,true);
    SceUInt timeout=VINET_RADIO_JOIN_US;int ret=0;
    if(sceKernelWaitThreadEnd(thread,&ret,&timeout)<0)return false;
    int rc=sceKernelDeleteThread(thread);thread=-1;
    bool freed=free_pcm_extra();
    atomic_store(&head,0);atomic_store(&tail,0);
    return rc>=0 && ret==0 && freed;
}

bool vinet_radio_end(void){
    if(!radio_end_join())return false;
#if defined(VINET_UI_0622_RELEASE) && defined(VINET_MODERN_TLS)
    return vinet_radio_release_reserve();
#else
    return true;
#endif
}
#if defined(VINET_UI_0622_RELEASE) && defined(VINET_MODERN_TLS)
bool vinet_radio_end_keep(void){return radio_end_join();}
#endif
