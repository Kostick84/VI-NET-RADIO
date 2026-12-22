#define _POSIX_C_SOURCE 200809L
#include "log.h"
#include "mock_vita.h"
#include <psp2/io/fcntl.h>
#include <psp2/io/stat.h>
#include <assert.h>
#include <pthread.h>
#include <stdatomic.h>
#include <time.h>
#include <stdio.h>
#include <string.h>
static pthread_t th;
static SceKernelThreadEntry entry;
static atomic_bool unblock,writing;
static atomic_uint ticks;
static char data[262144];
static size_t size;
static unsigned opens,writes,closes;
#ifdef VINET_UI_064_RELEASE
static bool marker,marker_dir,data_exists,app_exists;
static unsigned threads,log_stats,mkdirs;
#ifdef VINET_UI_066_RELEASE
static bool log_present,old_present,marker_create_fail,marker_remove_fail;
static unsigned rotations;
#endif
#endif
static void sleep_us(unsigned us){
    struct timespec t={us/1000000,(long)(us%1000000)*1000};
    nanosleep(&t,NULL);
}
static void *run(void *u){(void)u;return (void*)(intptr_t)entry(0,NULL);}
SceUID sceKernelCreateThread(const char*n,SceKernelThreadEntry e,int p,SceSize s,SceUInt a,int c,const void*o)
{(void)n;(void)p;(void)s;(void)a;(void)o;assert(c==SCE_KERNEL_CPU_MASK_SYSTEM);
#ifdef VINET_UI_064_RELEASE
    threads++;
#endif
    entry=e;return 1;}
int sceKernelStartThread(SceUID i,SceSize a,void*p){(void)i;(void)a;(void)p;return pthread_create(&th,NULL,run,NULL);}
int sceKernelWaitThreadEnd(SceUID i,int *s,SceUInt *t){(void)i;(void)t;void *v=NULL;int rc=pthread_join(th,&v);*s=(int)(intptr_t)v;return rc;}
int sceKernelDeleteThread(SceUID i){(void)i;return 0;}
int sceKernelDelayThread(unsigned u){sleep_us(u);return 0;}
uint64_t sceKernelGetProcessTimeWide(void){return atomic_fetch_add(&ticks,100)+100;}
int sceIoGetstat(const char *p,SceIoStat*s){
#ifdef VINET_UI_064_RELEASE
    if(!strcmp(p,"ux0:/data")){if(!data_exists)return -1;s->st_mode=1;s->st_size=0;return 0;}
    if(!strcmp(p,VINET_DATA_DIR)){if(!app_exists)return -1;s->st_mode=1;s->st_size=0;return 0;}
    if(!strcmp(p,VINET_LOG_SWITCH)){if(!marker)return -1;s->st_mode=marker_dir?1:2;s->st_size=0;return 0;}
    if(!strcmp(p,VINET_LOG_PATH)){
        ++log_stats;
#ifdef VINET_UI_066_RELEASE
        if(log_present){s->st_mode=2;s->st_size=size;return 0;}
#endif
    }
#ifdef VINET_UI_066_RELEASE
    if(!strcmp(p,VINET_OLD_LOG_PATH)&&old_present){s->st_mode=2;s->st_size=0;return 0;}
#endif
#else
    if(!strcmp(p,"ux0:/data") || !strcmp(p,VINET_DATA_DIR)){s->st_mode=1;s->st_size=0;return 0;}
#endif
    return -1;
}
int sceIoMkdir(const char*p,int m){(void)m;
#ifdef VINET_UI_064_RELEASE
    mkdirs++;if(!strcmp(p,"ux0:/data"))data_exists=true;else if(!strcmp(p,VINET_DATA_DIR))app_exists=true;else assert(0);
    return 0;
#else
    (void)p;assert(0);return -1;
#endif
}
int sceIoRemove(const char*p){
#ifdef VINET_UI_066_RELEASE
    if(!strcmp(p,VINET_LOG_SWITCH)){
        if(!marker||marker_dir||marker_remove_fail)return -1;
        marker=false;return 0;
    }
    if(!strcmp(p,VINET_OLD_LOG_PATH)&&old_present){old_present=false;return 0;}
#endif
    (void)p;assert(0);return -1;
}
int sceIoRename(const char*a,const char*b){
#ifdef VINET_UI_066_RELEASE
    assert(!strcmp(a,VINET_LOG_PATH)&&!strcmp(b,VINET_OLD_LOG_PATH)&&log_present&&!old_present);
    log_present=false;old_present=true;size=0;memset(data,0,sizeof(data));rotations++;return 0;
#else
    (void)a;(void)b;assert(0);return -1;
#endif
}
SceUID sceIoOpen(const char*p,int f,int m){
    (void)f;(void)m;
#ifdef VINET_UI_066_RELEASE
    if(!strcmp(p,VINET_LOG_SWITCH)){
        assert((f&SCE_O_CREAT)&&(f&SCE_O_EXCL));
        if(marker||marker_create_fail)return -1;
        marker=true;return 3;
    }
    log_present=true;
#endif
    assert(!strcmp(p,VINET_LOG_PATH));++opens;return 2;
}
int sceIoGetstatByFd(SceUID fd,SceIoStat*s){assert(fd==2);s->st_mode=2;s->st_size=size;return 0;}
SceSSize sceIoWrite(SceUID fd,const void*p,SceSize n){
    assert(fd==2);atomic_store(&writing,true);
    /* Emulate a removable card that is blocked indefinitely until the
       producer releases it. Producer must still complete quickly. */
    while(!atomic_load(&unblock))sleep_us(1000);
    assert(size+n<sizeof(data));memcpy(data+size,p,n);size+=n;++writes;return (SceSSize)n;
}
int sceIoClose(SceUID fd){
#ifdef VINET_UI_066_RELEASE
    if(fd==3)return 0;
#endif
    assert(fd==2);++closes;return 0;
}
#ifdef VINET_UI_064_RELEASE
static void quiet_before_opt_in(void){
    /* Default mode must still create the application's data directory. */
    assert(vinet_log_init()&&data_exists&&app_exists&&mkdirs==2);
    for(unsigned i=0;i<1000;i++)assert(vinet_log_event("QUIET",(int)i));
#ifdef VINET_UI_066_RELEASE
    assert(!vinet_log_requested()&&!vinet_log_session_enabled());
    marker_create_fail=true;assert(!vinet_log_set_requested(true)&&!vinet_log_requested());marker_create_fail=false;
    assert(vinet_log_set_requested(true)&&vinet_log_requested()&&!vinet_log_session_enabled());
    assert(vinet_log_event("STILL_QUIET",0));
    marker_remove_fail=true;assert(!vinet_log_set_requested(false)&&vinet_log_requested());marker_remove_fail=false;
    assert(vinet_log_set_requested(false)&&!vinet_log_requested());
#endif
    assert(vinet_log_flush()&&vinet_log_shutdown());
    assert(!opens&&!writes&&!closes&&!threads&&!log_stats&&!atomic_load(&ticks));
    assert(!vinet_log_event("AFTER_SHUTDOWN",0));
    marker=true;marker_dir=true;
    assert(vinet_log_init()&&vinet_log_event("DIRECTORY_IS_NOT_OPT_IN",0)&&vinet_log_shutdown());
    assert(!opens&&!threads&&!log_stats);
#ifdef VINET_UI_066_RELEASE
    assert(!vinet_log_set_requested(true)&&!vinet_log_set_requested(false)&&marker_dir);
    marker=false;marker_dir=false;
    assert(vinet_log_set_requested(true)&&vinet_log_requested());
#else
    marker_dir=false; /* an empty regular enable-logs.txt enables the normal logger */
#endif
    puts("PASS: diagnostics disabled by default (zero log I/O/worker/timestamps), data directory created, regular-file opt-in.");
}
#endif
#ifdef VINET_UI_066_RELEASE
static void rotation_test(void){
    unsigned old_rotations=rotations;
    assert(vinet_log_set_requested(true));
    assert(vinet_log_init()&&vinet_log_session_enabled());
    unsigned after_start=rotations;
#ifndef VINET_BG_SERVICE
    assert(after_start>old_rotations);
#else
    assert(after_start==old_rotations);
#endif
    size=1024*1024-1;log_present=true; /* emulate a full current trace */
    assert(vinet_log_event("AFTER_LIMIT",77));
    assert(vinet_log_shutdown()&&rotations==after_start+1&&old_present);
    assert(strstr(data,"AFTER_LIMIT rc=0x0000004D"));
    assert(vinet_log_set_requested(false)&&!vinet_log_requested());
    assert(vinet_log_init()&&!vinet_log_session_enabled()&&vinet_log_shutdown());
    puts("PASS: persistent toggle, pinned session mode, current log rotates at size limit and continues writing; no deletion of nonregular marker.");
}
#endif
#ifdef VINET_BG_SERVICE
int main(void){
#ifdef VINET_UI_064_RELEASE
    quiet_before_opt_in();
#endif
    atomic_store(&unblock,true);
    assert(vinet_log_init());
#ifdef VINET_UI_066_RELEASE
    assert(vinet_log_session_enabled()&&vinet_log_set_requested(false)&&!vinet_log_requested()&&vinet_log_session_enabled());
#endif
    for(unsigned i=0;i<30;i++)assert(vinet_log_event("SERVICE_BATCH",(int)i));
    assert(opens==0&&writes==0);
    assert(vinet_log_flush()&&opens==1&&writes==1&&closes==1);
    assert(vinet_log_flush()&&opens==1);
    assert(strstr(data,"SERVICE_BATCH rc=0x00000000"));
    assert(strstr(data,"SERVICE_BATCH rc=0x0000001D"));
    for(unsigned i=0;i<400;i++)assert(vinet_log_event("OVERFLOW_FLUSH",(int)i));
    assert(opens>1&&opens<10);
    assert(vinet_log_shutdown()&&opens==closes&&opens==writes);
    assert(strstr(data,"OVERFLOW_FLUSH rc=0x0000018F"));
    assert(!vinet_log_event("AFTER_SHUTDOWN",0));
    puts("PASS: service bounded batch, no per-record card writes, full-buffer flush, explicit and shutdown flush.");
#ifdef VINET_UI_066_RELEASE
    rotation_test();
    assert(!vinet_log_requested()&&vinet_log_init_mode(true)&&vinet_log_session_enabled());
    assert(vinet_log_event("OWNER_OPTED_IN",1)&&vinet_log_shutdown());
    assert(vinet_log_set_requested(true)&&vinet_log_init_mode(false)&&!vinet_log_session_enabled());
    unsigned before=opens;assert(vinet_log_event("OWNER_OPTED_OUT",0)&&vinet_log_shutdown()&&opens==before);
    puts("PASS: service obeys owner's startup mode independently of changed preference.");
#endif
}
#else
int main(void){
#ifdef VINET_UI_064_RELEASE
    quiet_before_opt_in();
#endif
    assert(vinet_log_init());
#ifdef VINET_UI_066_RELEASE
    assert(vinet_log_session_enabled()&&vinet_log_set_requested(false)&&!vinet_log_requested()&&vinet_log_session_enabled());
#endif
    assert(vinet_log_event("FIRST",7));
    for(int i=0;i<1000 && !atomic_load(&writing);++i)sleep_us(1000);
    assert(atomic_load(&writing));
    unsigned accepted=0,dropped=0;
    for(unsigned i=0;i<400;++i){
        char name[30];snprintf(name,sizeof(name),"RECORD_%03u",i);
        if(vinet_log_event(name,(int)i))++accepted;else ++dropped;
    }
    assert(accepted==256 && dropped==144);
    atomic_store(&unblock,true);
    assert(vinet_log_shutdown());
    assert(opens==closes && opens==writes && opens<20);
    assert(strstr(data,"FIRST rc=0x00000007"));
    for(unsigned i=0;i<accepted;++i){
        char name[80];snprintf(name,sizeof(name),"RECORD_%03u rc=0x%08X",i,i);assert(strstr(data,name));
    }
    assert(strstr(data,"LOG_QUEUE_DROPPED rc=0x00000090"));
    assert(!vinet_log_event("AFTER_SHUTDOWN",0));
    puts("PASS: asynchronous log queue, blocked card does not stall producer, copied record names, bounded queue/drop report, batched writes, shutdown flush.");
#ifdef VINET_UI_066_RELEASE
    rotation_test();
#endif
}

#endif
