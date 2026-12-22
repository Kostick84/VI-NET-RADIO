#include "aac_decoder.h"
#include <libavcodec/avcodec.h>
#include <libavutil/frame.h>
#include <libavutil/log.h>
#include <libavutil/mem.h>
#include <libavutil/samplefmt.h>
#include <string.h>

static AVCodecContext *ctx;
static AVPacket *packet;
static AVFrame *pcm;
static bool opened;
static void (*sink)(const char *,int);
static void ev(const char *name,int rc){if(sink)sink(name,rc);}

bool vinet_aac_open(const VinetAdts *f,void (*event)(const char *,int)){
    if(ctx||packet||pcm||!vinet_adts_supported(f))return false;
    sink=event;
    /* The FFmpeg build has only the software AAC decoder; no FFmpeg network,
       file, device, encoder, hardware accelerator or worker thread. */
    av_log_set_level(AV_LOG_QUIET);
    av_max_alloc(1024u*1024u);
    const AVCodec *codec=avcodec_find_decoder(AV_CODEC_ID_AAC);
    if(!codec){ev("AAC_SW_FIND",-1);return false;}
    ctx=avcodec_alloc_context3(codec);
    packet=av_packet_alloc();pcm=av_frame_alloc();
    if(!ctx||!packet||!pcm){ev("AAC_SW_ALLOC",-1);return false;}
    ctx->thread_count=1;ctx->err_recognition=AV_EF_CAREFUL;
    int rc=avcodec_open2(ctx,codec,NULL);
    ev("AAC_SW_OPEN",rc);
    opened=rc>=0;
    return opened;
}
static int16_t sample16(float x){
    /* Reject NaN rather than invoking undefined behavior converting it. */
    if(x!=x)return 0;
    if(x>=1.0f)return 32767;
    if(x<=-1.0f)return -32768;
    return (int16_t)(x*32768.0f);
}
int vinet_aac_frame(const uint8_t *frame,size_t available,const VinetAdts *f,
                    int16_t *dst,size_t cap,VinetAacOutput *output){
    if(output)*output=(VinetAacOutput){0};
    if(!opened||!frame||!dst||!output||!vinet_adts_supported(f)||available<f->bytes)return -1;
    /* av_new_packet provides required zero-padded input and bounded size. */
    int rc=av_new_packet(packet,(int)f->bytes);
    if(rc<0){ev("AAC_SW_PACKET",rc);return -1;}
    memcpy(packet->data,frame,f->bytes);
    rc=avcodec_send_packet(ctx,packet);av_packet_unref(packet);
    if(rc<0){ev("AAC_SW_SEND",rc);return -1;}
    rc=avcodec_receive_frame(ctx,pcm);
    if(rc==AVERROR(EAGAIN))return 0;
    if(rc<0){ev("AAC_SW_RECEIVE",rc);return -1;}
    int ch=pcm->ch_layout.nb_channels,n=pcm->nb_samples,rate=pcm->sample_rate;
    int result=-1;
    if((ch!=1&&ch!=2)||n<=0||n>2048||rate<7350||rate>96000||
       (size_t)n*(size_t)ch>cap||!pcm->extended_data){
        ev("AAC_SW_FORMAT",-1);goto done;
    }
    if(pcm->format==AV_SAMPLE_FMT_FLTP){
        for(int c=0;c<ch;c++){
            const float *src=(const float *)pcm->extended_data[c];
            if(!src)goto done;
            for(int i=0;i<n;i++)dst[i*ch+c]=sample16(src[i]);
        }
    }else if(pcm->format==AV_SAMPLE_FMT_FLT&&pcm->extended_data[0]){
        const float *src=(const float *)pcm->extended_data[0];
        for(int i=0;i<n*ch;i++)dst[i]=sample16(src[i]);
    }else {ev("AAC_SW_SAMPLE_FORMAT",pcm->format);goto done;}
    *output=(VinetAacOutput){(unsigned)rate,(unsigned)ch};
    result=n;
done:
    av_frame_unref(pcm);
    return result;
}
bool vinet_aac_close(void){
    opened=false;
    av_frame_free(&pcm);av_packet_free(&packet);avcodec_free_context(&ctx);
    ev("AAC_SW_CLOSE",0);sink=NULL;return true;
}
