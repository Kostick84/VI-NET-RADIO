#ifndef VINET_TOUCH_GESTURE_H
#define VINET_TOUCH_GESTURE_H
#include <stdbool.h>
typedef struct {
    bool armed,down,blocked,moved,dragged,emitted;
    unsigned id;
    int x0,y0,rows,step;
} VinetGesture;
enum {VGEST_NONE,VGEST_TAP,VGEST_SCROLL};
typedef struct {int kind,x,y,rows;} VinetGestureEvent;
static inline void vinet_gesture_reset(VinetGesture *g){*g=(VinetGesture){0};}
static inline VinetGestureEvent vinet_gesture_sample(VinetGesture *g,unsigned count,unsigned id,int x,int y,int row_step){
    const VinetGestureEvent none={0};
    if(!count){
        if(!g->armed){g->armed=true;return none;}
        if(!g->down)return none;
        VinetGestureEvent out={0};
        if(!g->blocked&&!g->moved)out=(VinetGestureEvent){VGEST_TAP,g->x0,g->y0,0};
        /* A drag never becomes a tap, even if it returns to its start. */
        g->down=g->blocked=g->moved=g->dragged=g->emitted=false;
        return out;
    }
    if(!g->armed)return none;
    if(count!=1){g->down=true;g->blocked=true;return none;}
    if(!g->down){
        g->down=true;g->id=id;g->x0=x;g->y0=y;g->step=row_step;g->rows=0;
        g->blocked=g->moved=g->dragged=g->emitted=false;return none;
    }
    if(g->blocked||id!=g->id){g->blocked=true;return none;}
    int dx=x-g->x0,dy=y-g->y0,ax=dx<0?-dx:dx,ay=dy<0?-dy:dy;
    if(!g->moved&&(ax>=12||ay>=12)){
        g->moved=true;g->dragged=g->step>0&&ay>ax;
    }
    if(!g->dragged)return none;
    /* Quantize displacement relative to the original contact. This makes
       reversing direction natural, and feeds scrolling continuously. */
    int distance=-dy;
    int target=(distance+(distance<0?-g->step/2:g->step/2))/g->step;
    int delta=target-g->rows;
    if(!delta)return none;
    g->rows=target;g->emitted=true;
    return (VinetGestureEvent){VGEST_SCROLL,g->x0,g->y0,delta};
}
#endif
