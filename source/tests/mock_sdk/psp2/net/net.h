#ifndef MOCK_NET_H
#define MOCK_NET_H
typedef struct {void *memory;int size;int flags;} SceNetInitParam;
int sceNetInit(SceNetInitParam*);
int sceNetTerm(void);
#endif
