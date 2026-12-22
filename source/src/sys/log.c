#include "log.h"
#include <psp2/io/fcntl.h>
#include <psp2/io/stat.h>
#include <psp2/kernel/processmgr.h>
#include <stdio.h>
#include <stdint.h>
#include <string.h>
#if defined(VINET_SYSTEM_TEST) && !defined(VINET_BG_SERVICE)
#define VINET_ASYNC_LOG 1
#include <psp2/kernel/threadmgr.h>
#include <psp2/kernel/cpu.h>
#include <stdatomic.h>
#include <string.h>
#endif

#define OLD_LOG VINET_OLD_LOG_PATH
#ifdef VINET_UI_066_RELEASE
#define LOG_LIMIT (1024 * 1024)
#define LOG_ROTATE_AT (LOG_LIMIT - 8192)
#elif defined(VINET_SYSTEM_TEST)
#define LOG_LIMIT (256 * 1024)
#define LOG_ROTATE_AT (128 * 1024)
#else
#define LOG_LIMIT (64 * 1024)
#define LOG_ROTATE_AT (LOG_LIMIT - 2048)
#endif
static bool ready;
#ifdef VINET_UI_064_RELEASE
static bool quiet=true;
#endif
#ifdef VINET_BG_SERVICE
static char service_batch[8192];
static size_t service_used;
#endif

static bool dir_exists(const char *path)
{
    SceIoStat st = {0};
    return sceIoGetstat(path, &st) >= 0 && SCE_S_ISDIR(st.st_mode);
}

#ifdef VINET_UI_066_RELEASE
bool vinet_log_requested(void){
    SceIoStat st={0};
    return sceIoGetstat(VINET_LOG_SWITCH,&st)>=0&&SCE_S_ISREG(st.st_mode);
}
bool vinet_log_set_requested(bool enabled){
    SceIoStat st={0};
    if(sceIoGetstat(VINET_LOG_SWITCH,&st)>=0){
        if(!SCE_S_ISREG(st.st_mode))return false;
        if(enabled)return true;
        return sceIoRemove(VINET_LOG_SWITCH)>=0&&!vinet_log_requested();
    }
    if(!enabled)return true;
    /* No truncation or removal of a conflicting non-regular path. */
    SceUID fd=sceIoOpen(VINET_LOG_SWITCH,SCE_O_WRONLY|SCE_O_CREAT|SCE_O_EXCL,0666);
    if(fd<0)return false;
    if(sceIoClose(fd)<0){sceIoRemove(VINET_LOG_SWITCH);return false;}
    return vinet_log_requested();
}
bool vinet_log_session_enabled(void){return !quiet;}
static bool rotate(void){
    SceIoStat st={0};
    if(sceIoGetstat(OLD_LOG,&st)>=0){
        if(!SCE_S_ISREG(st.st_mode)||sceIoRemove(OLD_LOG)<0)return false;
    }
    return sceIoRename(VINET_LOG_PATH,OLD_LOG)>=0;
}
#endif

/* A single append transaction for a group of lines, rather than opening and
   closing the card for every trace record. No file I/O in the UI producer. */
static bool append(const char *data,size_t len)
{
    if (!len || len>LOG_LIMIT) return false;
    SceUID fd=sceIoOpen(VINET_LOG_PATH,SCE_O_WRONLY|SCE_O_CREAT|SCE_O_APPEND,0666);
    if(fd<0)return false;
    SceIoStat st={0};
    bool ok=sceIoGetstatByFd(fd,&st)>=0 && SCE_S_ISREG(st.st_mode) && st.st_size>=0;
#ifdef VINET_UI_066_RELEASE
    if(ok && (uint64_t)st.st_size>LOG_LIMIT-len){
        if(sceIoClose(fd)<0||!rotate())return false;
        fd=sceIoOpen(VINET_LOG_PATH,SCE_O_WRONLY|SCE_O_CREAT|SCE_O_APPEND,0666);
        if(fd<0)return false;
        st=(SceIoStat){0};
        ok=sceIoGetstatByFd(fd,&st)>=0&&SCE_S_ISREG(st.st_mode)&&st.st_size>=0;
    }
#endif
    ok=ok&&(uint64_t)st.st_size<=LOG_LIMIT-len;
    size_t pos=0;
    while(ok && pos<len){
        SceSSize n=sceIoWrite(fd,data+pos,(SceSize)(len-pos));
        if(n<=0 || (size_t)n>len-pos)ok=false;else pos+=(size_t)n;
    }
    if(sceIoClose(fd)<0)ok=false;
    return ok;
}

#if defined(VINET_UI_0619_RELEASE) && defined(VINET_BG_SERVICE)
static bool network_line(const char *p,size_t n){
    const char *end=p+n,*key=memchr(p,']',n);
    if(!key||key+2>=end)return false;
    key+=2;size_t len=(size_t)(end-key);
    const char *prefix[]={"RADIO_COMPRESSED","RADIO_HTTP","RADIO_TLS","RADIO_NET","RADIO_URL_TAG","RADIO_STREAM","RADIO_BUFFER","RADIO_RECONNECT","RADIO_RETRY","RADIO_PCM_","RADIO_PREFILL","RADIO_CONTENT_TYPE","RADIO_INFO_KBPS","RADIO_MP3_KBPS","RADIO_BYTES","BG_POLICY","BG_SERVICE_START","SESSION_SYSTEM_US","RADIO_BEGIN","RADIO_CLEANUP","RADIO_MEDIA","RADIO_SOURCE_ENDED","RADIO_FAST_"};
    for(unsigned i=0;i<sizeof(prefix)/sizeof(prefix[0]);i++){
        size_t k=strlen(prefix[i]);if(len>=k&&!memcmp(key,prefix[i],k))return true;
    }
    return false;
}
static void network_append(const char *p,size_t len){
    SceUID fd=-1;
    while(len){
        const char *nl=memchr(p,'\n',len);if(!nl)break;
        size_t n=(size_t)(nl-p)+1;
        if(network_line(p,n)){
            if(fd<0){fd=sceIoOpen(VINET_DATA_DIR "/log-network-buffer.txt",SCE_O_WRONLY|SCE_O_CREAT|SCE_O_APPEND,0666);if(fd<0)return;
                SceIoStat st={0};if(sceIoGetstatByFd(fd,&st)<0||!SCE_S_ISREG(st.st_mode)){sceIoClose(fd);return;}}
            size_t pos=0;while(pos<n){SceSSize w=sceIoWrite(fd,p+pos,(SceSize)(n-pos));if(w<=0||(size_t)w>n-pos){sceIoClose(fd);return;}pos+=(size_t)w;}
        }
        p+=n;len-=n;
    }
    if(fd>=0)sceIoClose(fd);
}
#endif
bool vinet_log_flush(void)
{
#ifdef VINET_BG_SERVICE
    if(!service_used)return true;
#ifdef VINET_UI_0619_RELEASE
    network_append(service_batch,service_used);
#endif
    bool ok=append(service_batch,service_used);
    /* A failed/partial append must not be replayed and duplicate records. */
    service_used=0;
    return ok;
#else
    return true;
#endif
}

#ifdef VINET_ASYNC_LOG
enum { QUEUE_CAP=256, NAME_CAP=80, LINE_CAP=160, BATCH_CAP=32 };
typedef struct { uint64_t us; int result; char name[NAME_CAP]; } LogRecord;
static LogRecord records[QUEUE_CAP];
static atomic_uint head,tail,dropped;
static atomic_bool quitting,failed;
static SceUID writer=-1;
_Static_assert(ATOMIC_INT_LOCK_FREE==2 && ATOMIC_BOOL_LOCK_FREE==2,
               "Logging must not introduce locks to frame submission");

static int writer_main(SceSize argc,void *argv)
{
    (void)argc;(void)argv;
    char batch[BATCH_CAP*LINE_CAP];
    while(true){
        unsigned r=atomic_load_explicit(&tail,memory_order_relaxed);
        unsigned w=atomic_load_explicit(&head,memory_order_acquire);
        if(r==w && atomic_load_explicit(&quitting,memory_order_acquire)){
            /* Synchronize with shutdown before confirming the final queue. */
            w=atomic_load_explicit(&head,memory_order_acquire);
            if(r==w)break;
        }
        if(r==w){sceKernelDelayThread(100000);continue;}
        size_t used=0;
        unsigned count=0;
        while(r!=w && count<BATCH_CAP-1){
            const LogRecord *e=&records[r%QUEUE_CAP];
            int n=snprintf(batch+used,sizeof(batch)-used,"[+%llu us] %s rc=0x%08X\n",
                           (unsigned long long)e->us,e->name,(unsigned)e->result);
            if(n>0 && (size_t)n<sizeof(batch)-used)used+=(size_t)n;
            ++r;++count;
        }
        /* Release consumed slots only after all reads are finished; a slow
           storage device cannot stall or overwrite the application thread. */
        atomic_store_explicit(&tail,r,memory_order_release);
        unsigned lost=atomic_exchange_explicit(&dropped,0,memory_order_relaxed);
        if(lost){
            int n=snprintf(batch+used,sizeof(batch)-used,
                "[+%llu us] LOG_QUEUE_DROPPED rc=0x%08X\n",
                (unsigned long long)sceKernelGetProcessTimeWide(),lost);
            if(n>0 && (size_t)n<sizeof(batch)-used)used+=(size_t)n;
        }
        if(used && !append(batch,used)){
            atomic_store_explicit(&failed,true,memory_order_release);
            return 1;
        }
    }
    return 0;
}
#endif

#ifdef VINET_UI_066_RELEASE
bool vinet_log_init(void){return vinet_log_init_mode(vinet_log_requested());}
bool vinet_log_init_mode(bool enabled)
#else
bool vinet_log_init(void)
#endif
{
    SceIoStat st={0};
    ready=false;
#ifdef VINET_UI_066_RELEASE
    quiet=!enabled;
#endif
#ifdef VINET_BG_SERVICE
    service_used=0;
#endif
    if(!dir_exists("ux0:/data")){
        if(sceIoMkdir("ux0:/data",0777)<0 && !dir_exists("ux0:/data"))return false;
    }
    if(!dir_exists(VINET_DATA_DIR)){
        if(sceIoMkdir(VINET_DATA_DIR,0777)<0 && !dir_exists(VINET_DATA_DIR))return false;
    }
#ifdef VINET_UI_064_RELEASE
    /* Creating the data directory remains required for playlists and BG
       IPC. Intentional quiet mode is a successful init, not a log failure.
       Do not create a writer, format records or touch files unless opted in. */
#ifndef VINET_UI_066_RELEASE
    quiet=sceIoGetstat(VINET_LOG_SWITCH,&st)<0||!SCE_S_ISREG(st.st_mode);
#endif
    if(quiet){ready=true;return true;}
#endif
    if(sceIoGetstat(VINET_LOG_PATH,&st)>=0){
        if(!SCE_S_ISREG(st.st_mode))return false;
        if(st.st_size>=LOG_ROTATE_AT
#if defined(VINET_UI_066_RELEASE) && !defined(VINET_BG_SERVICE)
           ||st.st_size>0 /* New UI session: preserve the previous trace. */
#endif
        ){
#ifdef VINET_UI_066_RELEASE
            if(!rotate())return false;
#else
            SceIoStat old={0};
            if(sceIoGetstat(OLD_LOG,&old)>=0){
                if(!SCE_S_ISREG(old.st_mode)||sceIoRemove(OLD_LOG)<0)return false;
            }
            if(sceIoRename(VINET_LOG_PATH,OLD_LOG)<0)return false;
#endif
        }
    }
#ifdef VINET_ASYNC_LOG
    /* Keep the existing application/audio thread priority; logger is lower.
       Retain static queue memory for the lifetime of the process. */
#ifdef VINET_UI_066_RELEASE
    atomic_store(&head,0);atomic_store(&tail,0);atomic_store(&dropped,0);
    atomic_store(&quitting,false);atomic_store(&failed,false);
#endif
    writer=sceKernelCreateThread("vinet_log",writer_main,0x10000110,
                                32*1024,0,SCE_KERNEL_CPU_MASK_SYSTEM,NULL);
    /* If relative lower priority is not accepted by this firmware, keep
       the known-good system priority instead of losing all diagnostics. */
    if(writer<0)writer=sceKernelCreateThread("vinet_log",writer_main,0x10000100,
                                32*1024,0,SCE_KERNEL_CPU_MASK_SYSTEM,NULL);
    if(writer<0)return false;
    if(sceKernelStartThread(writer,0,NULL)<0){
        sceKernelDeleteThread(writer);writer=-1;return false;
    }
#endif
    ready=true;
    return true;
}

bool vinet_log_event(const char *event,int result)
{
    if(!ready || !event)return false;
#ifdef VINET_UI_064_RELEASE
    if(quiet)return true;
#endif
#ifdef VINET_ASYNC_LOG
    if(atomic_load_explicit(&failed,memory_order_acquire))return false;
    unsigned w=atomic_load_explicit(&head,memory_order_relaxed);
    unsigned r=atomic_load_explicit(&tail,memory_order_acquire);
    if(w-r>=QUEUE_CAP){
        atomic_fetch_add_explicit(&dropped,1,memory_order_relaxed);
        return false;
    }
    LogRecord *e=&records[w%QUEUE_CAP];
    e->us=sceKernelGetProcessTimeWide();e->result=result;
    size_t n=0;
    while(n+1<NAME_CAP && event[n]){e->name[n]=event[n];++n;}
    e->name[n]=0;
    atomic_store_explicit(&head,w+1,memory_order_release);
    return true;
#else
    char line[160];
    int len=snprintf(line,sizeof(line),"[+%llu us] %s rc=0x%08X\n",
                      (unsigned long long)sceKernelGetProcessTimeWide(),event,(unsigned)result);
    if(len<=0 || (size_t)len>=sizeof(line))return false;
#ifdef VINET_BG_SERVICE
    if(service_used+(size_t)len>sizeof(service_batch) && !vinet_log_flush())return false;
    memcpy(service_batch+service_used,line,(size_t)len);
    service_used+=(size_t)len;
    return true;
#else
    return append(line,(size_t)len);
#endif
#endif
}

bool vinet_log_shutdown(void)
{
    ready=false;
#ifdef VINET_UI_064_RELEASE
    if(quiet)return true;
#endif
#ifdef VINET_ASYNC_LOG
    if(writer<0)return false;
    atomic_store_explicit(&quitting,true,memory_order_release);
    SceUInt timeout=3000000;
    int status=-1;
    int rc=sceKernelWaitThreadEnd(writer,&status,&timeout);
    if(rc<0)return false; /* No thread deletion if it is still in card I/O. */
    rc=sceKernelDeleteThread(writer);
    writer=-1;
    return rc>=0 && status==0 && !atomic_load_explicit(&failed,memory_order_acquire);
#else
    return vinet_log_flush();
#endif
}
