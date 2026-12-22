#include <assert.h>
#include <stdio.h>
#include "touch_gesture.h"
int main(void){
    VinetGesture g={0};VinetGestureEvent e;
#define SAMPLE(n,id,x,y,step) vinet_gesture_sample(&g,n,id,x,y,step)
    assert(SAMPLE(1,1,80,400,39).kind==VGEST_NONE);
    assert(SAMPLE(0,0,0,0,0).kind==VGEST_NONE);
    assert(SAMPLE(1,1,80,400,39).kind==VGEST_NONE);
    assert(SAMPLE(1,1,81,393,39).kind==VGEST_NONE);
    e=SAMPLE(1,1,81,375,39);assert(e.kind==VGEST_SCROLL&&e.rows==1&&e.y==400);
    e=SAMPLE(1,1,81,240,39);assert(e.kind==VGEST_SCROLL&&e.rows==3);
    e=SAMPLE(1,1,81,290,39);assert(e.kind==VGEST_SCROLL&&e.rows==-1);
    assert(SAMPLE(0,0,0,0,0).kind==VGEST_NONE);
    SAMPLE(1,2,80,200,39);
    e=SAMPLE(1,2,80,285,39);assert(e.kind==VGEST_SCROLL&&e.rows==-2);
    assert(SAMPLE(0,0,0,0,0).kind==VGEST_NONE);
    SAMPLE(1,3,80,200,39);SAMPLE(1,3,85,204,39);
    e=SAMPLE(0,0,0,0,0);assert(e.kind==VGEST_TAP&&e.x==80&&e.y==200);
    SAMPLE(1,4,80,200,39);SAMPLE(1,4,80,140,39);SAMPLE(1,4,80,200,39);
    assert(SAMPLE(0,0,0,0,0).kind==VGEST_NONE);
    SAMPLE(1,5,80,200,39);SAMPLE(1,5,160,204,39);
    assert(SAMPLE(0,0,0,0,0).kind==VGEST_NONE);
    SAMPLE(1,6,80,200,39);SAMPLE(2,6,80,200,39);
    assert(SAMPLE(0,0,0,0,0).kind==VGEST_NONE);
    SAMPLE(1,7,80,200,39);SAMPLE(1,8,80,190,39);
    assert(SAMPLE(0,0,0,0,0).kind==VGEST_NONE);
    SAMPLE(1,9,80,200,39);vinet_gesture_reset(&g);
    assert(SAMPLE(0,0,0,0,0).kind==VGEST_NONE);
    puts("PASS: live drag up/down, direction reversal, tap, no tap after drag, horizontal/multitouch/ID changes and reset.");
}
