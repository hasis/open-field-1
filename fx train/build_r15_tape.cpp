// Made for OS 1.7.3; every address the code uses is 1.7.3's.
// Step R15, the pack `fx train` 19: a train on each tape track, on the train's own page.
//
// What it is. Each tape track (1 to 4, and 5 to 8 with the pack 8 tracks) carries four wagons, each one of the unit's
// own effects that has run on a track (delay, fazer, grid, mother, phone, punch) or none. No wagon is a slot of the
// firmware's: a track has no effect of its own, so there is no lamp. The trains are the tape's value `tape_train`
// (level 7, the tape's own file), in the form the packs `tape train` 11 to 13 and `snowtrain` 10 to 22 kept them, so
// the tapes they saved keep their trains: [1, track 1, ..., track 8], a track null or [order, wagon 1, ..., wagon 4],
// a wagon null or [name, on, its first four values]. One ceiling for every coupled wagon of every track together,
// 200,000 cycles a block, apart from the synth's and the drum's trains.
//
// The keys, on the mixer (mode 3):
//   shift + the Nth knob's click: track N's train (with the mixer key held, 8 tracks' page of tracks 5 to 8: track
//     N + 4), on fx train's own train page (op1f_train_document), dressed by the page unit from op1f_tape_view;
//   on the train, the train page's grammar: turn picks (shown at once, built when the knob rests REST_MS; an effect
//     that would go over the ceiling is passed over, FULL when none further fits), shift + turn moves the wagon,
//     a click opens its values page, a hold (HOLD_MS, a clean press) couples or uncouples it (coupling again over the
//     ceiling: FULL), shift + click random values (the unit's own random value), shift + hold its start values;
//   T1 to T4: track 1 to 4's train in the half shown (1-4 or 5-8); the key of the track shown, its partner in the
//     other half (T1 on track 1: track 5, again: track 1);
//   the mixer key: from the values page back to the train, from the train out.
//   Opened with keys held (TAPE and the mixer key, for tracks 5 to 8), letting go of them may change the mode (the
//     pack markers hands TAPE its press then), and the base closes every page at a mode change: a track's train
//     closed by a mode change into the tape or the mixer mode before any of its keys was touched shows again, once,
//     in the new mode (reshow; snowtrain 22 found it on a unit).
//   The values page: the base's blank page, painted by the page unit (op1f_train_values_paint): the effect's name,
//   each value as a per cent of its knob's row, `off`; the knobs turn them (a 64th of the row a step), a click or the
//   mixer key goes back, shift + click random values.
//
// The sound. At the call of the tape mixer the firmware has just resampled the four tracks of the block: each
// track's 64 stereo samples stand in its own output buffer (STOCK_TRACK_OUTPUT(0), track t's 128 words, left then
// right), and the tape's two sums hold their sum. Each train runs on its track's buffer in place, in its wagons'
// order, and what it changed (wet - dry) is added to the sums. Without 8 tracks that call is ours (a mark: only while
// 8 tracks is away); with 8 tracks it calls op1f_tapetrain_block, and op1f_tapetrain_ext_block for tracks 5 to 8 with
// their shares of the sums (both weak in 8 tracks: 8 tracks 11 calls neither, so its tracks play dry, and the trains
// are then not offered at all). The effects are the unit's own objects, built in the working memory (the card's
// memory ask); the delay's and mother's state lives in a region of heap 0 of their own, swapped in around the call as
// the chain unit does for its wagons (run_live). Nothing is divided, nothing is logged on the audio thread.
//
// Threads: the input function's part (op1f_tape_input) on the key thread, the frame's (op1f_tape_frame, the view, the
// values) on the display thread, the blocks on the audio thread; what they share is single words.

#include "build_r6e_card.h"
#include "build_h_chain.h"
#ifdef OP1F_HOST
#include "mock_tape_r15.h"                                  // the PC's stand-ins for the firmware (tests/test_fx_train_tape.py)
#endif

typedef unsigned int u32;
typedef unsigned char u8;
typedef int i32;

typedef void (*CtorFn)(void* storage);
typedef void (*InitFn)(void* self, int index);
typedef void (*ProcessFn)(void* self, int* left, int* right, void* ctx);
typedef void (*RegionCtorFn)(void* region);

#ifndef OP1F_HOST
typedef void (*TapeMixerFn)(int speed, void* state);         // 0x8f01f4e0: the tape mixer, the driver's call we stand in
typedef int* (*TrackOutputFn)(int track);                    // 0x8f01e3ec: the tracks' output buffers (0: track 1's, the others behind it)
typedef void* (*HeapMallocFn)(int heap_index, u32 size);     // 0x8fcc5a68 (the chain unit's)
typedef int (*RandomParamFn)(int type, int index, int bias); // 0x8d51233c (the chain unit's)
#define STOCK_TAPE_MIXER ((TapeMixerFn)0x8f01f4e0u)
#define STOCK_TRACK_OUTPUT ((TrackOutputFn)0x8f01e3ecu)
#define STOCK_HEAP_MALLOC ((HeapMallocFn)0x8fcc5a68u)
#define STOCK_RANDOM_PARAM ((RandomParamFn)0x8d51233cu)
#define SUM_LEFT ((int*)0x119027a0u)                         // the tape's two sums, 64 words each
#define SUM_RIGHT ((int*)0x119028a0u)
#define DELAY_ENTRY ((volatile u32*)0x84ad0700u)             // the pointer table the delay reads inside process (the chain unit's DELAY_TABLE)
#define FX_ROWS ((const short*)0x840afe60u)                  // a type's knob rows: lowest, highest, step; 24 halves a type (the chain unit's FX_DESCRIPTORS)
#define FX_NAME(type) (*(const char* const*)(0x8490e288u + 8u * (u32)(type)))   // the firmware's names of its effects
#define FX_VALUE_NAME(type, i) (((const char* const*)0x840af848u)[4 * (type) + (i)])   // the names of a type's four values, as the LFO pages show them
static const u32 MOTHER_REGION_CTOR = 0x8d507338u;           // the chain unit's
static u32 cycles() { u32 c; asm volatile("%0 = CYCLES;" : "=d"(c)); return c; }
static void construct(void* storage, int type);
#endif

extern "C" const Op1fCard op1f_card_fx_train OP1F_NAMED("op1f_card_fx_train");
#define CARD (&op1f_card_fx_train)
extern "C" volatile u32 op1f_mother_base OP1F_NAMED("op1f_mother_base");   // the chain unit's word the mother's stubs read
extern "C" void* op1f_train_document() OP1F_NAMED("op1f_train_document");   // the page unit's train page, or 0 until made
// 8 tracks' (build_b_mix.cpp in our 8 tracks 13): not 0 while the mixer key is held; its address says whether that
// 8 tracks is there (it calls op1f_tapetrain_block). op1f_gui_selected_track: any 8 tracks offers it.
extern "C" volatile unsigned char op1f_mixer_page OP1F_NAMED("op1f_mixer_page") __attribute__((weak));
extern "C" volatile unsigned char op1f_gui_selected_track OP1F_NAMED("op1f_gui_selected_track") __attribute__((weak));

enum { TRACKS = 8, STOCK_TRACKS = 4, WAGONS = 4, PARAMS = 8, TYPES = 11, NONE = -1, NO_PICK = -2 };
enum { CEILING = 200000, KEPT_VERSION = 1, KEPT_PARAMS = 4, TEXT_BYTES = 1600 };
enum { ASK_TAPE = 3 };                                       // recipe.json's asks: 0 places, 1 keeps, 2 the layer, 3 the tracks' working memory
enum { MODE_TAPE = 2, MODE_MIXER = 3, KEY_MIXER = 5, KEY_T1 = 6, KEY_T4 = 9, KEY_CLICK0 = 54, KEY_PRESS0 = 61 };
enum { REST_MS = 150, HOLD_MS = 400, CLEAN_MS = 120, FLASH_MS = 1000, KEEP_MS = 500, CARRY_MS = 600, GONE_FRAMES = 3 };
enum { VIEW_CLOSED = 0, VIEW_TRAIN = 1, VIEW_VALUES = 2, BUILD_LINES = 40 };
enum { BLOCK = 64, TRACK_WORDS = 128, OBJECT_BYTES = 512, REGION_BYTES = 512 * 1024, REGION_MOST = 16, REGION_ALIGN = 32 };
enum { TYPE_DELAY = 0, TYPE_MOTHER = 5, STATE_NONE = 0, STATE_DELAY = 1, STATE_MOTHER = 2, RUN_PEAK = 1 << 18 };

// The effects a track offers, the chain unit's numbers for them (H1a's cycles, the factory's start values, the
// constructors, the bytes of a region the type writes); 0 cycles: not offered.
static const u32 COST[TYPES] = { 22400, 53000, 83100, 47400, 0, 44300, 0, 0, 0, 0, 16800 };
static const u32 CTOR[TYPES] = { 0x8d5061fcu, 0x8d508984u, 0x8d50f8f0u, 0x8d511ac8u, 0, 0x11a071bau, 0, 0, 0, 0, 0x8d510616u };
static const u32 REGION_USED[TYPES] = { 176400, 0, 0, 0, 0, 0x42318, 0, 0, 0, 0, 0 };
static const short DEFAULTS[TYPES][PARAMS] = {
    { 8000, 8000, 8000, 8000, 0, 0, 0, 0 }, { 8000, 8000, 18000, 18000, 8000, 8000, 8000, 8000 }, { 6000, 15000, 20000, 28000, 8000, 8000, 8000, 8000 },
    { 8000, 8000, 8000, 16000, 8000, 8000, 8000, 8000 }, { 0 }, { 17000, 0, 17000, 17000, 0, 0, 0, 0 }, { 0 }, { 0 }, { 0 }, { 0 },
    { 7802, 20560, 9322, 21695, 0, 0, 0, 0 } };
#ifndef OP1F_HOST
static void construct(void* storage, int type) { ((CtorFn)CTOR[type])(storage); }
#endif
static const signed char WALK[7] = { NONE, 0, 10, 1, 5, 3, 2 };   // the knob's walk: none, then by name (delay, fazer, grid, mother, phone, punch)
static const u32 ORDER_PLAIN = 0x03020100u;
static const char KEY[] = "tape_train";
static const char LOG_FILE[] = "op1f/train_tape.cpp";       // the log shows "train_tape"

// ---------------------------------------------------------------- the trains (the key thread and the display thread write; the audio thread reads)

struct TapeWagon { volatile i32 type; volatile i32 coupled; volatile u32 params[PARAMS]; };   // a value in a word's high half, as the effects read it
static TapeWagon wagons[TRACKS][WAGONS];
static volatile u32 order_word[TRACKS];
static volatile u32 changes;                                 // every change of a train (the tape's value is set behind it)
static int tracks = STOCK_TRACKS;                            // 8 with 8 tracks

static int offered(int type) { return type >= 0 && type < TYPES && COST[type] != 0; }
static int knob_at(int t, int p) { return (int)((order_word[t] >> (8 * p)) & 3u); }
static int position_of(int t, int k) { for (int p = 0; p < WAGONS; ++p) if (knob_at(t, p) == k) return p; return k; }

// The declared cycles of every coupled wagon of the tracks there are; the wagon (except_t, except_k) counted
// coupled with `with_type`.
static u32 cost(int except_t, int except_k, int with_type) {
    u32 sum = 0;
    for (int t = 0; t < tracks; ++t)
        for (int k = 0; k < WAGONS; ++k) {
            int mine = t == except_t && k == except_k, type = mine ? with_type : wagons[t][k].type;
            if (offered(type) && (mine || wagons[t][k].coupled)) sum += COST[type];
        }
    return sum;
}

static const short* row_of(int type, int i) { return FX_ROWS + 24 * type + 3 * i; }
static int held(int type, int i, int v) {                   // a value held to its knob's row (a row with no span holds nothing)
    const short* r = row_of(type, i);
    if (i >= 4 || r[1] <= r[0]) return v;
    return v < r[0] ? r[0] : (v > r[1] ? r[1] : v);
}
static int per_cent(int type, int i, u32 word) {            // the value's place in its row, 0 to 100, no division
    const short* r = row_of(type, i);
    int span = r[1] - r[0], at = ((int)word >> 16) - r[0];
    if (span <= 0 || at <= 0) return 0;
    if (at >= span) return 100;
    int p = 0;
    for (int acc = at * 100; acc >= span; acc -= span) ++p;
    return p;
}

static void set_defaults(int t, int k, int type) { for (int i = 0; i < PARAMS; ++i) wagons[t][k].params[i] = type < 0 ? 0u : (u32)DEFAULTS[type][i] << 16; }
static void set_type(int t, int k, int type) { wagons[t][k].type = type; wagons[t][k].coupled = 1; set_defaults(t, k, type); }
static void set_random(int t, int k) {
    int type = wagons[t][k].type;
    if (!offered(type)) return;
    for (int i = 0; i < PARAMS; ++i) wagons[t][k].params[i] = (u32)(i < 4 ? (int)(short)STOCK_RANDOM_PARAM(type, i, 0) : DEFAULTS[type][i]) << 16;
}
static void clear_all() { for (int t = 0; t < TRACKS; ++t) { order_word[t] = ORDER_PLAIN; for (int k = 0; k < WAGONS; ++k) set_type(t, k, NONE); } }
static int move(int t, int k, int by) {                      // one place left or right; 0 at an end
    int p = position_of(t, k), q = p + (by > 0 ? 1 : -1);
    if (q < 0 || q >= WAGONS) return 0;
    u32 w = order_word[t], a = (w >> (8 * p)) & 0xffu, b = (w >> (8 * q)) & 0xffu;
    w &= ~((0xffu << (8 * p)) | (0xffu << (8 * q)));
    order_word[t] = w | (a << (8 * q)) | (b << (8 * p));
    return 1;
}

// One detent of the knob from `from`: the next effect that keeps every track under the ceiling. The type, or NO_PICK
// at an end; *full when one or more were passed over the ceiling.
static int walk(int t, int k, int from, int dir, int* full) {
    int at = 0;
    for (int i = 0; i < 7; ++i) if (WALK[i] == from) at = i;
    *full = 0;
    for (int i = at + dir; i >= 0 && i < 7; i += dir) {
        int type = WALK[i];
        if (type == NONE || cost(t, k, type) <= (u32)CEILING) return type;
        *full = 1;
    }
    return NO_PICK;
}

// T1 to T4 on a track's train (key n, 0 to 3): track n of the half shown; the shown track's own key, its partner in
// the other half; with four tracks only, the track n.
static int track_key(int cur, int n, int count) {
    int half = cur >= STOCK_TRACKS ? STOCK_TRACKS : 0;
    if (cur != half + n) return half + n;
    return count > STOCK_TRACKS ? (cur + STOCK_TRACKS) & (TRACKS - 1) : cur;
}

// ---------------------------------------------------------------- the tape's value

static char* put(char* p, const char* s) { while (*s) *p++ = *s++; *p = 0; return p; }
static char* put_int(char* p, int v) {                       // no division
    static const u32 TENS[10] = { 1000000000u, 100000000u, 10000000u, 1000000u, 100000u, 10000u, 1000u, 100u, 10u, 1u };
    u32 n = (u32)v;
    if (v < 0) { *p++ = '-'; n = 0u - n; }
    int any = 0;
    for (int i = 0; i < 10; ++i) {
        int d = 0;
        while (n >= TENS[i]) { n -= TENS[i]; ++d; }
        if (d || any || i == 9) { *p++ = (char)('0' + d); any = 1; }
    }
    *p = 0;
    return p;
}
static const char* type_name(int type) {
#ifdef OP1F_HOST
    return mock_fx_name(type);
#else
    return FX_NAME(type);
#endif
}

static const char* value_name(int type, int i) {
#ifdef OP1F_HOST
    return mock_value_name(type, i);
#else
    return FX_VALUE_NAME(type, i);
#endif
}

static void value_write(char* p) {                           // p holds TEXT_BYTES: at most some 1,400 used
    p = put(p, "[1");
    for (int t = 0; t < TRACKS; ++t) {
        int any = order_word[t] != ORDER_PLAIN;
        for (int k = 0; k < WAGONS; ++k) if (wagons[t][k].type >= 0) any = 1;
        if (!any) { p = put(p, ",null"); continue; }
        p = put_int(put(p, ",["), (int)order_word[t]);
        for (int k = 0; k < WAGONS; ++k) {
            const TapeWagon& w = wagons[t][k];
            if (!offered(w.type)) { p = put(p, ",null"); continue; }
            p = put(put(put(p, ",[\""), type_name(w.type)), w.coupled ? "\",1" : "\",0");
            for (int i = 0; i < KEPT_PARAMS; ++i) { *p++ = ','; p = put_int(p, (int)w.params[i] >> 16); }
            p = put(p, "]");
        }
        p = put(p, "]");
    }
    put(p, "]");
}

struct Cursor { const char* p; int bad; };
static void blank(Cursor& c) { while (*c.p == ' ' || *c.p == '\n' || *c.p == '\r' || *c.p == '\t') ++c.p; }
static void sign(Cursor& c, char ch) { blank(c); if (*c.p == ch) ++c.p; else c.bad = 1; }
static int null(Cursor& c) { blank(c); if (c.p[0] == 'n' && c.p[1] == 'u' && c.p[2] == 'l' && c.p[3] == 'l') { c.p += 4; return 1; } return 0; }
static int number(Cursor& c) {
    blank(c);
    int minus = *c.p == '-';
    if (minus) ++c.p;
    if (*c.p < '0' || *c.p > '9') { c.bad = 1; return 0; }
    u32 v = 0;
    while (*c.p >= '0' && *c.p <= '9') v = v * 10u + (u32)(*c.p++ - '0');
    return minus ? -(int)v : (int)v;
}
static int named(Cursor& c) {                                // a quoted name: its type, NONE for one a track does not offer
    blank(c);
    if (*c.p != '"') { c.bad = 1; return NONE; }
    const char* n = ++c.p;
    while (*c.p && *c.p != '"') ++c.p;
    if (*c.p != '"') { c.bad = 1; return NONE; }
    int len = (int)(c.p++ - n);
    for (int type = 0; type < TYPES; ++type) {
        if (!offered(type)) continue;
        const char* s = type_name(type);
        int j = 0;
        while (j < len && s[j] == n[j]) ++j;
        if (j == len && !s[j]) return type;
    }
    return NONE;
}
// The value's text into the trains: read once to see that it is whole, then again into them. 1 for a value of this
// form; else 0 and the trains as they were.
static int value_parse(const char* s, int apply) {
    Cursor c = { s, 0 };
    sign(c, '[');
    if (number(c) != KEPT_VERSION || c.bad) return 0;
    for (int t = 0; t < TRACKS && !c.bad; ++t) {
        sign(c, ',');
        if (apply) { order_word[t] = ORDER_PLAIN; for (int k = 0; k < WAGONS; ++k) set_type(t, k, NONE); }
        if (null(c)) continue;
        sign(c, '[');
        u32 w = (u32)number(c), seen = 0;
        for (int q = 0; q < WAGONS; ++q) seen |= 1u << ((w >> (8 * q)) & 3u);
        if (apply && seen == 0xfu && (w & 0xfcfcfcfcu) == 0) order_word[t] = w;
        for (int k = 0; k < WAGONS && !c.bad; ++k) {
            sign(c, ',');
            if (null(c)) continue;
            sign(c, '[');
            int type = named(c);
            sign(c, ',');
            int on = number(c), v[KEPT_PARAMS];
            for (int i = 0; i < KEPT_PARAMS; ++i) { sign(c, ','); v[i] = number(c); }
            sign(c, ']');
            if (!apply || type == NONE) continue;
            set_type(t, k, type);
            wagons[t][k].coupled = on != 0;
            for (int i = 0; i < KEPT_PARAMS; ++i) wagons[t][k].params[i] = (u32)held(type, i, v[i]) << 16;
        }
        sign(c, ']');
    }
    sign(c, ']');
    return !c.bad;
}
static int value_read(const char* s) { return value_parse(s, 0) && value_parse(s, 1); }

// ---------------------------------------------------------------- the instances (the display thread builds, the audio thread runs)

struct Live {
    void* volatile obj;                                      // the instance the audio runs, or 0; read once a block
    volatile i32 kind;                                       // its state kind (written before obj)
    i32 type;                                                // the type built, or NONE
    u32 which;                                               // the buffer in use
    u32 buf[2][OBJECT_BYTES / 4];
    u8* region;                                              // REGION_BYTES of heap 0, taken at the first delay or mother of the wagon
    u32 left;                                                // the frame its last instance was unpublished in: its region stays put that frame
};
enum { LIVE_BYTES = sizeof(Live) * TRACKS * WAGONS, MEMORY_BYTES = 35136 };   // recipe.json's memory ask: the instances, then the value's text
static_assert(LIVE_BYTES + TEXT_BYTES <= MEMORY_BYTES, "the instances and the text fit the memory ask");
static Live (*volatile live)[WAGONS];                        // the working memory, once handed over
static volatile u32 any_live;                                // a bit a wagon with an instance published (t * 4 + k)
static volatile u32 blocks_run, track_max[TRACKS], peak_track = TRACKS, peak;

static int sat_add(int a, int b) { int s = (int)((u32)a + (u32)b); return ((a ^ s) & (b ^ s)) < 0 ? (a < 0 ? (int)0x80000000 : 0x7fffffff) : s; }
static int sat_sub(int a, int b) { int s = (int)((u32)a - (u32)b); return ((a ^ b) & (a ^ s)) < 0 ? (a < 0 ? (int)0x80000000 : 0x7fffffff) : s; }

static void run_one(Live* l, void* obj, int* L, int* R, void* ctx) {   // as the chain unit's run_live, for the two kinds a track offers
    ProcessFn process = (ProcessFn)(*(u32**)obj)[2];
    if (l->kind == STATE_DELAY) {
        u32 saved = DELAY_ENTRY[0];
        DELAY_ENTRY[0] = (u32)l->region;
        process(obj, L, R, ctx);
        DELAY_ENTRY[0] = saved;
    } else if (l->kind == STATE_MOTHER) {
        u32 saved = op1f_mother_base;
        op1f_mother_base = (u32)l->region;
        process(obj, L, R, ctx);
        op1f_mother_base = saved;
    } else {
        process(obj, L, R, ctx);
    }
}

static void run_train(int t, int* L, u32 mask) {
    if (((mask >> (t * WAGONS)) & 0xfu) == 0) return;
    int* R = L + BLOCK;
    static int dry[TRACK_WORDS];                             // one audio thread: off its stack
    for (int i = 0; i < TRACK_WORDS; ++i) dry[i] = L[i];
    u32 t0 = cycles(), order = order_word[t];
    int ran = 0;
    for (int p = 0; p < WAGONS; ++p) {
        int k = (int)((order >> (8 * p)) & 3u);
        Live* l = &live[t][k];
        void* obj = l->obj;
        if (obj == 0 || !wagons[t][k].coupled) continue;
        run_one(l, obj, L, R, (void*)wagons[t][k].params);
        ran = 1;
    }
    if (!ran) return;
    u32 top = 0;
    for (int i = 0; i < BLOCK; ++i) {
        SUM_LEFT[i] = sat_add(SUM_LEFT[i], sat_sub(L[i], dry[i]));
        SUM_RIGHT[i] = sat_add(SUM_RIGHT[i], sat_sub(R[i], dry[BLOCK + i]));
        if ((u32)t == peak_track) { u32 m = (u32)(L[i] < 0 ? -L[i] : L[i]); if (m > top) top = m; }
    }
    if (top > peak) peak = top;
    u32 dt = cycles() - t0;
    if (dt > track_max[t]) track_max[t] = dt;
}

// Tracks 1 to 4 on the firmware's buffers: our call at the tape mixer's place, or 8 tracks' at the start of its own.
extern "C" void op1f_tapetrain_block() OP1F_NAMED("op1f_tapetrain_block");
extern "C" void op1f_tapetrain_block() {
    u32 mask = any_live;
    if ((mask & 0xffffu) == 0 || live == 0) return;
    int* out = STOCK_TRACK_OUTPUT(0);
    if (out == 0) return;
    for (int t = 0; t < STOCK_TRACKS; ++t) run_train(t, out + t * TRACK_WORDS, mask);
    blocks_run = blocks_run + 1;
}

// Tracks 5 to 8, from 8 tracks: each one's share of the sums, 128 words a track, before the tape mixer.
extern "C" void op1f_tapetrain_ext_block(int* out) OP1F_NAMED("op1f_tapetrain_ext_block");
extern "C" void op1f_tapetrain_ext_block(int* out) {
    u32 mask = any_live;
    if ((mask >> 16) == 0 || live == 0) return;
    for (int t = STOCK_TRACKS; t < TRACKS; ++t) run_train(t, out + (t - STOCK_TRACKS) * TRACK_WORDS, mask);
    blocks_run = blocks_run + 1;
}

// The driver's call of the tape mixer, while 8 tracks is away (the mark in recipe.json).
extern "C" void op1f_tape_mixer(int speed, void* state) OP1F_NAMED("op1f_tape_mixer");
extern "C" void op1f_tape_mixer(int speed, void* state) {
    op1f_tapetrain_block();
    STOCK_TAPE_MIXER(speed, state);
}

static struct { u32 frames, waited, regions, region_refusals, builds, kept, load_waits, saves, refused, seen, changed_ms, saved, log_ms, said_max; } tk;
static char* text;                                           // the value's text: behind the instances in the working memory

static int needs_region(int type) { return offered(type) && REGION_USED[type] != 0; }
static u8* region_for(int t, int k) {                        // one a wagon that no longer needs it left, else a new one
    for (int tt = 0; tt < TRACKS; ++tt)
        for (int kk = 0; kk < WAGONS; ++kk) {
            Live* o = &live[tt][kk];
            if (o->region == 0 || (tt == t && kk == k) || o->left == tk.frames || needs_region(o->type) || needs_region(wagons[tt][kk].type)) continue;
            u8* r = o->region;
            o->region = 0;
            return r;
        }
    if (tk.regions >= (u32)REGION_MOST) return 0;
    u8* r = (u8*)STOCK_HEAP_MALLOC(0, REGION_BYTES + REGION_ALIGN);
    if (r == 0) return 0;
    ++tk.regions;
    return (u8*)(((u32)r + REGION_ALIGN - 1u) & ~(u32)(REGION_ALIGN - 1));
}

// A wagon's instance made to match its type: unpublished first and built at the next frame (the frame is 17 ms, the
// block 1.45 ms), so the audio never runs a half-built one, and a region is cleared only once its instance is gone.
static void sync_live(int t, int k) {
    Live* l = &live[t][k];
    int type = wagons[t][k].type;
    if (!offered(type)) type = NONE;
    if (l->type == type && (type == NONE || l->obj)) return;
    u32 bit = 1u << (t * WAGONS + k);
    if (l->obj) { any_live = any_live & ~bit; l->obj = 0; l->type = NONE; l->left = tk.frames; return; }
    l->type = NONE;
    if (type == NONE) return;
    int kind = type == TYPE_DELAY ? STATE_DELAY : (type == TYPE_MOTHER ? STATE_MOTHER : STATE_NONE);
    if (kind != STATE_NONE) {
        if (l->region == 0) l->region = region_for(t, k);
        if (l->region == 0) { ++tk.region_refusals; wagons[t][k].type = NONE; ++changes; return; }
        u32* r = (u32*)l->region;
        for (u32 i = 0; i < REGION_USED[type] / 4u; ++i) r[i] = 0;
        if (kind == STATE_MOTHER) ((RegionCtorFn)MOTHER_REGION_CTOR)(l->region);
    }
    u32 which = l->which ^ 1u;
    u32* buf = l->buf[which];
    for (int i = 0; i < OBJECT_BYTES / 4; ++i) buf[i] = 0;
    construct(buf, type);
    ((InitFn)(*(u32**)buf)[3])(buf, 0);
    l->which = which;
    l->type = type;
    l->kind = kind;
    asm volatile("" ::: "memory");                           // the region and the kind before the pointer
    l->obj = buf;
    any_live = any_live | bit;
    if (++tk.builds <= (u32)BUILD_LINES) op1f_log(3, LOG_FILE, 7, "train tape: track %d wagon %d carries %s (%u cycles a block at most)", t + 1, k + 1, type_name(type), COST[type]);
}

// ---------------------------------------------------------------- the page and its keys

static volatile int view = VIEW_CLOSED;                      // what of ours is asked for on the mixer
static volatile int track = 0;                               // the track whose train is shown
static volatile int values_knob = -1;                        // the wagon whose values page is up
static volatile int pend[WAGONS] = { NO_PICK, NO_PICK, NO_PICK, NO_PICK };   // a pick waiting for its knob's rest
static volatile u32 pend_ms[WAGONS];
static volatile int pressed[WAGONS], press_ms[WAGONS], press_shift[WAGONS], hold_armed[WAGONS], acted[WAGONS], swallow[WAGONS], turn_ms[WAGONS];
static volatile int turn_knob = -1, turn_move;
static volatile u32 turn_at, flash_until;
static volatile int refused_knob = -1, refused_type = -1;
static volatile int carry = -1, carry_knob = -1;
static volatile u32 carry_ms;
static volatile u32 ready;                                   // trains can sound here and their memory is handed over (the frame's)
static volatile int keep;                                    // a train opened and none of its keys touched yet (reshow)
static volatile u32 opened_mode = MODE_MIXER;                // the mode it was opened or shown again in
static u32 gone;                                             // frames our page has not been on the screen while asked

static void flash(int k, int type) { refused_knob = k; refused_type = type; flash_until = op1f_ms() + FLASH_MS; }
static void forget_keys() {
    for (int k = 0; k < WAGONS; ++k) { pressed[k] = 0; acted[k] = 0; swallow[k] = 0; }
    carry = -1;
    turn_knob = -1;
}

// The page closed by the base: shown again when a mode change closed it before any of its keys was touched, into the
// tape or the mixer mode, with no other page up and the base's top page (the install question, the options) not asked.
enum { POPUP_TOP = 0x100 };                                  // base 33's OP1F_POPUP_TOP in the frame's popup
static int reshow(int kept, int top, int other_page, u32 mode, u32 was_mode) {
    return kept && !top && !other_page && (mode == (u32)MODE_TAPE || mode == (u32)MODE_MIXER) && mode != was_mode;
}

// The picks still resting built now (`now`) or once their knob has rested.
static void settle(int t, int now) {
    u32 ms = op1f_ms();
    for (int k = 0; k < WAGONS; ++k) {
        int type = pend[k];
        if (type == NO_PICK || (!now && ms - pend_ms[k] < (u32)REST_MS)) continue;
        pend[k] = NO_PICK;
        if (type == wagons[t][k].type) continue;
        if (type >= 0 && cost(t, k, type) > (u32)CEILING) { flash(k, type); continue; }   // another track took the room meanwhile
        set_type(t, k, type);
        ++changes;
    }
}

static void couple(int t, int k) {                           // a hold: on / off; coupling again over the ceiling refused
    int type = wagons[t][k].type;
    if (!offered(type)) return;
    if (!wagons[t][k].coupled && cost(t, k, type) > (u32)CEILING) { flash(k, type); return; }
    wagons[t][k].coupled = !wagons[t][k].coupled;
    ++changes;
}

static int show(int which) {                                 // the train page or the blank page for the values
    void* doc = which == VIEW_VALUES ? 0 : op1f_train_document();
    if (which == VIEW_TRAIN && doc == 0) return 0;
    if (!op1f_page_show(CARD, doc, 0)) return 0;
    view = which;
    gone = 0;
    return 1;
}

static void close_page() {
    settle(track, 1);
    view = VIEW_CLOSED;
    values_knob = -1;
    forget_keys();
    op1f_page_close(CARD);
}

static void open_track(int t) {
    settle(track, 1);
    for (int k = 0; k < WAGONS; ++k) pend[k] = NO_PICK;
    forget_keys();
    values_knob = -1;
    track = t;
    peak_track = (u32)t;
}

static void turn_train(int p, int steps, int shifted) {
    int t = track;
    u32 ms = op1f_ms();
    if (pressed[p]) acted[p] = 1;
    turn_ms[p] = (int)ms;
    if (shifted) {                                           // a move: the knob carries its wagon for CARRY_MS
        int k = carry >= 0 && carry_knob == p && ms - carry_ms < (u32)CARRY_MS ? carry : knob_at(t, p);
        for (int s = steps < 0 ? -steps : steps; s > 0; --s) if (move(t, k, steps)) ++changes;
        carry = k; carry_knob = p; carry_ms = ms;
        turn_knob = k; turn_move = 1; turn_at = ms;
        return;
    }
    if (carry >= 0 && carry_knob == p && ms - carry_ms < (u32)CARRY_MS) return;   // shift let go early: no pick
    int k = knob_at(t, p), dir = steps < 0 ? -1 : 1;
    for (int s = steps * dir; s > 0; --s) {
        int full;
        int type = walk(t, k, pend[k] != NO_PICK ? pend[k] : (int)wagons[t][k].type, dir, &full);
        if (full) flash(k, NONE);
        if (type == NO_PICK) break;
        pend[k] = type;
        pend_ms[k] = ms;
        if (!full) flash_until = 0;
    }
    turn_knob = k; turn_move = 0; turn_at = ms;
}

static void turn_values(int i, int steps) {
    int t = track, k = values_knob;
    if (k < 0 || i >= 4) return;
    int type = wagons[t][k].type;
    if (!offered(type)) return;
    const short* r = row_of(type, i);
    int step = (r[1] - r[0]) >> 6;
    if (step < 1) step = 1;
    wagons[t][k].params[i] = (u32)held(type, i, ((int)wagons[t][k].params[i] >> 16) + steps * step) << 16;
    ++changes;
}

// The input function's part, the key thread: 1 taken, 0 the unit's, -1 none of ours (fx train's own keys go on).
extern "C" int op1f_tape_input(const Op1fInput* e) OP1F_NAMED("op1f_tape_input");
extern "C" int op1f_tape_input(const Op1fInput* e) {
    u32 what = e->what, key = e->key;
    int ours = view != VIEW_CLOSED && e->mine;
    if (what == (u32)OP1F_UP) {
        if (!ours) return -1;
        if (key >= (u32)KEY_PRESS0 && key < (u32)(KEY_PRESS0 + WAGONS)) {
            int k = (int)key - KEY_PRESS0;
            if (pressed[k] && acted[k]) swallow[k] = 1;      // the click after a hold is no click
            pressed[k] = 0;
        }
        return 1;
    }
    if (!ours) {
        if (e->mode != (u32)MODE_MIXER || what != (u32)OP1F_DOWN_SHIFT || key < (u32)KEY_CLICK0 || key >= (u32)(KEY_CLICK0 + WAGONS)) return -1;
        if (!ready) return 0;                                // no trains here: the click stays the unit's
        int t = (int)key - KEY_CLICK0 + (&op1f_mixer_page != 0 && op1f_mixer_page ? STOCK_TRACKS : 0);
        if (t >= tracks) return 0;
        open_track(t);
        if (!show(VIEW_TRAIN)) return 0;
        keep = 1;
        opened_mode = e->mode;
        return 1;
    }
    keep = 0;                                                // a key or a knob of the page: no reshow from here
    if (what == (u32)OP1F_TURN) {
        int steps = e->turn > 0 ? (e->turn + 1023) >> 10 : -((1023 - e->turn) >> 10);
        if (key >= (u32)WAGONS || steps == 0) return 1;
        if (view == VIEW_VALUES) turn_values((int)key, steps);
        else turn_train((int)key, steps, e->shift != 0);
        return 1;
    }
    if (what != (u32)OP1F_DOWN && what != (u32)OP1F_DOWN_SHIFT) return 1;
    int shifted = what == (u32)OP1F_DOWN_SHIFT, t = track;
    if (key >= (u32)KEY_PRESS0 && key < (u32)(KEY_PRESS0 + WAGONS)) {
        int p = (int)key - KEY_PRESS0;
        pressed[p] = 1; acted[p] = 0; press_shift[p] = shifted; press_ms[p] = (int)op1f_ms();
        hold_armed[p] = (int)op1f_ms() - turn_ms[p] >= CLEAN_MS;
        return 1;
    }
    if (key >= (u32)KEY_CLICK0 && key < (u32)(KEY_CLICK0 + WAGONS)) {
        int p = (int)key - KEY_CLICK0;
        if (swallow[p]) { swallow[p] = 0; return 1; }
        int k = view == VIEW_VALUES ? values_knob : knob_at(t, p);
        if (shifted) { if (k >= 0) { set_random(t, k); ++changes; } return 1; }
        if (view == VIEW_VALUES) { values_knob = -1; show(VIEW_TRAIN); return 1; }
        settle(t, 1);
        if (offered(wagons[t][k].type)) { values_knob = k; show(VIEW_VALUES); }
        return 1;
    }
    if (key == (u32)KEY_MIXER) {
        if (view == VIEW_VALUES) { values_knob = -1; show(VIEW_TRAIN); }
        else close_page();
        return 1;
    }
    if (key >= (u32)KEY_T1 && key <= (u32)KEY_T4 && !shifted) {
        if (view == VIEW_VALUES) { values_knob = -1; show(VIEW_TRAIN); return 1; }
        open_track(track_key(t, (int)key - KEY_T1, tracks));
        return 1;
    }
    return 0;                                                // the keyboard and every other key: the unit's
}

// The page unit's view of the shown track (the display thread): 1 and filled while its train page is up.
static volatile u32 train_up;
extern "C" int op1f_tape_view(Op1fChainView* v) OP1F_NAMED("op1f_tape_view");
extern "C" int op1f_tape_view(Op1fChainView* v) {
    if (!train_up) return 0;
    int t = track;
    u32 ms = op1f_ms();
    v->open = 1; v->known = 1; v->slot = t; v->mirror = -1; v->bypassed = 0;
    v->full = ms < flash_until;
    v->refused_knob = v->full ? refused_knob : -1;
    v->refused_type = v->full ? refused_type : -1;
    v->turn_knob = turn_knob;
    u32 age = ms - turn_at;
    v->turn_age = turn_knob < 0 || age >= 16000u ? 999 : (int)((age * 61u) >> 10);   // ~17 ms a frame
    v->turn_move = turn_move;
    v->peak = peak;
    peak = 0;
    u32 total = cost(-1, -1, NONE), pct = 0;
    for (u32 acc = total * 100u; acc >= (u32)CEILING; acc -= (u32)CEILING) ++pct;
    v->cost_percent = (int)pct;
    for (int p = 0; p < WAGONS; ++p) v->order[p] = knob_at(t, p);
    for (int k = 0; k < WAGONS; ++k) {
        int pick = pend[k];
        v->type[k] = pick != NO_PICK ? pick : (int)wagons[t][k].type;
        v->coupled[k] = wagons[t][k].coupled;
    }
    return 1;
}

static int values_view(Op1fValuesView* v) {
    int t = track, k = values_knob;
    if (k < 0) return 0;
    int type = wagons[t][k].type;
    if (!offered(type)) return 0;
    v->title = type_name(type);
    v->count = 4;
    v->off = !wagons[t][k].coupled;
    for (int i = 0; i < 4; ++i) { v->name[i] = value_name(type, i); v->value[i] = per_cent(type, i, wagons[t][k].params[i]); }   // the unit's pages show no numbers: a per cent
    return 1;
}

// ---------------------------------------------------------------- the frame

static volatile u32 tape_told, tape_last;                    // bit `how` of the tape's value told; the later of two loads
extern "C" void op1f_tape_changed(unsigned which, unsigned how) OP1F_NAMED("op1f_tape_changed");
extern "C" void op1f_tape_changed(unsigned which, unsigned how) {   // from op1f_patch_changed, for the tape
    if (which || how > 31u) return;
    tape_told = tape_told | 1u << how;
    if (how == (unsigned)OP1F_KEPT_LOADED || how == (unsigned)OP1F_KEPT_MADE) tape_last = how;
}

static void tape_loaded() {                                  // a tape loaded or made, or the tape of the start: its value, or nothing
    int got = op1f_value_get(CARD, OP1F_KEEP_TAPE, 0, KEY, text, TEXT_BYTES);
    if (got == OP1F_NOT_NOW) return;
    tk.load_waits = 0;
    int read = got > 0 && value_read(text);
    if (!read) clear_all();
    if (view != VIEW_CLOSED) for (int k = 0; k < WAGONS; ++k) pend[k] = NO_PICK;
    tk.kept = 1;
    tk.seen = tk.saved = changes;
    op1f_log(3, LOG_FILE, 1, "train tape: the tape's trains from %s; %u cycles a block of %u", read ? "its value" : got > 0 ? "none: a value of another form" : "none", cost(-1, -1, NONE), (u32)CEILING);
}

static void tape_keep(const Op1fFrame* now) {                // set as the tape's value KEEP_MS after the last change
    if (!tk.kept || tk.load_waits) return;
    if (changes != tk.seen) { tk.seen = changes; tk.changed_ms = now->ms; }
    if (tk.saved == tk.seen || (now->ms - tk.changed_ms < (u32)KEEP_MS && !now->popup)) return;
    value_write(text);
    int r = op1f_value_set(CARD, OP1F_KEEP_TAPE, 0, KEY, text);
    if (r == OP1F_NOT_NOW) return;
    tk.saved = tk.seen;
    if (!r) { ++tk.saves; return; }
    if (++tk.refused <= 8u) op1f_log(2, LOG_FILE, 2, "train tape: the base refused the tape's trains (%d): kept until the tape changes, not in its file", r);
}

static void holds(int t) {                                   // a press held HOLD_MS: on / off, or with shift its start values
    u32 ms = op1f_ms();
    for (int p = 0; p < WAGONS; ++p) {
        if (!pressed[p] || acted[p] || !hold_armed[p] || (int)ms - press_ms[p] < HOLD_MS) continue;
        acted[p] = 1;
        int k = view == VIEW_VALUES ? values_knob : knob_at(t, p);
        if (k < 0 || !offered(wagons[t][k].type)) continue;
        if (press_shift[p]) { set_defaults(t, k, wagons[t][k].type); ++changes; }
        else couple(t, k);
    }
}

// Once a frame from fx_train_frame, before the page unit's frame: the memory, the tape's value, the instances, the
// page's life (the base closes our page at a mode change: then it is closed here too), the holds, the values page
// painted, a line when the trains' cost grew.
extern "C" void op1f_tape_frame(const Op1fFrame* now) OP1F_NAMED("op1f_tape_frame");
extern "C" void op1f_tape_frame(const Op1fFrame* now) {
    if (now->bytes < 40u) return;
    if (!live) {
        live = (Live(*)[WAGONS])op1f_memory(CARD, ASK_TAPE);
        if (!live) {
            if (++tk.waited == 600u) op1f_log(2, LOG_FILE, 3, "train tape: no working memory for the tracks' trains after 600 frames: none runs");
            return;
        }
        tracks = &op1f_mixer_page != 0 ? TRACKS : STOCK_TRACKS;
        for (int t = 0; t < TRACKS; ++t) for (int k = 0; k < WAGONS; ++k) live[t][k].type = NONE;   // zeroed reads as the delay
        text = (char*)live + LIVE_BYTES;
        clear_all();
        tk.load_waits = 1;                                   // the tape of the start, as a tape switched to
        int sounds = &op1f_gui_selected_track == 0 || &op1f_mixer_page != 0;
        ready = sounds;
        op1f_log(3, LOG_FILE, 4, sounds ? "train tape: %u bytes of working memory, %d tracks, ceiling %u" :
                 "train tape: %u bytes of working memory, %d tracks, ceiling %u; but this 8 tracks runs the tape mixer and does not call the trains: none offered",
                 (u32)MEMORY_BYTES, tracks, (u32)CEILING);
    }
    ++tk.frames;
    u32 bits = tape_told;
    tape_told = 0;
    if (bits & (1u << OP1F_KEPT_LOADED | 1u << OP1F_KEPT_MADE)) tk.load_waits = 1;
    if (tk.load_waits) tape_loaded();
    int t = track;
    if (view != VIEW_CLOSED) {
        settle(t, 0);
        holds(t);
        if (now->page == CARD) gone = 0;
        else if (++gone >= (u32)GONE_FRAMES) {                // the base closed it (a mode change), or another page came
            if (reshow(keep, (now->popup & (u32)POPUP_TOP) != 0, now->page != 0, now->mode, opened_mode) && show(VIEW_TRAIN)) {
                keep = 0;
                opened_mode = now->mode;
                op1f_log(3, LOG_FILE, 6, "train tape: track %d's train shown again in mode %u, closed by the mode change of the keys that opened it", t + 1, now->mode);
            } else {
                settle(t, 1); view = VIEW_CLOSED; values_knob = -1; keep = 0; forget_keys();
            }
        }
    }
    for (int tt = 0; tt < tracks; ++tt) for (int k = 0; k < WAGONS; ++k) sync_live(tt, k);
    tape_keep(now);
    train_up = view == VIEW_TRAIN && now->page == CARD;
    Op1fValuesView v;
    if (view == VIEW_VALUES && now->page == CARD && now->canvas != 0 && values_view(&v)) op1f_train_values_paint(now->canvas, &v);
    if (now->ms - tk.log_ms >= 10000u) {
        tk.log_ms = now->ms;
        u32 m = 0;
        for (int i = 0; i < TRACKS; ++i) if (track_max[i] > m) m = track_max[i];
        if (m > tk.said_max) {
            tk.said_max = m;
            op1f_log(3, LOG_FILE, 5, "train tape: at most %u %u %u %u %u %u %u %u cycles a block (tracks 1 to 8; %u blocks); declared %u of %u; %u built, %u regions (%u refused)",
                     track_max[0], track_max[1], track_max[2], track_max[3], track_max[4], track_max[5], track_max[6], track_max[7],
                     blocks_run, cost(-1, -1, NONE), (u32)CEILING, tk.builds, tk.regions, tk.region_refusals);
        }
    }
}
