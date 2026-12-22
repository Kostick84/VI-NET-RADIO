#ifndef VINET_IME_INPUT_H
#define VINET_IME_INPUT_H
#include <stdbool.h>
enum {
    VINET_IME_CANCEL=-1,VINET_IME_LIMIT=-2,VINET_IME_ERROR=-3,
    VINET_IME_PENDING=0,VINET_IME_ACCEPT=1,VINET_IME_CHANGED=2,VINET_IME_PREVIEW_LIMIT=3
};
bool vinet_ime_begin(const char *text,bool url);
bool vinet_ime_active(void);
/* CHANGED: live UTF-8 preview; ACCEPT: final UTF-8 text. No output on
   CANCEL, LIMIT, ERROR or PREVIEW_LIMIT. ACCEPT, CANCEL, LIMIT and ERROR close IME. */
int vinet_ime_poll(char *out,unsigned cap);
void vinet_ime_cancel(void);
unsigned vinet_ime_caret(void);
void vinet_ime_move(int delta);
void vinet_ime_set(unsigned index);
#endif
