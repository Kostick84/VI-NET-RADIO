#include "bgm_recovery_policy.h"
#include <assert.h>
#include <stdio.h>

static VinetBgmRecoveryDecision lose(VinetBgmRecovery *p,uint64_t at)
{
    vinet_bgm_observe(p,1,at-800000);
    vinet_bgm_observe(p,1,at-50000);
    vinet_bgm_observe(p,0,at);
    return vinet_bgm_begin(p,at);
}
int main(void)
{
    VinetBgmRecovery p={.armed=true};
    assert(lose(&p,1000000)==VINET_BGM_TRY);
    vinet_bgm_result(&p,0,1);
    assert(vinet_bgm_begin(&p,1100000)==VINET_BGM_WAIT_STABLE);
    assert(!vinet_bgm_observe(&p,1,1200000));
    assert(!vinet_bgm_observe(&p,1,1949999));
    assert(vinet_bgm_observe(&p,1,1950000));
    vinet_bgm_observe(&p,0,2000000);
    assert(vinet_bgm_begin(&p,2000000)==VINET_BGM_TRY);
    vinet_bgm_result(&p,0,1);
    assert(lose(&p,3000000)==VINET_BGM_TRY);
    vinet_bgm_result(&p,0,1);
    assert(lose(&p,4000000)==VINET_BGM_TRY);
    vinet_bgm_result(&p,0,1);
    assert(lose(&p,5000000)==VINET_BGM_RATE_LIMIT);
    assert(p.total==4);
    assert(lose(&p,10999999)==VINET_BGM_RATE_LIMIT); /* oldest call not yet aged out */
    assert(lose(&p,12000000)==VINET_BGM_TRY);
    vinet_bgm_result(&p,0,1);
    for(uint64_t t=24000000;t<=120000000;t+=12000000){
        assert(lose(&p,t)==VINET_BGM_TRY);
        vinet_bgm_result(&p,0,1);
    }
    assert(p.total==14);
    VinetBgmRecovery denied={.armed=true};
    assert(lose(&denied,1000000)==VINET_BGM_TRY);
    vinet_bgm_result(&denied,-1,0);
    assert(lose(&denied,20000000)==VINET_BGM_REFUSED);
    VinetBgmRecovery ineffective={.armed=true};
    assert(lose(&ineffective,1000000)==VINET_BGM_TRY);
    vinet_bgm_result(&ineffective,0,0);
    assert(lose(&ineffective,20000000)==VINET_BGM_REFUSED);
    puts("PASS: 750 ms stable rearm, 4/10 s sliding budget, repeated lock/unlock over long session, denial or ineffective setter disables recovery until replay.");
}
