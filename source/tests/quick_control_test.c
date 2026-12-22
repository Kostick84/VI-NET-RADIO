#include "quick_control.h"
#include <assert.h>
#include <stdio.h>
int main(void){
    VqCommand cmd={42,10000000,7,VQ_NEXT};uint32_t t=999;
    assert(vq_valid_command(&cmd,42,7,10000000));
    assert(!vq_valid_command(&cmd,41,7,10000000));
    assert(!vq_valid_command(&cmd,42,8,10000000));
    assert(!vq_valid_command(&cmd,42,7,9999999));
    assert(vq_valid_command(&cmd,42,7,13000000));
    assert(!vq_valid_command(&cmd,42,7,13000001));
    cmd.action=4;assert(!vq_valid_command(&cmd,42,7,10000000));
    assert(!vq_neighbor(0,0,VQ_NEXT,&t));
    assert(!vq_neighbor(1,0,VQ_NEXT,&t));
    assert(!vq_neighbor(3,0,VQ_PREVIOUS,&t));
    assert(!vq_neighbor(3,2,VQ_NEXT,&t));
    assert(vq_neighbor(3,1,VQ_NEXT,&t)&&t==2);
    assert(vq_neighbor(3,1,VQ_PREVIOUS,&t)&&t==0);
    puts("PASS: quick command session, owner, age, action and non-wrapping boundaries");
    return 0;
}
