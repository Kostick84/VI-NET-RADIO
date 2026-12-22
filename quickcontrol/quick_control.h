#ifndef VINET_QUICK_CONTROL_H
#define VINET_QUICK_CONTROL_H
#include <stdint.h>
#include <stdbool.h>
#define VQ_PIPE "VinetQuickControl::Commands"
#define VQ_MAGIC 0x564e5143u
#define VQ_DISPLAY_MAGIC 0x564e5144u
#define VQ_STATUS_PREFIX_SIZE 272u
#define VQ_STATUS_CAP_OFFSET 268u
#define VQ_STATUS_SIZE 376u
#define VQ_LANG_RU 1u
#define VQ_LANG_EN 2u
#define VQ_MAX_AGE_US 3000000ull
#define VQ_QUEUE "ux0:/data/VINETRADIO/quick0620-queue.bin"
#define VQ_UPDATE "ux0:/data/VINETRADIO/quick0620-update.bin"
#define VQ_UNKNOWN_GROUP 0xffffffffu
#define VQ_URL_CAP 512u
#define VQ_NAME_CAP 96u
enum { VQ_PREVIOUS=1, VQ_TOGGLE=2, VQ_NEXT=3 };
typedef struct { uint64_t token, issued; uint32_t owner, action; } VqCommand;
typedef struct {uint32_t magic,owner,group,count,index,reserved; uint64_t revision;} VqQueue;
typedef struct {char url[VQ_URL_CAP],name[VQ_NAME_CAP];} VqStation;
typedef struct {uint64_t token; uint32_t magic,owner,epoch,group; VqStation station;} VqUpdate;
/* Appended to the existing heartbeat; the 272-byte prefix remains exactly compatible. */
typedef struct {uint32_t magic,language; char station[VQ_NAME_CAP];} VqDisplay;
static inline bool vq_valid_command(const VqCommand *c,uint64_t token,uint32_t owner,uint64_t now){
    return c->token==token && token && c->owner==owner && owner && c->issued<=now && now-c->issued<=VQ_MAX_AGE_US && c->action>=VQ_PREVIOUS && c->action<=VQ_NEXT;
}
static inline bool vq_neighbor(uint32_t count,uint32_t index,uint32_t action,uint32_t *target){
    if(count==0||count>256||index>=count)return false;
    if(action==VQ_PREVIOUS&&index>0){*target=index-1;return true;}
    if(action==VQ_NEXT&&index+1<count){*target=index+1;return true;}
    return false;
}
#ifdef __cplusplus
static_assert(sizeof(VqCommand)==24 && sizeof(VqQueue)==32 && sizeof(VqUpdate)==632 && sizeof(VqDisplay)==104,"quick IPC ABI");
#else
_Static_assert(sizeof(VqCommand)==24 && sizeof(VqQueue)==32 && sizeof(VqUpdate)==632 && sizeof(VqDisplay)==104,"quick IPC ABI");
#endif
#endif
