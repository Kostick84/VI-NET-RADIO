#ifndef MOCK_LIBIME_H
#define MOCK_LIBIME_H
#include <stdint.h>
#include <string.h>
typedef uint16_t SceWChar16;
#define SCE_IME_WORK_BUFFER_SIZE (20*1024)
#define SCE_IME_MAX_PREEDIT_LENGTH 30
#define SCE_IME_MAX_TEXT_LENGTH 2048
#define SCE_IME_LANGUAGE_ENGLISH 0x4
#define SCE_IME_LANGUAGE_RUSSIAN 0x400
#define SCE_IME_TYPE_DEFAULT 0
#define SCE_IME_TYPE_URL 4
#define SCE_IME_OPTION_NO_AUTO_CAPITALIZATION 2
#define SCE_IME_OPTION_NO_ASSISTANCE 4
enum {SCE_IME_EVENT_OPEN,SCE_IME_EVENT_UPDATE_TEXT,SCE_IME_EVENT_UPDATE_CARET,SCE_IME_EVENT_CHANGE_SIZE,SCE_IME_EVENT_PRESS_CLOSE,SCE_IME_EVENT_PRESS_ENTER};
typedef struct {unsigned id;union {struct {unsigned preeditIndex,preeditLength,caretIndex;SceWChar16 *str;unsigned editIndex;int editLengthChange;} text;} param;} SceImeEventData;
typedef struct {unsigned type,option,maxTextLength;uint64_t supportedLanguages;void *work,*arg;void (*handler)(void*,const SceImeEventData*);SceWChar16 *initialText,*inputTextBuffer;} SceImeParam;
static inline void sceImeParamInit(SceImeParam *p){memset(p,0,sizeof(*p));}
int sceImeOpen(const SceImeParam *);
int sceImeUpdate(void);
int sceImeClose(void);
#endif
