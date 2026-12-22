/* Derived from Breezyslasher/playstation-shell-companion, GPL-3.0.
 * VI-NET RADIO quick control: row UI and nonblocking command pipe only. */
#include <psp2/appmgr.h>
#include <psp2/io/dirent.h>
#include <psp2/io/fcntl.h>
#include <psp2/io/stat.h>
#include <psp2/kernel/clib.h>
#include <psp2/kernel/modulemgr.h>
#include <psp2/kernel/processmgr.h>
#include <psp2/kernel/sysmem.h>
#include <psp2/kernel/threadmgr.h>
#include <psp2/power.h>
#include <psp2/rtc.h>
#include <psp2/sysmodule.h>

#include <limits>  // before PAF's headers: their vector uses it without including it
#include <stdarg.h>
#include <stdint.h>

#include <paf.h>
#include "quick_control.h"
#include "quick_text.h"
extern "C" int vqSetScale(paf::ui::Widget*,const paf::math::v4&,void*,int,int,float,void*,void*);

// Not declared by every SDK's headers.
extern "C" int sceAppMgrGetIdByName(SceUID* pid, const char* name);


// No C runtime here: what the compiler may call for it, from the kernel's.
// new and delete are PAF's (built with -fno-sized-deallocation, so delete is
// always the one PAF exports), as in ElevenMPV-A's plugin.
extern "C" void* memcpy(void* dst, const void* src, size_t n) {
    return sceClibMemcpy(dst, src, n);
}
extern "C" void* memset(void* dst, int c, size_t n) {
    return sceClibMemset(dst, c, n);
}
// What a pure virtual function's slot holds in the vtables of PAF's abstract
// classes this module emits; never called.
extern "C" void __cxa_pure_virtual() {
    for (;;) sceKernelDelayThread(1000000);
}

namespace {

// ── The log ─────────────────────────────────────────────────────────────────
// Lines are put together where they happen, SceShell's UI thread included,
// and kept in a ring; the watch thread writes them to the card, so that no
// line waits for the card on a thread SceShell draws with.
#define SC_LOG_DIR "ux0:data/VINETQUICK"
const char* const kLogPath = SC_LOG_DIR "/quickcontrol.log";
const char* const kLogPrevPath = SC_LOG_DIR "/quickcontrol.prev.log";
const int kLogMax = 512 * 1024;
const int kRingLines = 32;  // drained every 100 ms; 15 KB
const int kLineMax = 320;

struct RingLine {
    int n;
    char text[kLineMax];
};
RingLine g_ring[kRingLines];
int g_ringHead, g_ringCount, g_ringDropped;
SceUID g_ringLock = -1;
SceUID g_log = -1;
int g_logged;

void logLine(const char* fmt, ...) __attribute__((format(printf, 1, 2)));
void logLine(const char* fmt, ...) {
    if (g_ringLock < 0) return;
    char line[kLineMax];
    SceDateTime t;
    sceClibMemset(&t, 0, sizeof(t));
    sceRtcGetCurrentClockLocalTime(&t);
    int n = sceClibSnprintf(line, sizeof(line), "%02u:%02u:%02u.%03u ", t.hour, t.minute,
                            t.second, t.microsecond / 1000);
    va_list ap;
    va_start(ap, fmt);
    n += sceClibVsnprintf(line + n, sizeof(line) - n - 1, fmt, ap);
    va_end(ap);
    if (n > (int)sizeof(line) - 2) n = sizeof(line) - 2;
    line[n++] = '\n';
    if (sceKernelTryLockMutex(g_ringLock, 1)<0) return;
    if (g_ringCount < kRingLines) {
        RingLine& r = g_ring[(g_ringHead + g_ringCount) % kRingLines];
        sceClibMemcpy(r.text, line, n);
        r.n = n;
        g_ringCount++;
    } else {
        g_ringDropped++;
    }
    sceKernelUnlockMutex(g_ringLock, 1);
}

// The watch thread's: the lines kept so far, to the card.
void logDrain() {
    if (g_log < 0 || g_ringLock < 0) return;
    int wrote = 0;
    for (;;) {
        RingLine line;
        int dropped = 0;
        sceKernelLockMutex(g_ringLock, 1, NULL);
        const bool any = g_ringCount > 0;
        if (any) {
            line = g_ring[g_ringHead];
            g_ringHead = (g_ringHead + 1) % kRingLines;
            g_ringCount--;
        } else {
            dropped = g_ringDropped;
            g_ringDropped = 0;
        }
        sceKernelUnlockMutex(g_ringLock, 1);
        if (!any) {
            if (dropped) {
                char note[64];
                const int n = sceClibSnprintf(note, sizeof(note), "(%d lines not kept)\n", dropped);
                sceIoWrite(g_log, note, n);
                wrote++;
            }
            break;
        }
        if (g_logged <= kLogMax) {
            sceIoWrite(g_log, line.text, line.n);
            g_logged += line.n;
            wrote++;
        }
    }
    if (wrote) sceIoSyncByFd(g_log, 0);  // a SceShell crash keeps what came before it
}

void logOpen() {
    g_ringLock = sceKernelCreateMutex("VinetQuickControl::Log", 0, 0, NULL);
    sceIoMkdir(SC_LOG_DIR, 0777);
    sceIoRemove(kLogPrevPath);
    sceIoRename(kLogPath, kLogPrevPath);
    g_log = sceIoOpen(kLogPath, SCE_O_WRONLY | SCE_O_CREAT | SCE_O_TRUNC, 0666);
}

// FNV-1a over UTF-16, to tell texts apart.
uint32_t hashText(const uint16_t* s) {
    uint32_t h = 2166136261u;
    for (; s && *s; s++) h = (h ^ *s) * 16777619u;
    return h;
}

bool startsWith(const char* s, const char* prefix) {
    for (; *prefix; s++, prefix++)
        if (*s != *prefix) return false;
    return true;
}

bool same(const char* a, const char* b) {
    for (; *a && *a == *b; a++, b++) {
    }
    return *a == *b;
}

// src, cut to fit, into dst, always ended with 0.
void copyText(char* dst, const char* src, int cap) {
    int n = 0;
    for (; src[n] && n < cap - 1; n++) dst[n] = src[n];
    dst[n] = 0;
}

// ── State ───────────────────────────────────────────────────────────────────
// The Music row's parts, by the id hashes SceShell's quick menu gives them:
// the buttons and lines as ElevenMPV-A's main.h and main.cpp have them, the
// rest as the plugin's log listed the row (build 2022).
const uint32_t kHashRew = 0x9F6A44DA;
const uint32_t kHashPlay = 0x56734CD1;
const uint32_t kHashFf = 0x6CA674D6;
const uint32_t kHashTextTop = 0x66FDAFE3;
const uint32_t kHashTextBottom = 0xF099B450;
// 64x64 planes in the row where the buttons are, listed just before each:
// their icons, by all appearances.
const uint32_t kHashIconRew = 0xD639AB27;
const uint32_t kHashIconPlay = 0xE057A7D0;
const uint32_t kHashIconFf = 0x6FA104CC;
// One more there, at play's place and sized 0x0: the pause icon. SceShell's
// own row shows it in play's stead, by size, while its Music app plays
// (build 2025).
const uint32_t kHashIconPause = 0xB26E4562;
// The row's heading's icon, "Music"'s: a plane at its group's left, 0x0 and
// drawn at its texture's 80x80, as the other rows' icons are.
const uint32_t kHashHeadingIcon = 0xE219E0DE;
const uint32_t kMusicBar=0xDC2C2D38,kMusicHeading=0x90E6251E;
// A third line at the title's place, "There are no songs.", which SceShell
// keeps at an own alpha of 0 (build 2028's timeline, log c1930c5a).
const uint32_t kHashNoSongs = 0x5608C548;
// The song's lines' own alphas as SceShell has them as the quick menu opens,
// before it fades them out with no music of its own: the title's 1, the
// artist and album's 0.8 (log c1930c5a, where they went to 0 by 429 ms).
const float kTopAlpha = 1.0f, kBottomAlpha = 0.8f;

// SceAppMgr's app state, as ElevenMPV-A's plugin asks for it (its build of
// sceAppMgrGetAppState passes 0x03570000).
const uint32_t kAppStateVersion = 0x03570000;
// Its threads' priority, the SDK's SCE_KERNEL_LOWEST_PRIORITY_USER.
const int kThreadPriority = 191;
// A message pipe moves a whole message or none of it with this mode (Vita3K's
// kernel/types.h, SCE_KERNEL_MSG_PIPE_MODE_FULL; waiting is mode 0).
const int kPipeModeFull = 0x00000001;
// How long after the quick menu is seen open the row is taken. ElevenMPV-A's
// plugin waits 100 ms and then looks for the buttons, and its song showed;
// the song this one put on the lines at once did not (build 2022).
const SceUInt64 kTakeAfterUs = 200 * 1000;
// The row is looked at ten times a second while the quick menu is open.
const SceUInt64 kTickUs = 100 * 1000;
// PAF's Plugin keeps the pool its textures come from here (ScePaf-RE's
// plugin.h, surface_pool; private there).
const int kPluginSurfacePool = 0xD4;

// No object here may need constructing as the module loads: it has no C
// runtime to run constructors, so such an object stays all zeros. Build
// 2023's white was, and set the song's lines transparent. CMake fails the
// build if the module has any (.init_array).
paf::math::v4 white() {
    return paf::math::v4(1.0f, 1.0f, 1.0f, 1.0f);
}

paf::ui::Widget* g_impose;               // the quick menu's root
paf::graph::SurfacePool* g_surfacePool;  // power_manage_plugin's, for the cover
SceUID g_toPlugin = -1, g_fromPlugin = -1;
SceUID g_lock = -1;  // everything below, and the widgets

// The row's owner: an app (kOwnerApp), whose index is g_ownerApp; or
// SceShell itself (kOwnerShell) while it plays the queue g_ownerApp handed
// it.
const uint32_t kOwnerApp = 1;
const uint32_t kOwnerShell = 3;
// The serials of the covers SceShell shows as it carries a queue on. An
// app's serials are milliseconds since boot, which never reach this bit.
const uint32_t kShellArt = 0x80000000u;

// From the apps, by the receiving thread, and as SceShell carries a queue
// on, by the music thread:
int g_active;
uint32_t g_owner;
int g_ownerApp = -1;
SceUInt64 g_activatedUs;  // the last SC_CMD_ROW_ACTIVATE
int g_playing = -1;
uint16_t g_title[256], g_artist[256], g_album[256];
uint32_t g_artSerial;  // the cover at g_artPath, 0 for none
char g_artPath[200];   // the file g_artSerial names
int g_releaseDue;      // the row given back, to be left as SceShell had it
// The quick menu, by the watch thread:
int g_open;            // it is open
SceUInt64 g_openedUs;  // when it was seen open
int g_openSerial;      // opens so far; the row's tick sees a new one by it

// The row, by its tick (rowTick), on SceShell's UI thread: found anew each
// tick, so that nothing is kept of a row SceShell has since done away with.
paf::ui::Widget *g_rew, *g_play, *g_ff, *g_textTop, *g_textBottom, *g_noSongs;
paf::ui::Widget *g_iconRew, *g_iconPlay, *g_iconFf, *g_iconPause, *g_headingIcon;
uint32_t g_topHash, g_bottomHash;  // the lines as this plugin set them
int g_tickOpenSerial;              // the open this tick's state is for
SceUInt64 g_lastTickUs;
int g_applied;    // the row is ours this time it is open
int g_mainTicks;  // times SceShell's UI thread has called mainTick
int g_fallback;   // it never has: the watch thread ticks the row itself
// Once a boot: PAF's widget layout is its headers' (checkLayout).
int g_layoutChecked, g_layoutOk;

// What became of the row in an open of the quick menu, logged as it closes
// (noteClosed): the first opens of a boot, and the first after the row
// changes hands, when SceShell kept the song hidden (build 2049).
struct OpenNote {
    int logIt;       // to be logged as it closes
    int foundMs;     // the row's buttons first found, -1 if never
    int takenMs;     // the row taken, -1 if not
    uint32_t owner;  // whose it was taken for
    int ownerApp;
    // What the plugin put back or changed after taking it.
    int buttons, lines, shown, playIcon, cover, lit;
    int firstPutMs;  // the first of those, -1 if none
    int snapped;     // the lines as they were 1 s in, in snap
    char snap[220];
};
OpenNote g_note;
// Opens still to be logged: the first of a boot, and a few more each time the
// row changes hands (notesWanted).
int g_notesLeft = 6;

// Ms the quick menu has been open, at now: a 32-bit division (splitUs has
// why), an open of over an hour reading as 71 minutes.
int msOpen(SceUInt64 now) {
    const SceUInt64 us = now - g_openedUs;
    return us > 0xFFFFFFFFull ? (int)(0xFFFFFFFFu / 1000u) : (int)((uint32_t)us / 1000u);
}

// The row has changed hands: its next opens are logged. Under g_lock.
void notesWanted() {
    if (g_notesLeft < 3) g_notesLeft = 3;
}

void lock() {
    sceKernelLockMutex(g_lock, 1, NULL);
}
void unlock() {
    sceKernelUnlockMutex(g_lock, 1);
}

// Members PAF's headers keep protected: read, and a dimmed icon's alphas
// written, only once the layout has been checked (checkLayout).
struct WidgetPeek : paf::ui::Widget {
    static WidgetPeek* of(paf::ui::Widget* w) {
        return static_cast<WidgetPeek*>(w);
    }
    static const paf::math::v4& scale(paf::ui::Widget* w){return of(w)->m_scale;}
    static uint32_t events(paf::ui::Widget* w){return of(w)->m_event_enable;}
    static void setEvents(paf::ui::Widget* w,uint32_t v){of(w)->m_event_enable=v;}
    static const paf::math::v4& size(paf::ui::Widget* w) {
        return of(w)->m_size;
    }
    // Its meta alpha, and the product with its parents' that it is drawn
    // with, as Widget::SetMetaAlpha_core would set them. That export is not
    // one to count on: ScePaf-RE has it from a prototype's debug data, and a
    // NID missing on the console would keep the whole plugin from loading.
    static void setMetaAlpha(paf::ui::Widget* w, float alpha) {
        paf::ui::Widget* parent = w->GetParent();
        float parentSum = parent ? of(parent)->m_meta_a_sum : 1.0f;
        if (!(parentSum >= 0.0f && parentSum <= 1.0f)) parentSum = 1.0f;
        of(w)->m_meta_alpha = alpha;
        of(w)->m_meta_a_sum = parentSum * alpha;
    }
    // Its own alpha, between its meta alpha's product and its colour (0x1AC):
    // an int ScePaf-RE's headers leave unnamed (m_unk_1AC), a float its older
    // ones call alpha. The row's icons had 0.3 there in build 2026, with all
    // their other alphas at 1.0, and the buttons and their group 1.0.
    // ElevenMPV-A's app dims a page behind another with SetAlpha(0.3f).
    static uint32_t ownAlphaRaw(paf::ui::Widget* w) {
        return (uint32_t)of(w)->m_unk_1AC;
    }
    // As a float, or -1 if it is not one from 0 to 1.
    static float ownAlpha(paf::ui::Widget* w) {
        const uint32_t raw = ownAlphaRaw(w);
        float f;
        sceClibMemcpy(&f, &raw, sizeof(f));
        return f >= 0.0f && f <= 1.0f ? f : -1.0f;
    }
    static void setOwnAlpha(paf::ui::Widget* w, float f) {
        uint32_t raw;
        sceClibMemcpy(&raw, &f, sizeof(raw));
        of(w)->m_unk_1AC = (int32_t)raw;
    }
};
struct ButtonPeek : paf::ui::ButtonBase {
    static int state(paf::ui::ButtonBase* b) {
        return (int)static_cast<ButtonPeek*>(b)->m_btn_state;
    }
};
// What a widget is drawn with (Widget::GetDrawObj, a virtual call): PAF's
// graph::DrawObj has a colour of its own besides the widget's. Its layout
// is the headers' if its size reads as its widget's (drawLayoutOk), as every
// one did in build 2024. Its visible bit read 0 for all of them, the row's
// heading too, so it is not read.
struct DrawPeek : paf::graph::DrawObj {
    static DrawPeek* of(paf::graph::DrawObj* d) {
        return static_cast<DrawPeek*>(d);
    }
    static uint32_t color(paf::graph::DrawObj* d) {
        return of(d)->m_color;
    }
    static void setColor(paf::graph::DrawObj* d, uint32_t color) {
        of(d)->m_color = color;
    }
    static int size(paf::graph::DrawObj* d, int i) {
        return (int)reinterpret_cast<const float*>(&of(d)->m_size)[i];
    }
};

// A vector's x or y, rounded: vitasdk-paf-component's v4 keeps its four floats
// to itself.
int coord(const paf::math::v4& v, int i) {
    return (int)reinterpret_cast<const float*>(&v)[i];
}

// ── Textures ────────────────────────────────────────────────────────────────
// An intrusive_ptr to a texture that the plugin fills itself and never
// destroys: setting it adds no reference and nothing takes one away, so it
// calls neither Surface::AddRef nor Release, imports the plugin does without.
struct TexPtr : paf::intrusive_ptr<paf::graph::Surface> {
    void set(paf::graph::Surface* s) {
        m_ptr = s;
    }
};
union TexRef {
    TexPtr ptr;
    explicit TexRef(paf::graph::Surface* s) : ptr() {
        ptr.set(s);
    }
    ~TexRef() {}
};


// A widget's texture, with the reference GetTexture adds kept for good: the
// plugin's own hold on it, so it outlives any row SceShell makes.
paf::graph::Surface* holdTexture(paf::ui::Widget* w) {
    TexRef ref(NULL);
    w->GetTexture(ref.ptr);
    return ref.ptr.get();
}

// A widget's texture in its first draw object, to compare with: the
// reference GetTexture adds is dropped again without ever freeing the
// texture from this thread, should SceShell have let go of it meanwhile.
paf::graph::Surface* currentTexture(paf::ui::Widget* w) {
    TexRef ref(NULL);
    w->GetTexture(ref.ptr);
    paf::graph::Surface* s = ref.ptr.get();
    if (s) s->UnsafeRelease();
    return s;
}

// Gives a widget a texture; the widget adds a reference of its own.
void giveTexture(paf::ui::Widget* w, paf::graph::Surface* s) {
    TexRef ref(s);
    w->SetTexture(ref.ptr);
}

// ── The row ─────────────────────────────────────────────────────────────────
paf::ui::Widget* find(uint32_t hash) {
    return g_impose->FindChild(paf::IDParam(hash), 0);
}

// The row's widgets, by their ids: on its tick. true when its buttons are
// there; they come a moment after the quick menu.
bool findRow() {
    g_rew = find(kHashRew);
    g_play = find(kHashPlay);
    g_ff = find(kHashFf);
    g_textTop = find(kHashTextTop);
    g_textBottom = find(kHashTextBottom);
    g_noSongs = find(kHashNoSongs);
    g_iconRew = find(kHashIconRew);
    g_iconPlay = find(kHashIconPlay);
    g_iconFf = find(kHashIconFf);
    g_iconPause = find(kHashIconPause);
    g_headingIcon = find(kHashHeadingIcon);
    return g_rew && g_play && g_ff;
}

enum { SC_PRESS_PREVIOUS=VQ_PREVIOUS, SC_PRESS_PLAY_PAUSE=VQ_TOGGLE, SC_PRESS_NEXT=VQ_NEXT };
static uint32_t pressCounts[4],failedPresses;
static SceUID commandPipe=-1;
static uint64_t radioToken;
static uint32_t radioOwner;
void onPress(int32_t type,paf::ui::Handler* self,paf::ui::Event* e,void* data){
    (void)type;(void)self;(void)e;unsigned press=(unsigned)(uintptr_t)data;
    if(press<1||press>3||sceKernelTryLockMutex(g_lock,1)<0)return;
    bool active=g_active&&g_applied&&radioToken&&radioOwner;
    VqCommand cmd={radioToken,(uint64_t)sceKernelGetSystemTimeWide(),radioOwner,press};
    if(active){int r=sceKernelTrySendMsgPipe(commandPipe,&cmd,sizeof(cmd),1,NULL);
        if(r>=0)__atomic_fetch_add(&pressCounts[press],1,__ATOMIC_RELAXED);
        else __atomic_fetch_add(&failedPresses,1,__ATOMIC_RELAXED);}
    unlock();
}
// A button's switched-on bit and state (ButtonBase::ST_BTN_*: 0 normal,
// 1 dimmed), or -1 for both while the layout is not known to be the headers'.
int buttonEnabled(paf::ui::ButtonBase* b) {
    return g_layoutOk ? (int)b->IsEnable() : -1;
}
int buttonState(paf::ui::ButtonBase* b) {
    return g_layoutOk ? ButtonPeek::state(b) : -1;
}

// ── Lighting the buttons and icons ──────────────────────────────────────────
// SceShell draws the row's buttons and their icons faded with no music of its
// own, and opaque and white with its Music app playing (screenshots, build
// 2023), with every colour, alpha, texture and shader the timeline reads alike
// either way (builds 2023 to 2025). Build 2026's byte dumps found the icons'
// own alpha (WidgetPeek::ownAlpha) at 0.3. A button or icon whose own alpha,
// meta alpha or colour is faded has its colour set (SetColor_core) and those
// alphas set to 1; a faded draw object's colour is set to kLitColor. What was
// changed is put back when the row is SceShell's again, where it is still
// the plugin's. Colours have their alpha in the top byte on the console,
// whatever the headers' GetColor says: the quick menu's background reads
// FF282828, the volume slider 4CCCCCCC as it fades in, the song's lines draw
// with D8FFFFFF and CCFFFFFF (build 2026). kLitColor is white with a last
// byte of 0xFE nobody would see: kept apart from a white SceShell sets.
const uint32_t kLitColor = 0xFFFFFFFE;
const int kLitMax = 6;

struct Lit {
    paf::ui::Widget* w;
    paf::graph::DrawObj* d;  // its draw object, if its colour was set
    uint32_t was;            // that colour as SceShell had it
    float alphaWas;          // its own alpha as SceShell had it, -1 if left
};
Lit g_lit[kLitMax];  // what the plugin lit, while it is to be put back
int g_litCount;

// Whether a draw object's layout is the headers' as far as its colour goes:
// its size reads as its widget's, which sits just before it.
bool drawLayoutOk(paf::ui::Widget* w, paf::graph::DrawObj* d) {
    const paf::math::v4& size = WidgetPeek::size(w);
    const int dw = DrawPeek::size(d, 0) - coord(size, 0);
    const int dh = DrawPeek::size(d, 1) - coord(size, 1);
    return dw >= -1 && dw <= 1 && dh >= -1 && dh <= 1 && coord(size, 0) > 0;
}

// A faded white or grey: its three colours alike, not opaque white, not
// nearly transparent, and not the plugin's own.
bool faded(uint32_t c) {
    const uint32_t a = c >> 24, x = (c >> 16) & 0xFF, y = (c >> 8) & 0xFF, z = c & 0xFF;
    return x == y && y == z && a >= 0x10 && c != 0xFFFFFFFF && c != kLitColor;
}

// The record of a widget the plugin lit, made the first time; NULL if full.
Lit* litEntry(paf::ui::Widget* w) {
    for (int i = 0; i < g_litCount; i++)
        if (g_lit[i].w == w) return &g_lit[i];
    if (g_litCount == kLitMax) return NULL;
    Lit& l = g_lit[g_litCount++];
    l.w = w;
    l.d = NULL;
    l.was = 0;
    l.alphaWas = -1.0f;
    return &l;
}

// One button or icon lit; true when it changed anything. A widget hidden by
// its colour or an alpha is left so.
bool light(paf::ui::Widget* w) {
    if (!w || !g_layoutOk) return false;
    const uint32_t color = w->GetColor32();
    const float meta = w->GetMetaAlpha();
    const float own = WidgetPeek::ownAlpha(w);
    if ((color >> 24) < 0x10 || meta < 0.05f || (own >= 0.0f && own < 0.05f)) return false;
    paf::graph::DrawObj* d = w->GetDrawObj(0);
    const uint32_t drawn = d ? DrawPeek::color(d) : 0;
    const bool dimWidget = color != 0xFFFFFFFF || meta < 0.99f;
    const bool dimOwn = own >= 0.0f && own < 0.99f;
    const bool dimDrawn = d && faded(drawn);
    if (!dimWidget && !dimOwn && !dimDrawn) return false;
    if (meta < 0.99f) WidgetPeek::setMetaAlpha(w, 1.0f);
    const paf::math::v4 c = white();
    w->SetColor_core(c);
    // Its own alpha after SetColor_core, should that call set it too.
    if (dimOwn) {
        Lit* l = litEntry(w);
        if (l && l->alphaWas < 0.0f) l->alphaWas = own;
        WidgetPeek::setOwnAlpha(w, 1.0f);
    }
    // A draw object that was faded is set by hand even if SetColor_core lit
    // it: kLitColor marks it as the plugin's, to be put back. One whose
    // layout is not the headers' is left faded.
    if (dimDrawn) {
        Lit* l = drawLayoutOk(w, d) ? litEntry(w) : NULL;
        if (l) {
            if (!l->d) {
                l->d = d;
                l->was = drawn;
            }
            DrawPeek::setColor(d, kLitColor);
        }
    }
    return true;
}

bool lightAll() {
    bool changed = light(g_iconRew);
    changed |= light(g_iconPlay);
    changed |= light(g_iconFf);
    changed |= light(g_rew);
    changed |= light(g_play);
    changed |= light(g_ff);
    return changed;
}

// Puts back the own alphas and draw objects' colours the plugin changed,
// where they are still its: with the row's widgets found this tick
// (findRow). They must be the widgets lit, so a row SceShell made anew is
// left alone.
void unlightAll() {
    if (!g_litCount) return;
    for (int i = 0; i < g_litCount; i++) {
        const Lit& l = g_lit[i];
        paf::ui::Widget* const found[6] = {g_iconRew, g_iconPlay, g_iconFf, g_rew, g_play, g_ff};
        bool same = false;
        for (int j = 0; j < 6 && !same; j++) same = found[j] == l.w;
        if (!same) continue;
        if (l.alphaWas >= 0.0f && WidgetPeek::ownAlpha(l.w) >= 0.99f)
            WidgetPeek::setOwnAlpha(l.w, l.alphaWas);
        if (l.d && l.w->GetDrawObj(0) == l.d && DrawPeek::color(l.d) == kLitColor)
            DrawPeek::setColor(l.d, l.was);
    }
    g_litCount = 0;
}

// ── The play/pause icon ─────────────────────────────────────────────────────
// While the app plays, the play icon is given the pause icon's texture, and
// its own back when paused or when the row is SceShell's again (build 2025).
paf::graph::Surface *g_playTex, *g_pauseTex;  // held for good (holdTexture)
int g_pauseShown;  // the play icon has the pause icon's texture

// Holds the two icons' textures, the first time the row is taken in a boot:
// SceShell's own then, before the plugin has changed either.
paf::graph::Surface* loadArt(uint32_t serial);
void holdPlayTextures() {
    if (g_playTex || !g_iconPlay) return;
    g_playTex = holdTexture(g_iconPlay);
    g_pauseTex = loadArt(1);
    if(g_pauseTex) logLine("STOP_TEXTURE_READY");
    if (!g_pauseTex && g_iconPause) { logLine("STOP_TEXTURE_FALLBACK_PAUSE"); g_pauseTex=holdTexture(g_iconPause); }
}

// The play icon as the app's music is, or as SceShell's own row had it:
// true when it changed it.
bool showPlaying(bool pause) {
    if (!g_iconPlay || !g_playTex || !g_pauseTex) return false;
    paf::graph::Surface* want = pause ? g_pauseTex : g_playTex;
    if (currentTexture(g_iconPlay) == want) return false;
    giveTexture(g_iconPlay, want);
    g_pauseShown = pause;
    return true;
}

// ── The cover ───────────────────────────────────────────────────────────────
// The song's cover, in place of the Music heading's icon while the row is an
// app's. The app writes it as a PNG (SC_ART_FMT, SC_ART_SIZE square) in its
// folder and names it by a serial (SC_CMD_ROW_ART), which g_artPath is set
// from as it comes; SceShell names the ones it shows as it carries a queue
// on (kShellArt) the same way. It is loaded with PAF's own
// decoder (Surface::Load, from a LocalFile), the calls ElevenMPV-A's app
// loads its covers with, into power_manage_plugin's texture pool. The icon
// keeps the only reference to it, so it goes when the icon gets its own back
// or SceShell does away with the row. The icon shows either its own texture,
// which the plugin holds, or the cover the plugin gave it last.
paf::graph::Surface* g_headingTex;  // the heading's own icon, held for good
uint32_t g_artShown;                // the cover given to the icon last, 0 for none
uint32_t g_artFailed;               // a cover that would not load, not tried again
int g_artLogged;

// The heading icon's own texture, held the first time it is seen.
void holdHeadingTexture() {
    if (g_headingTex || !g_headingIcon) return;
    g_headingTex = holdTexture(g_headingIcon);
}

// A cover's file as a texture, with one reference: the caller's.
paf::graph::Surface* loadArt(uint32_t serial) {
    if (!g_surfacePool) return NULL;
    (void)serial;
    char path[sizeof(g_artPath)];
    sceClibSnprintf(path, sizeof(path), "%s", g_artPath);
    int32_t err = 0;
    paf::common::SharedPtr<paf::LocalFile> file =
        paf::LocalFile::Open(path, SCE_O_RDONLY, 0, &err);
    if (err < 0 || !file.get()) {
        if (g_artLogged < 6) {
            g_artLogged++;
            logLine("art: %s would not open: 0x%08X", path, (unsigned)err);
        }
        return NULL;
    }
    // Surface::Load takes a SharedPtr<File>, which PAF's SharedPtr will not
    // make of a SharedPtr<LocalFile>: the same two pointers are passed as
    // one, as ElevenMPV-A's app does, copied into a SharedPtr<File> that is
    // never destroyed, so the file's count is the one `file` holds.
    union AsFile {
        paf::common::SharedPtr<paf::File> ptr;
        AsFile() {}
        ~AsFile() {}
    } asFile;
    static_assert(sizeof(asFile) == sizeof(file), "a SharedPtr is a SharedPtr");
    sceClibMemcpy(&asFile, &file, sizeof(asFile));
    // The texture it returns is built where it is wanted, so that nothing
    // takes its reference away.
    union Loaded {
        paf::intrusive_ptr<paf::graph::Surface> ptr;
        Loaded(paf::graph::SurfacePool* pool, paf::common::SharedPtr<paf::File>& f)
            : ptr(paf::graph::Surface::Load(pool, f, NULL)) {}
        ~Loaded() {}
    } loaded(g_surfacePool, asFile.ptr);
    return loaded.ptr.get();
}

// The heading's own icon on it again, if it has a cover. true when it
// changed it.
// ── Switching the buttons on ────────────────────────────────────────────────
// Each button switched on and put in its normal state: PlaneButton has a
// ChangeButtonState of its own, which may also put the button's normal look
// on it. ElevenMPV-A's way, Enable(false), and Enable(true) alone left them
// dimmed (builds 2019 to 2022).
void switchOn(paf::ui::Widget* w) {
    paf::ui::ButtonBase* b = static_cast<paf::ui::ButtonBase*>(w);
    b->Enable(true);
    b->ChangeButtonState(paf::ui::ButtonBase::ST_BTN_NORMAL);
}

void switchOnAll() {
    switchOn(g_rew);
    switchOn(g_play);
    switchOn(g_ff);
    lightAll();
}

// While the row is ours: a button SceShell has switched off or dimmed again
// since, as its own set-up of the row may do after ours, is switched on
// again. true when it changed anything.
bool watchButtons() {
    if (!g_layoutOk) return false;
    paf::ui::Widget* const buttons[3] = {g_rew, g_play, g_ff};
    bool changed = false;
    for (int i = 0; i < 3; i++) {
        paf::ui::ButtonBase* b = static_cast<paf::ui::ButtonBase*>(buttons[i]);
        // State 1 is dimmed; 2 to 4 are a press under way, left alone.
        if (buttonEnabled(b) == 1 && buttonState(b) != 1) continue;
        switchOn(buttons[i]);
        changed = true;
    }
    return changed;
}

// ── The lines ───────────────────────────────────────────────────────────────
void setTexts() {
    if (!g_textTop || !g_textBottom) return;
    paf::wstring top((const wchar_t*)g_title);
    paf::wstring bottom((const wchar_t*)g_artist);
    if (g_artist[0] && g_album[0]) bottom += L" / ";
    bottom += (const wchar_t*)g_album;
    g_topHash = hashText((const uint16_t*)top.c_str());
    g_bottomHash = hashText((const uint16_t*)bottom.c_str());
    const paf::math::v4 c = white();
    g_textTop->SetString(top);
    g_textTop->SetColor_core(c);
    g_textBottom->SetString(bottom);
    g_textBottom->SetColor_core(c);
}

// While the row is ours: the lines as the song is, should SceShell have put
// other text or another colour on them, or the app sent another song. true
// when it changed anything.
bool keepTexts() {
    if (!g_textTop || !g_textBottom || !g_layoutOk) return false;
    paf::wstring top, bottom;
    g_textTop->GetString(top);
    g_textBottom->GetString(bottom);
    const uint32_t topColor = g_textTop->GetColor32(), bottomColor = g_textBottom->GetColor32();
    // What the lines should hold, the song as it now is.
    paf::wstring wantTop((const wchar_t*)g_title);
    paf::wstring wantBottom((const wchar_t*)g_artist);
    if (g_artist[0] && g_album[0]) wantBottom += L" / ";
    wantBottom += (const wchar_t*)g_album;
    const bool newSong = hashText((const uint16_t*)wantTop.c_str()) != g_topHash ||
                         hashText((const uint16_t*)wantBottom.c_str()) != g_bottomHash;
    if (!newSong && hashText((const uint16_t*)top.c_str()) == g_topHash &&
        hashText((const uint16_t*)bottom.c_str()) == g_bottomHash && topColor == 0xFFFFFFFF &&
        bottomColor == 0xFFFFFFFF)
        return false;
    setTexts();
    return true;
}

// A widget's own alpha set to want, should it be another; one that does not
// read as a float from 0 to 1 is left alone. true when it changed it.
bool setOwnAlphaIf(paf::ui::Widget* w, float want) {
    if (!w) return false;
    const float a = WidgetPeek::ownAlpha(w);
    if (a < 0.0f || (a > want - 0.01f && a < want + 0.01f)) return false;
    WidgetPeek::setOwnAlpha(w, want);
    return true;
}

// SceShell's own alpha for "There are no songs." from before showLines hid
// it, to put back with the row; below 0 when there is nothing to put back.
// It stayed hidden once the row was SceShell's again in log 48ccef45.
float g_noSongsOwnAlpha = -1.0f;

// While the row is ours: the song's lines shown, and "There are no songs."
// hidden, by their own alphas. SceShell fades the lines out as the quick menu
// opens when it sees no music of its own, which it did on the first open
// after VitaPlex began to play: the song showed only from the second (build
// 2049). true when it changed anything.
bool showLines() {
    if (!g_layoutOk) return false;
    bool changed = setOwnAlphaIf(g_textTop, kTopAlpha);
    changed |= setOwnAlphaIf(g_textBottom, g_artist[0]?kBottomAlpha:0.0f);
    if (g_noSongs && g_noSongsOwnAlpha < 0.0f) {
        const float a = WidgetPeek::ownAlpha(g_noSongs);
        if (a > 0.01f && a <= 1.0f) g_noSongsOwnAlpha = a;  // what is changed below
    }
    changed |= setOwnAlphaIf(g_noSongs, 0.0f);
    return changed;
}

// "There are no songs." as SceShell had it before showLines hid it.
void putNoSongsBack() {
    if (g_noSongsOwnAlpha < 0.0f) return;
    if (g_noSongs && g_layoutOk) WidgetPeek::setOwnAlpha(g_noSongs, g_noSongsOwnAlpha);
    g_noSongsOwnAlpha = -1.0f;
}

// A line as it is, for the open's note: whose text it holds, its own alpha,
// and its draw object's colour.
int noteLine(char* out, int cap, const char* name, paf::ui::Widget* w, uint32_t ours) {
    if (!w) return sceClibSnprintf(out, cap, "%s none", name);
    paf::wstring s;
    w->GetString(s);
    const uint16_t* text = (const uint16_t*)s.c_str();
    const char* whose = !text || !text[0] ? "empty" : hashText(text) == ours ? "ours" : "other";
    const float a = g_layoutOk ? WidgetPeek::ownAlpha(w) : -1.0f;
    paf::graph::DrawObj* d = w->GetDrawObj(0);
    return sceClibSnprintf(out, cap, "%s %s, alpha %d%%, drawn %08X", name, whose,
                           a < 0.0f ? -1 : (int)(a * 100.0f + 0.5f),
                           d ? (unsigned)DrawPeek::color(d) : 0u);
}

// The lines and buttons as they are 1 s into the open, into the note.
void noteLines() {
    const int cap = (int)sizeof(g_note.snap);
    int n = 0;
    // Each part where the last ended, the length kept within the buffer: a
    // part cut short returns the length it would have had.
    auto clamp = [&](int wrote) { n = wrote < 0 ? n : n + wrote < cap - 1 ? n + wrote : cap - 1; };
    clamp(noteLine(g_note.snap, cap, "title", g_textTop, g_topHash));
    clamp(noteLine(g_note.snap + n, cap - n, "; artist", g_textBottom, g_bottomHash));
    clamp(noteLine(g_note.snap + n, cap - n, "; no-songs", g_noSongs, 0));
    if (g_layoutOk && g_rew && g_play && g_ff)
        clamp(sceClibSnprintf(g_note.snap + n, cap - n, "; buttons on %d%d%d",
                              buttonEnabled(static_cast<paf::ui::ButtonBase*>(g_rew)),
                              buttonEnabled(static_cast<paf::ui::ButtonBase*>(g_play)),
                              buttonEnabled(static_cast<paf::ui::ButtonBase*>(g_ff))));
    g_note.snapped = 1;
}

// Once a boot: whether PAF's widget layout is the one its headers have, as
// far as the members read here go. The play button must report the id it
// was found by, and be among its parent's children.
void checkLayout(paf::ui::Widget* play) {
    g_layoutChecked = 1;
    const uint32_t id = play->GetName().GetIDHash();
    paf::ui::Widget* parent = id == kHashPlay ? play->GetParent() : NULL;
    const int siblings = parent ? parent->GetChildrenNum() : -1;
    int found = 0;
    if (siblings > 0 && siblings <= 64)
        for (int i = 0; i < siblings && !found; i++) found = parent->GetChild(i) == play;
    g_layoutOk = found;
    if (!found)
        logLine("row: the play button reports id 0x%08X and its parent %p has %d children: "
                "the widget layout is not the headers', so nothing is read from it",
                (unsigned)id, (void*)parent, siblings);
}

// Hide only the three known components of the Music row, never global volume.
// IDs from the impose_plugin Music template 0x8B23313D, verified in
// rodingley/startscreenmusic_vita. Save concrete widget scale and event mask.
struct HiddenWidget {paf::ui::Widget* ptr;uint32_t hash,events;float scale[4];};
HiddenWidget hidden[3];
static bool inMusicRow(paf::ui::Widget* w){
    if(!w||!g_play||!g_layoutOk)return false;
    // A verified row part must share the same parent or grandparent as Play.
    paf::ui::Widget* a=g_play->GetParent();paf::ui::Widget* b=w->GetParent();
    if(!a||!b)return false;
    return a==b || a->GetParent()==b || b->GetParent()==a || (a->GetParent()&&a->GetParent()==b->GetParent());
}
static void scaleWidget(paf::ui::Widget* w,const float* a){const paf::math::v4 v(a[0],a[1],a[2],a[3]);vqSetScale(w,v,NULL,0x10005,0,0.0f,NULL,NULL);}
static const uint32_t musicInputMask=0xFE0; // key, pointer, touch, gesture, analog, focus
static void hideMusicExtras(){
    const uint32_t ids[3]={kMusicBar,kMusicHeading,kHashHeadingIcon};
    for(int i=0;i<3;i++){
        paf::ui::Widget* w=find(ids[i]); if(!w||w->GetName().GetIDHash()!=ids[i]||!inMusicRow(w))continue;
        HiddenWidget& h=hidden[i];const float* a=(const float*)&WidgetPeek::scale(w);
        if(h.ptr!=w){h.ptr=w;h.hash=ids[i];h.events=WidgetPeek::events(w);sceClibMemcpy(h.scale,a,sizeof(h.scale));logLine("MUSIC_HIDE %08X",ids[i]);}
        if(a[0]!=0.0f||a[1]!=0.0f){const float zero[4]={0,0,1,0};scaleWidget(w,zero);}
        if(i==0)WidgetPeek::setEvents(w,WidgetPeek::events(w)&~musicInputMask); // preserve non-input lifecycle events
    }
}
static void restoreMusicExtras(){
    for(int i=0;i<3;i++){
        HiddenWidget& h=hidden[i]; if(!h.ptr)continue;
        paf::ui::Widget* w=find(h.hash);
        if(w==h.ptr&&inMusicRow(w)){
            const float* a=(const float*)&WidgetPeek::scale(w);
            if(a[0]==0.0f&&a[1]==0.0f)scaleWidget(w,h.scale);
            if(i==0)WidgetPeek::setEvents(w,WidgetPeek::events(w)|(h.events&musicInputMask));
            logLine("MUSIC_RESTORE %08X",h.hash);
        }
        h.ptr=NULL;
    }
}
// ── Taking, keeping and giving back the row ─────────────────────────────────
// Takes the row, the quick menu having been open kTakeAfterUs. Another of
// SceShell's overlays, such as the LiveArea's, reads as the quick menu open
// too, with no row's buttons to be found. true when taken.
bool takeRow(SceUInt64 now, bool found) {
    if (!found) return false;
    if (!g_layoutChecked) checkLayout(g_play);
    if (!g_layoutOk) return false;
    hideMusicExtras();
    switchOnAll();
    holdPlayTextures();
    showPlaying(g_playing == 1);
    g_rew->SetEventCallback(paf::ui::ButtonBase::CB_BTN_DECIDE, onPress,
                            (void*)(uintptr_t)SC_PRESS_PREVIOUS);
    g_play->SetEventCallback(paf::ui::ButtonBase::CB_BTN_DECIDE, onPress,
                             (void*)(uintptr_t)SC_PRESS_PLAY_PAUSE);
    g_ff->SetEventCallback(paf::ui::ButtonBase::CB_BTN_DECIDE, onPress,
                           (void*)(uintptr_t)SC_PRESS_NEXT);
    setTexts();
    showLines();
    g_applied = 1;
    logLine("ROW_TAKEN");
    g_note.takenMs = msOpen(now);
    g_note.owner = g_owner;
    g_note.ownerApp = g_ownerApp;
    return true;
}

// While the row is ours and the quick menu open, ten times a second: puts
// back what SceShell has changed since, and shows what the app has sent
// since, each noted for the open's log.
void keepRow(SceUInt64 now) {
    hideMusicExtras();
    const int buttons = watchButtons(), lines = keepTexts(), shown = showLines(),
              playIcon = showPlaying(g_playing == 1), cover = 0, lit = lightAll();
    g_note.buttons += buttons;
    g_note.lines += lines;
    g_note.shown += shown;
    g_note.playIcon += playIcon;
    g_note.cover += cover;
    g_note.lit += lit;
    if (g_note.firstPutMs < 0 && (buttons || lines || shown || playIcon || cover || lit))
        g_note.firstPutMs = msOpen(now);
}

// The row given back with the quick menu open: it is left as SceShell's own
// set-up had it with no music of its own (build 2023's log): the lines empty,
// the buttons off and faded, play showing ▶ and the heading its own icon.
void releaseRow() {
    restoreMusicExtras();
    unlightAll();
    if (g_pauseShown) showPlaying(false);
    putNoSongsBack();
    const paf::wstring empty;
    if (g_textTop) g_textTop->SetString(empty);
    if (g_textBottom) g_textBottom->SetString(empty);
    paf::ui::Widget* const buttons[3] = {g_rew, g_play, g_ff};
    for (int i = 0; i < 3; i++) static_cast<paf::ui::ButtonBase*>(buttons[i])->Enable(false);
    g_applied = 0;
    logLine("ROW_RELEASED");
}

// The row SceShell's, with something of the plugin's left on it since it was
// last ours. true when it changed anything.
bool restoreRow() {
    restoreMusicExtras();
    if (!g_litCount && !g_pauseShown && g_noSongsOwnAlpha < 0.0f) return false;
    putNoSongsBack();
    unlightAll();
    // Its play icon is put back only with the button off: with it on,
    // SceShell's own music is in the row, and ⏸ may be SceShell's.
    if (g_pauseShown && !static_cast<paf::ui::ButtonBase*>(g_play)->IsEnable()) showPlaying(false);
    g_pauseShown = 0;
    return true;
}

// ── The row's tick ──────────────────────────────────────────────────────────
// Each time round SceShell's UI loop (mainTick), under g_lock; the row itself
// is looked at ten times a second while the quick menu is open.
void rowTick(SceUInt64 now) {
    if (g_openSerial != g_tickOpenSerial) {
        // Opened since the last tick: what was kept of the last open goes.
        g_tickOpenSerial = g_openSerial;
        g_applied = 0;
        g_lastTickUs = 0;
    }
    if (!g_open) {
        g_applied = 0;
        return;
    }
    if (now - g_lastTickUs < kTickUs) return;
    g_lastTickUs = now;
    const bool found = findRow();
    if (!found) g_applied = 0;  // a row SceShell has done away with is not ours
    if (found && g_note.foundMs < 0) g_note.foundMs = msOpen(now);
    if (g_releaseDue) {
        g_releaseDue = 0;
        if (g_applied) releaseRow();
    }
    if (g_active && !g_applied && now - g_openedUs >= kTakeAfterUs)
        takeRow(now, found);
    else if (g_active && g_applied)
        keepRow(now);
    else if (!g_active && found)
        restoreRow();
    if (g_note.logIt && !g_note.snapped && found && now - g_openedUs >= 1000000u) noteLines();
}

// PAF's main thread call list's: SceShell's UI thread, each time round its
// loop. It never waits for the plugin's lock, so SceShell is never held up.
void mainTick(void* data) {
    (void)data;
    __atomic_fetch_add(&g_mainTicks,1,__ATOMIC_RELAXED);
    if (g_fallback) return;
    if (sceKernelTryLockMutex(g_lock, 1) < 0) return;
    rowTick(sceKernelGetSystemTimeWide());
    unlock();
}


// Read the compatible 272-byte prefix and the optional 0.6.21 display tail. No request mailbox access.
struct StatusPrefix { uint64_t token, updated; uint32_t magic,state,blocks,owner,resident,network; };
static_assert(sizeof(StatusPrefix)==40,"status layout");
static int readStatus(StatusPrefix* out,VqDisplay* display,SceUInt64 now) {
    SceUID f=sceIoOpen("ux0:data/VINETRADIO/bg043-status.bin", SCE_O_RDONLY,0);
    if (f<0) return 1;
    uint8_t bytes[VQ_STATUS_SIZE]; int n=sceIoRead(f,bytes,sizeof(bytes)); sceIoClose(f);
    if(n!=(int)VQ_STATUS_PREFIX_SIZE&&n!=(int)VQ_STATUS_SIZE)return 2;
    if(n==(int)VQ_STATUS_SIZE){
        sceClibMemcpy(display,bytes+VQ_STATUS_PREFIX_SIZE,sizeof(*display));
        if(display->magic!=VQ_DISPLAY_MAGIC){sceClibMemset(display,0,sizeof(*display));}
        display->station[VQ_NAME_CAP-1]=0;
    }
    uint32_t caps=0;sceClibMemcpy(&caps,bytes+VQ_STATUS_CAP_OFFSET,4);if(!(caps&0x80000000u))return 5;
    sceClibMemcpy(out,bytes,sizeof(*out));
    if(out->magic!=0x564e423f || !out->token || !out->owner || out->resident!=1 || out->state>6 ||
       out->updated>now || now-out->updated>3000000ULL) return 3;
    SceUID owner=-1;
    int rc=sceAppMgrGetIdByName(&owner,"VINET0004");
    if(rc!=0 || (uint32_t)owner!=out->owner)return 4;
    return 0;
}
static SceUID marker=-1;
int watch(SceSize, void*) {
    bool oldOpen=false, oldActive=false;
    int oldState=-1, oldReason=-1;
    SceUInt64 nextStatus=0, started=sceKernelGetSystemTimeWide();
    for(;;) {
        SceAppMgrAppState st; sceClibMemset(&st,0,sizeof(st));
        int rc=_sceAppMgrGetAppState(&st,sizeof(st),kAppStateVersion);
        bool open=rc>=0 && st.isSystemUiOverlaid!=0;
        SceUInt64 now=sceKernelGetSystemTimeWide();
        StatusPrefix status={}; VqDisplay display={}; bool fresh=false, check=now>=nextStatus;
        if(check){nextStatus=now+500000;int reason=readStatus(&status,&display,now);fresh=reason==0;if(reason!=oldReason){oldReason=reason;logLine("RADIO_STATUS_CHECK %d",reason);}}
        lock();
        if(check){
            bool active=fresh;
            if(active!=oldActive){logLine("RADIO_SESSION_FRESH %d",active);oldActive=active; if(!active)g_releaseDue=1;}
            __atomic_store_n(&g_active,(int)active,__ATOMIC_RELEASE);
            if(active){radioToken=status.token;radioOwner=status.owner;g_playing=status.state==1 || status.state==2 || status.state==3 || status.state==5 || status.state==6;
                vq_make_line(g_artist,display.station,status.state,display.language);
                if(oldState!=(int)status.state){oldState=status.state;logLine("RADIO_STATE %d",oldState);}
            }else g_artist[0]=0;
        }
        if(open&&!oldOpen){g_openedUs=now;g_openSerial++;sceClibMemset(&g_note,0,sizeof(g_note));g_note.foundMs=g_note.takenMs=g_note.firstPutMs=-1;g_note.logIt=1;logLine("MENU_OPEN");}
        if(!open&&oldOpen){logLine("MENU_CLOSE found_ms=%d taken_ms=%d layout=%d",g_note.foundMs,g_note.takenMs,g_layoutOk);}
        g_open=open;oldOpen=open;
        unlock();
        if(started && now-started>3000000ULL){logLine("UI_TICKS %d",__atomic_load_n(&g_mainTicks,__ATOMIC_RELAXED));started=0;}
        for(unsigned i=1;i<=3;i++){
            unsigned n=__atomic_exchange_n(&pressCounts[i],0,__ATOMIC_RELAXED);
            if(n)logLine("QUICK_SENT %s count=%u",i==1?"PREVIOUS":i==2?"PLAY_STOP":"NEXT",n);
        }
        unsigned missed=__atomic_exchange_n(&failedPresses,0,__ATOMIC_RELAXED);if(missed)logLine("QUICK_SEND_FAIL %u",missed);
        logDrain();sceKernelDelayThread(100000);
    }
}
} // namespace
extern "C" int module_start(SceSize args,const void* argp){
    (void)args;(void)argp; logOpen();logLine("VI-NET RADIO QUICK CONTROL 0.3; commands and station/status");
    paf::Plugin* power=paf::Plugin::Find("power_manage_plugin");
    void* iface=power?power->GetInterface(1):NULL;
    typedef paf::ui::Widget* (*GetRoot)();
    GetRoot root=iface?*(GetRoot*)((char*)iface+0x54):NULL;
    g_impose=root?root():NULL;
    if(!g_impose){logLine("NO_QUICK_MENU_ROOT");logDrain();if(g_log>=0)sceIoClose(g_log);return SCE_KERNEL_START_NO_RESIDENT;}
    g_surfacePool=*(paf::graph::SurfacePool* const*)((const char*)power+kPluginSurfacePool);
    sceClibSnprintf(g_artPath,sizeof(g_artPath),"ux0:data/VINETQUICK/stop.png");
    const wchar_t* title=L"VI-NET RADIO";
    sceClibMemcpy(g_title,title,13*sizeof(wchar_t));
    g_lock=sceKernelCreateMutex("VinetQuickControl::Lock",0,0,NULL);
    marker=commandPipe=sceKernelCreateMsgPipe(VQ_PIPE,0x40,0x81,sizeof(VqCommand)*8,NULL);
    if(g_lock<0 || marker<0){logLine("INIT_FAILED %08x %08x",g_lock,marker);logDrain();return SCE_KERNEL_START_NO_RESIDENT;}
    SceUID th=sceKernelCreateThread("VinetQuickControl::Watch",watch,kThreadPriority,0x4000,0,0,NULL);
    if(th<0 || sceKernelStartThread(th,0,NULL)<0){sceKernelDeleteMsgPipe(marker);logLine("THREAD_FAILED");logDrain();return SCE_KERNEL_START_NO_RESIDENT;}
    paf::common::MainThreadCallList::Register(mainTick,NULL);
    logLine("READY");return SCE_KERNEL_START_SUCCESS;
}
extern "C" int module_stop(SceSize args,const void* argp){(void)args;(void)argp;return SCE_KERNEL_STOP_CANCEL;}
