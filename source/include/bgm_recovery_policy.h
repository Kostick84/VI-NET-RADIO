#ifndef VINET_BGM_RECOVERY_POLICY_H
#define VINET_BGM_RECOVERY_POLICY_H
#include <stdbool.h>
#include <stdint.h>

/* Local-only, already acquired BGM port. The system can revoke adoption
   at both screen transitions. Rearm only after actual stable observation,
   never repeatedly fight a persistent revocation or a refused setter. */
enum { VINET_BGM_POLL_US=100000, VINET_BGM_STABLE_US=750000,
       VINET_BGM_WINDOW_US=10000000, VINET_BGM_WINDOW_CALLS=4 };
typedef struct {
    uint64_t stable_since, recent[VINET_BGM_WINDOW_CALLS];
    unsigned next,count,total;
    bool armed,disabled,stable;
} VinetBgmRecovery;
typedef enum { VINET_BGM_TRY, VINET_BGM_WAIT_STABLE, VINET_BGM_REFUSED,
               VINET_BGM_RATE_LIMIT } VinetBgmRecoveryDecision;

static inline bool vinet_bgm_observe(VinetBgmRecovery *p,int adopted,uint64_t now)
{
    if(adopted!=1){p->stable=false;return false;}
    if(!p->stable){p->stable=true;p->stable_since=now;}
    if(!p->armed&&!p->disabled&&now>=p->stable_since&&now-p->stable_since>=VINET_BGM_STABLE_US){
        p->armed=true;return true;
    }
    return false;
}
static inline VinetBgmRecoveryDecision vinet_bgm_begin(VinetBgmRecovery *p,uint64_t now)
{
    if(p->disabled)return VINET_BGM_REFUSED;
    if(!p->armed)return VINET_BGM_WAIT_STABLE;
    if(p->count==VINET_BGM_WINDOW_CALLS &&
       (now<p->recent[p->next] || now-p->recent[p->next]<VINET_BGM_WINDOW_US)){
        p->armed=false;p->stable=false;return VINET_BGM_RATE_LIMIT;
    }
    p->recent[p->next]=now;
    p->next=(p->next+1u)%VINET_BGM_WINDOW_CALLS;
    if(p->count<VINET_BGM_WINDOW_CALLS)++p->count;
    ++p->total;
    p->armed=false;p->stable=false;
    return VINET_BGM_TRY;
}
static inline void vinet_bgm_result(VinetBgmRecovery *p,int rc,int after)
{
    if(rc!=0||after!=1){p->disabled=true;p->armed=false;}
}
#endif
