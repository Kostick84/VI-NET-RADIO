#ifndef VINET_STORE_H
#define VINET_STORE_H
#include <stdbool.h>
#include <stddef.h>
/* >=0 bytes, -1 absent, -2 unreadable/error; recover .bak only when main absent. */
int vinet_store_read(const char *path,char *data,size_t cap,bool *recovered);
bool vinet_store_replace(const char *path,const char *data,size_t len);
#endif
