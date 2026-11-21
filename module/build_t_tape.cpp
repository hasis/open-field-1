// Made for OS 1.7.3. The pack `tape train`: the effect train on the tape tracks. Each of tracks 1 to 4 (1 to 8 with the
// pack 8 tracks) carries up to four wagons, each with one effect or none: other packs' wagons (module/op1f_wagon.h, the same tables fx train
// offers) and the firmware's own effects that keep no state outside their object, the delay with a state region of
// its own. The trains belong to the tape that is mounted and are kept in the pack's private folder, one file a tape.
// This pack is the one place a tape train's wagons, costs and file live; the base only draws them.
//
// Where it runs (docs/changes.md, "tape train"): in the tape's audio driver, at the call of the tape mixer
// (0x11a0829a). There the firmware has just resampled the four tracks of this block: each track's 64 stereo samples
// stand in its own output buffer, already through the track's level, pan and mute (and the sidechain's gain, which
// read_block applies), and the tape's two sums hold the saturated sum of those buffers. Our function runs each
// track's train on its buffer in place, in the wagons' order, adds what the train changed (wet minus dry) into the
// two sums, and makes the firmware's call. The track's buffer is what the firmware goes on with (meters, the
// per-track outputs), so they carry the effect too. The pack `8 tracks` has its own function at that call: with it
// there, this entry is not made (a mark, "only when 8 tracks is away") and 8 tracks calls op1f_tapetrain_block at
// the start of its own. Tracks 5-8 have no buffer of the firmware's: 8 tracks (9 or later) hands each one's share of
// the sums to op1f_tapetrain_ext_block just before the tape mixer, and their trains run there the same way. On the
// mixer, with the mixer key held (8 tracks' page of tracks 5-8), shift and the Nth knob's click opens track N + 4's.
//
// What our code needs of the firmware there:
//   0x8f01e3ec(0)   the output buffer of track 1 in this block; track t's left half 0x200 * t bytes further on, its
//                   right half 0x100 behind its left (64 words each, Q31)
//   0x119027a0, 0x119028a0   the tape's left and right sums, 64 words each
//   0x8f01f4e0(speed, state) the tape mixer, the call our function stands in for
//   0x8fc219a8()    the mounted tape's index, -1 for none
//   0x8fcc5a68(0, n) a block of the firmware's heap 0 (fx train takes its regions there too)
//   0x8d51233c(type, index, 0) the firmware's random value for an effect's parameter, as fx train's shift + tap uses it
//   the effects' constructors, costs, defaults, the delay's pointer table 0x84ad0700 as module/build_h_chain.cpp
//   reads them (its comments say how each was found); the delay's process reads entry 0 of that table for its line,
//   so a delay of ours gets a region of its own swapped in for its call and stock's entry put back after it
//
// The screen: the effect train's own (module/build_h_train.cpp, in the base), the same drawings, labels and wagons of
// other packs. On the mixer, shift and the Nth knob's click opens track N's train (the firmware's own use of that
// click, which as read sets one of the track's mixer values to 0, likely its pan to the middle, gives way while this
// pack runs): this pack opens its page with the train's document (op1f_train_page_open, the base's), and the base's
// train unit dresses it from op1f_tapetrain_view, as it dresses the synth's train from fx train's view. A tape track
// has no effect slot of the firmware's, so no wagon stands under the lamp. The gestures are fx train's: a turn picks
// the knob's effect (the label at once, the instance when the knob rests 150 ms; a pick over the ceiling is refused,
// the rail sags and the needle stands at the stop); shift and a turn moves the wagon; a hold (400 ms, no turn in the
// 120 ms before the press) parks the wagon or couples it again; shift and a hold puts its values back to their
// defaults; a tap opens its values (an offered wagon's own page; for one of the firmware's effects this pack's values
// own effect screen, the plate, below; this pack's values page only where that screen is not there); shift and a tap
// gives a firmware effect random values, as fx train does. The mixer key leaves. Without the base's train screen (an older
// base, or a train screen that could not be made) the same keys work on this pack's own page, tapetrain.svg.
//
// The plate (tape train 5): a tap on a wagon that carries one of the firmware's effects shows that effect's own screen
// (delay.svg, grid.svg and the others, with the firmware's own drawing code and motion) with this wagon's values, and
// the four knobs turn them by the firmware's own knob law. As read in the firmware (no slot of a sound is written, the
// master effect is not touched, nothing of this is on the audio thread but the meter's four words):
//   * an effect's screen is a screen like any other, registered under a number (0x8fc273f0(type) says which), and the
//     GUI draws the one whose number the mode's controller answers. The mixer's controller already answers an effect
//     screen for its third page (the master effect), so those screens are at home in the mixer. Our function stands in
//     the word of the mixer controller's table that answers the screen (0x8400f2c8) and answers the plate's number
//     while a plate is open, else what the firmware's function answers. This pack's page is closed meanwhile, so the
//     base's own answer (77) is out of the way; the base asks the firmware for the screen when it closes a page.
//   * every effect screen takes its values from one function, 0x8d5156d0, which answers a list of eight numbers from
//     0 to 1 (each value's place between the lowest and the highest of its row in 0x840afe60), read in the mixer from
//     the master effect's words; and its motion from 0x8d5154e8(count), the levels the effect's own code leaves each
//     block in 16 bytes at 0x119047d4 + 16 * the number its init was handed. Jumps at the entries of both come to
//     build_t_tape_plate.s: the firmware's function runs as it was, through a room, and then, while a plate is open,
//     the list is filled again from the wagon's values or levels. Display thread only.
//   * a knob's turn is 0x8d511d24(turn, the value's row, the word, 0), the call the firmware's own effect pages make:
//     the same steps and the same ends (shift: a sixteenth of the turn, as theirs). The values page of tape train 4
//     stepped from 0 to 32767 whatever the effect; a delay's time outside its row is what stopped a unit in fx train's
//     H1b, so a tape's file is now held to the rows as it is read.
//   * the levels: our wagons were made with the number 0, the instrument's, so they wrote into the levels the synth's
//     own effect page shows. Around a firmware effect's call the audio function now puts the wagon's own four words
//     there and takes them back, and the instrument's stand as they were.
// On the plate the mixer key or a knob's click goes back to the train; the four keys under the screen and the mode
// keys leave to where the firmware takes them.
//
// Threads: op1f_tapetrain_block and op1f_tt_mixer run on the audio thread (no log, no file, no division, nothing
// that waits); tt_input on the thread that handles keys (it writes single words and asks for pages); tt_frame and
// op1f_tapetrain_view on the display thread (instances, holds, random values, files, the page, the log). An
// instance is published by one word the audio thread reads once a block.

#include "build_m3_card.h"
#include "build_q_quiet.h"
#include "build_h_chain.h"
#include "op1f_wagon.h"
#include "build_t_tape_plate.h"

typedef unsigned int u32;
typedef unsigned short u16;
typedef unsigned char u8;
typedef int i32;

typedef void (*MixerFn)(int speed, void* state);
typedef i32* (*TrackOutputFn)(int track);
typedef int (*IntFn)();
typedef void* (*HeapMallocFn)(int heap, u32 bytes);
typedef void (*CtorFn)(void* storage);
typedef void (*InitFn)(void* self, int index);
typedef void (*ProcessFn)(void* self, int* left, int* right, void* ctx);
typedef int (*RandomParamFn)(int type, int index, int bias);     // 0x8d51233c: stock's random value for an effect parameter, the JSON integer in the low half

typedef void (*KnobFn)(int turn, const short* row, volatile u32* word, int absolute);   // 0x8d511d24: a knob's turn on a value, held to its row (lowest, highest, step)
typedef int (*FxScreenFn)(int type);                              // 0x8fc273f0: the number of an effect type's screen
typedef int (*ScreenIdFn)(void* self);                            // 0x8c0ba4f0: the mixer controller's answer, which screen to show
typedef u32* (*ScreensFn)();                                      // 0x8fc261fc: the table of the screens by their numbers
typedef void (*RequestScreenFn)();                                // 0x8c0b2554: the GUI asks the mode's controller which screen
typedef u32 (*IntToFloatFn)(int value);                           // 0x04021854: a float's bits
typedef u32 (*FloatDivFn)(u32 a, u32 b);                          // 0x040219e4: a / b, floats' bits

#define STOCK_KNOB ((KnobFn)0x8d511d24u)
#define STOCK_FX_SCREEN ((FxScreenFn)0x8fc273f0u)
#define STOCK_MASTER_SCREEN ((ScreenIdFn)0x8c0ba4f0u)
#define STOCK_SCREENS ((ScreensFn)0x8fc261fcu)
#define STOCK_INT_TO_FLOAT ((IntToFloatFn)0x04021854u)
#define STOCK_FLOAT_DIV ((FloatDivFn)0x040219e4u)
#define FX_ROWS 0x840afe60u          // an effect type's eight rows of three half-words: a value's lowest, highest and step (module/build_h_chain.cpp, FX_DESCRIPTORS)
#define FX_LEVELS ((volatile u32*)0x119047d4u)   // the levels the instrument's effect leaves for its screen: 16 bytes
#define CURRENT_MODE (*(volatile u32*)0x8400f978u)   // 0 synth, 1 drum, 2 tape, 3 mixer
#define STOCK_MIXER ((MixerFn)0x8f01f4e0u)
#define STOCK_TRACK_OUTPUT ((TrackOutputFn)0x8f01e3ecu)
#define STOCK_MOUNTED_TAPE ((IntFn)0x8fc219a8u)
#define STOCK_HEAP_MALLOC ((HeapMallocFn)0x8fcc5a68u)
#define STOCK_RANDOM_PARAM ((RandomParamFn)0x8d51233cu)
#define SUM_LEFT ((i32*)0x119027a0u)
#define SUM_RIGHT ((i32*)0x119028a0u)
#define DELAY_TABLE ((volatile u32*)0x84ad0700u)
#define FX_PARAM_NAMES 0x840af848u   // stock's names of an effect's four knob values, four pointers a type (module/build_i_lfopage.cpp reads them so)

enum { TRACKS = 8, STOCK_TRACKS = 4, WAGONS = OP1F_CHAIN_WAGONS, PARAMS = 8, BLOCK = 64, TRACK_WORDS = 128, OBJECT_BYTES = 512, NONE = -1, NO_PICK = -2 };
enum { TYPES = 11, TYPE_DELAY = 0, REGION_BYTES = 512 * 1024, REGION_CAP = 16 };   // ponytail: at most 16 regions (8 MiB of heap 0, as many as four tracks could ever take); a pick past it is refused, a region left by a wagon that no longer needs one moves on
enum { CEILING_CYCLES = 200000 };   // ponytail: one ceiling for the trains of all tracks together, apart from fx train's 200,000 for the instrument. 150,000 until 2026-11-21: the unit read aud 47.7 % (peak 60.8 %) with a train declared at 107,400 that measured 77,294, and the declared costs left no room for phone or mother
enum { REST_MS = 150, HOLD_MS = 400, CLEAN_MS = 120, SAVE_MS = 500, FLASH_MS = 1000, PERIOD_FRAMES = 256 };
enum { FRAME_LEVEL_3 = 36, INPUT_LEVEL_2 = 36, KEY_MIXER = 5, KEY_CLICK_1 = 54, KEY_CLICK_4 = 57, KEY_PRESS_1 = 61, KEY_PRESS_4 = 64, MODE_MIXER = 3, PAGE_SCREEN = 77 };
enum { FILE_ROOM = 4096, LINE_ROOM = 200 };
enum { KEY_T1 = 6, KEY_T4 = 9, LAST_SCREEN = 85, LEVEL_WORDS = TT_LEVEL_WORDS };

static const char LOG_FILE[] = "op1f/tapetrain.cpp";       // the log shows "tapetrain"

extern "C" const Op1fCard op1f_card_tape_train OP1F_NAMED("op1f_card_tape_train");
extern "C" int op1f_tapeclone_follow(const Op1fCard* card, unsigned folder, unsigned* seen) asm("op1f_tapeclone_follow") __attribute__((weak));   // tapeclone.pack
// The base's (module/build_m3_cards.cpp, base 19): this card's page opened with the effect train's own document. Weak:
// under an older base this pack shows its own page.
extern "C" int __attribute__((weak)) op1f_train_page_open(const Op1fCard* card) OP1F_NAMED("op1f_train_page_open");
// The pack 8 tracks' (module/build_b_mix.cpp): not 0 while the mixer key is held, the mixer page of tracks 5-8. Weak:
// its address says whether 8 tracks is there, and so whether tracks 5-8 exist (their trains are kept in the file either way).
extern "C" volatile unsigned char __attribute__((weak)) op1f_mixer_page asm("op1f_mixer_page");
static int tracks_here() { return &op1f_mixer_page != 0 ? TRACKS : STOCK_TRACKS; }

// ---------------------------------------------------------------- the effects

// The firmware's effects a tape wagon may carry: those whose state is all in their object, and the delay (a region).
// Constructors, costs (cycles a block at most) and defaults as module/build_h_chain.cpp has them.
// MOTHER (5), the reverb, since tape train 7: its state is a region of its own, which TE's mother code finds through fx
// train's word op1f_mother_base (fx train's stubs, build_h_regions.s, read it in place of stock's address): set around
// each process call, as fx train does, and built with TE's region constructor. Offered only while fx train is there.
static const u32 CTOR[TYPES] = { 0x8d5061fcu, 0x8d508984u, 0x8d50f8f0u, 0x8d511ac8u, 0, 0x11a071bau, 0, 0, 0, 0, 0x8d510616u };
static const u32 COST[TYPES] = { 22400, 53000, 83100, 47400, 0, 44300, 0, 0, 0, 0, 16800 };
enum { TYPE_MOTHER = 5, MOTHER_REGION = 0x42318 };
static const u32 MOTHER_REGION_CTOR = 0x8d507338u;           // constructs a mother region as the boot constructs stock's (module/build_h_chain.cpp)
typedef void (*RegionCtorFn)(void*);
extern "C" volatile u32 __attribute__((weak)) op1f_mother_base asm("op1f_mother_base");   // fx train's
static const short DEFAULTS[TYPES][PARAMS] = {
    { 8000, 8000, 8000, 8000, 0, 0, 0, 0 }, { 8000, 8000, 18000, 18000, 8000, 8000, 8000, 8000 }, { 6000, 15000, 20000, 28000, 8000, 8000, 8000, 8000 },
    { 8000, 8000, 8000, 16000, 8000, 8000, 8000, 8000 }, { 0 }, { 17000, 0, 17000, 17000, 0, 0, 0, 0 }, { 0 }, { 0 }, { 0 }, { 0 }, { 7802, 20560, 9322, 21695, 0, 0, 0, 0 } };
static const char* const STOCK_NAME[TYPES] = { "delay", "grid", "punch", "phone", 0, "mother", 0, 0, 0, 0, "fazer" };
static const signed char PICKS[] = { NONE, 1, 2, 0, 3, 5, 10 };   // the knob's list in the browser's order, as fx train's, then the offered wagons
enum { STOCK_PICKS = sizeof(PICKS) };

// Other packs' wagons, each an optional name, in fx train's order (module/build_h_chain.cpp, OFFERED), so that a
// type number means the same wagon in both packs and the train screen's labels and drawings fit either. The files
// keep a wagon by its name.
extern "C" const Op1fWagon __attribute__((weak)) op1f_wagon_autotune asm("op1f_wagon_autotune");
extern "C" const Op1fWagon __attribute__((weak)) op1f_wagon_juneaux asm("op1f_wagon_juneaux");
extern "C" const Op1fWagon __attribute__((weak)) op1f_wagon_tape asm("op1f_wagon_tape");
extern "C" const Op1fWagon __attribute__((weak)) op1f_wagon_gate asm("op1f_wagon_gate");
extern "C" const Op1fWagon __attribute__((weak)) op1f_wagon_freeze asm("op1f_wagon_freeze");
extern "C" const Op1fWagon __attribute__((weak)) op1f_wagon_boost asm("op1f_wagon_boost");
static const Op1fWagon* const OFFERED[] = { &op1f_wagon_autotune, &op1f_wagon_juneaux, &op1f_wagon_tape, &op1f_wagon_gate, &op1f_wagon_freeze, &op1f_wagon_boost };
enum { PLUGS = sizeof(OFFERED) / sizeof(OFFERED[0]), ALL_TYPES = TYPES + PLUGS };

static const Op1fWagon* wagon_of(int type) {
    if (type < TYPES || type >= ALL_TYPES) return 0;
    const Op1fWagon* w = OFFERED[type - TYPES];
    return w && w->magic == OP1F_WAGON_MAGIC && (w->version == 1 || w->version == OP1F_WAGON_VERSION) && w->name && w->process && w->bytes <= REGION_BYTES ? w : 0;
}
static int known(int type) { return type >= 0 && type < ALL_TYPES && (type < TYPES ? CTOR[type] != 0 && (type != TYPE_MOTHER || &op1f_mother_base != 0) : wagon_of(type) != 0); }
static const char* name_of(int type) { return !known(type) ? "-" : type < TYPES ? STOCK_NAME[type] : wagon_of(type)->name; }
static u32 cost_of(int type) { return !known(type) ? 0u : type < TYPES ? COST[type] : wagon_of(type)->cost; }
static int needs_region(int type) { return type == TYPE_DELAY || type == TYPE_MOTHER || wagon_of(type) != 0; }
static u32 region_bytes(int type) { return type == TYPE_DELAY ? 176400u : type == TYPE_MOTHER ? (u32)MOTHER_REGION : wagon_of(type) ? wagon_of(type)->bytes : 0u; }

// For the base's train screen where fx train is away (where it runs, its own names answer the same, by the same numbers).
extern "C" const char* op1f_tapetrain_wagon_name(int type) asm("op1f_tapetrain_wagon_name");
extern "C" const char* op1f_tapetrain_wagon_name(int type) { const Op1fWagon* w = wagon_of(type); return w ? w->name : 0; }
extern "C" const char* op1f_tapetrain_wagon_art(int type) asm("op1f_tapetrain_wagon_art");
extern "C" const char* op1f_tapetrain_wagon_art(int type) { const Op1fWagon* w = wagon_of(type); return w && w->version >= 2 ? w->art : 0; }

// ---------------------------------------------------------------- the state

struct Wagon { volatile i32 type; volatile i32 coupled; volatile u32 params[PARAMS]; };
struct Live {
    void* volatile obj;                    // the instance the audio thread runs, or 0; read once a block
    volatile i32 delay;                    // the instance is a delay: its region goes into the pointer table for its call
    i32 type;                              // the type built, or NONE
    u32 which;
    u32 buf[2][OBJECT_BYTES / 4];
    u8* region;                            // REGION_BYTES of heap 0, asked for at the first wagon that needs one
    u32 left;                              // the frame its last instance was unpublished in: its region stays put that frame (the audio thread may still be in it)
    volatile u32 levels[LEVEL_WORDS];      // a firmware effect's levels for its screen, as its own code leaves them (the audio thread writes, the plate reads)
};

static Wagon wagons[TRACKS][WAGONS];       // the mounted tape's trains
static volatile u32 order_word[TRACKS];    // byte p = the knob at position p; written whole
static Live live[TRACKS][WAGONS];
static volatile u32 any_live;              // a bit for each slot that has an instance published
static volatile u32 blocks, blocks_run;    // blocks seen, blocks in which a train ran
static volatile u32 cycles_max[TRACKS];    // the longest train of a track in this period (the frame reads and clears)
static volatile u32 peak;                  // the shown track's largest sample since the view last read it: the train runs while the track sounds

// The key thread's words for the frame and the view.
static volatile i32 page_track = -1;       // the track whose train the page shows (0..3), or -1
static volatile i32 values_knob = -1;      // the wagon whose values this pack's values page shows, or -1 for the train
static volatile i32 plate_knob = -1;       // the wagon whose effect's own screen, the plate, is up with its values, or -1
static volatile u32 plate_screen;          // that screen's number, 0 for none: written before the page is closed, read by the screen's answer
static volatile u32 plate_opens, plate_turns, plate_draws, plate_asks, plate_none;   // plates opened, knob turns on them, lists filled, the screen answered, taps that found no screen
static volatile i32 own_page;              // the train is shown on this pack's own page (no train screen of the base)
static volatile i32 away;                  // another pack's wagon page, opened from the train, is up: the mixer key or the 1st knob's click comes back to the train
static volatile u32 backs;                 // times the mixer key came back from another pack's page
static volatile i32 pending[WAGONS];       // a pick waiting for the knob's rest: the type, or NO_PICK
static volatile u32 pending_ms[WAGONS];
static volatile i32 turn_knob = -1, turn_move;
static volatile u32 turn_ms;
static volatile i32 pressed[WAGONS], press_shift[WAGONS], hold_armed[WAGONS], acted[WAGONS], swallow[WAGONS];
static volatile i32 down_wagon[WAGONS];                           // the wagon under each physical knob when it went down: its release
static volatile u32 press_ms[WAGONS], last_turn_ms[WAGONS];
static volatile u32 random_asked;          // a bit a knob: shift and a tap asked for random values (the frame calls stock)
static volatile u32 changes, keys, turns, holds, taps, moves;
static volatile u32 turns_by[WAGONS];      // turns by knob, 1st to 4th from the left (the log)
static const char* const NTH[WAGONS] = { "1st", "2nd", "3rd", "4th" };
static volatile u32 flash_until, refusals;
static volatile i32 refused_knob = -1, refused_type = -1;
static void* volatile document;            // this pack's own page: the values, or the train where the base has no screen

static u32 cycles() { u32 c; asm volatile("%0 = CYCLES;" : "=d"(c)); return c; }
static inline i32 sat_add(i32 a, i32 b) { const i32 s = (i32)((u32)a + (u32)b); return ((a ^ s) & (b ^ s)) < 0 ? (a < 0 ? (i32)0x80000000 : 0x7fffffff) : s; }
static inline i32 sat_sub(i32 a, i32 b) { const i32 s = (i32)((u32)a - (u32)b); return ((a ^ b) & (a ^ s)) < 0 ? (a < 0 ? (i32)0x80000000 : 0x7fffffff) : s; }
static int knob_at(int t, int p) { return (int)((order_word[t] >> (8 * p)) & 3u); }
static int position_of(int t, int k) { for (int p = 0; p < WAGONS; ++p) if (knob_at(t, p) == k) return p; return k; }
static const u32 ORDER_PLAIN = 0x03020100u;

// ---------------------------------------------------------------- the audio thread

static void plug_process(void* obj, int* left, int* right, void* ctx) {
    u32* o = (u32*)obj;
    ((const Op1fWagon*)o[1])->process((void*)o[2], left, right, (const volatile unsigned*)ctx);
}
static void plug_init(void* obj, int) {
    u32* o = (u32*)obj;
    const Op1fWagon* w = (const Op1fWagon*)o[1];
    if (w->init) w->init((void*)o[2]);
}
static const struct { void* none[2]; ProcessFn process; InitFn init; } PLUG_TABLE = { { 0, 0 }, plug_process, plug_init };

// One track's train on its buffer (64 left words, then 64 right) in place, and what it changed into the tape's sums.
static void run_train(int t, i32* L, u32 mask) {
    if (((mask >> (t * WAGONS)) & 0xfu) == 0) return;
    i32* R = L + BLOCK;
    static i32 dry[TRACK_WORDS];                                  // one audio thread: kept off its stack
    for (int i = 0; i < TRACK_WORDS; ++i) dry[i] = L[i];
    u32 t0 = cycles();
    int ran = 0;
    u32 order = order_word[t];
    for (int p = 0; p < WAGONS; ++p) {
        int k = (int)((order >> (8 * p)) & 3u);
        Live* l = &live[t][k];
        void* obj = l->obj;
        if (obj == 0 || !wagons[t][k].coupled) continue;
        ProcessFn process = (ProcessFn)(*(u32**)obj)[2];
        int stock = *(void**)obj != (const void*)&PLUG_TABLE;      // one of the firmware's: it leaves its levels where the instrument's effect does
        u32 kept[LEVEL_WORDS];
        if (stock) tt_levels_in(FX_LEVELS, l->levels, kept);
        if (l->delay) {
            u32 saved = DELAY_TABLE[0];
            DELAY_TABLE[0] = (u32)l->region;
            process(obj, L, R, (void*)wagons[t][k].params);
            DELAY_TABLE[0] = saved;
        } else if (l->type == TYPE_MOTHER) {                      // its region through fx train's word, as fx train does
            u32 saved = op1f_mother_base;
            op1f_mother_base = (u32)l->region;
            process(obj, L, R, (void*)wagons[t][k].params);
            op1f_mother_base = saved;
        } else {
            process(obj, L, R, (void*)wagons[t][k].params);
        }
        if (stock) tt_levels_out(FX_LEVELS, l->levels, kept);
        ran = 1;
    }
    if (!ran) return;
    for (int i = 0; i < BLOCK; ++i) {
        SUM_LEFT[i] = sat_add(SUM_LEFT[i], sat_sub(L[i], dry[i]));
        SUM_RIGHT[i] = sat_add(SUM_RIGHT[i], sat_sub(R[i], dry[BLOCK + i]));
    }
    u32 dt = cycles() - t0;
    if (dt > cycles_max[t]) cycles_max[t] = dt;
}

static void note_peak(const i32* x) {                            // the shown track's level, for the train's motion
    u32 most = peak;
    for (int i = 0; i < TRACK_WORDS; ++i) { u32 a = (u32)(x[i] < 0 ? -x[i] : x[i]); if (a > most) most = a; }
    peak = most;
}

// Tracks 1-4's trains on the firmware's per-track buffers. Offered to 8 tracks, which calls it at the start of its own
// function at the mixer's call.
extern "C" void op1f_tapetrain_block() asm("op1f_tapetrain_block");
extern "C" void op1f_tapetrain_block() {
    ++blocks;
    u32 mask = any_live;
    int shown = page_track;
    if ((mask & 0xffffu) == 0 && (shown < 0 || shown >= STOCK_TRACKS)) return;
    i32* out = STOCK_TRACK_OUTPUT(0);
    if (out == 0) return;
    if (shown >= 0 && shown < STOCK_TRACKS) note_peak(out + shown * TRACK_WORDS);
    if ((mask & 0xffffu) == 0) return;
    for (int t = 0; t < STOCK_TRACKS; ++t) run_train(t, out + t * TRACK_WORDS, mask);
    ++blocks_run;
}

// Tracks 5-8's trains, offered to 8 tracks (9 or later), which has no per-track buffer of the firmware for them: it
// calls this before the tape mixer with each track's share of the sums it just made (op1f_mixer_ext in
// module/build_b_play.cpp), 128 words a track (64 left, 64 right) for tracks 5 to 8, zeros for a silent one.
extern "C" void op1f_tapetrain_ext_block(i32* out) asm("op1f_tapetrain_ext_block");
extern "C" void op1f_tapetrain_ext_block(i32* out) {
    u32 mask = any_live >> 16;                                     // tracks 5-8's bits, as bit 0 = track 5's 1st knob
    int shown = page_track;
    if (shown >= STOCK_TRACKS && shown < TRACKS) note_peak(out + (shown - STOCK_TRACKS) * TRACK_WORDS);
    if (mask == 0) return;
    for (int t = STOCK_TRACKS; t < TRACKS; ++t) run_train(t, out + (t - STOCK_TRACKS) * TRACK_WORDS, any_live);
    ++blocks_run;
}

// Stands at the driver's call of the tape mixer while 8 tracks is away.
extern "C" void op1f_tt_mixer(int speed, void* state) asm("op1f_tt_mixer");
extern "C" void op1f_tt_mixer(int speed, void* state) {
    op1f_tapetrain_block();
    STOCK_MIXER(speed, state);
}

// ---------------------------------------------------------------- the plate

// The wagon whose plate is up, or 0: only in the mixer, only one of the firmware's effects.
static const Wagon* plate_wagon(int* track, int* knob) {
    int k = plate_knob, t = page_track;
    if (plate_screen == 0 || k < 0 || k >= WAGONS || t < 0 || t >= TRACKS || CURRENT_MODE != (u32)MODE_MIXER) return 0;
    if ((u32)wagons[t][k].type >= (u32)TYPES) return 0;
    *track = t;
    *knob = k;
    return &wagons[t][k];
}

// The word 0x8400f2c8, the mixer controller's "which screen": the plate's while one is up. Called by the firmware's
// screen request, maybe with interrupts masked: it reads words and calls the firmware's function, nothing else.
extern "C" int op1f_tt_master_screen(void* self) asm("op1f_tt_master_screen");
extern "C" int op1f_tt_master_screen(void* self) {
    int t, k;
    if (plate_wagon(&t, &k)) { ++plate_asks; return (int)plate_screen; }
    return STOCK_MASTER_SCREEN(self);
}

// Behind the firmware's 0x8d5156d0 (build_t_tape_plate.s): its list of eight numbers, an effect's values from 0 to 1.
// While a plate is up they are the wagon's: each value's place between its row's lowest and highest. Display thread.
struct FloatList { u32 first; u32* begin; u32* end; };
extern "C" FloatList* op1f_tt_plate_values(FloatList* list) asm("op1f_tt_plate_values");
extern "C" FloatList* op1f_tt_plate_values(FloatList* list) {
    int t, k;
    const Wagon* w = plate_wagon(&t, &k);
    if (w == 0 || list == 0 || list->begin == 0) return list;
    const short* row = (const short*)(FX_ROWS + 48u * (u32)w->type);
    u32 n = (u32)(list->end - list->begin);
    if (n > (u32)PARAMS) n = PARAMS;
    for (u32 i = 0; i < n; ++i, row += 3) {
        int width = tt_width(row);
        list->begin[i] = width > 0 ? STOCK_FLOAT_DIV(STOCK_INT_TO_FLOAT(tt_place(row, w->params[i])), STOCK_INT_TO_FLOAT(width)) : 0u;
    }
    ++plate_draws;
    return list;
}

// Behind the firmware's 0x8d5154e8(count): the effect's levels, half-words over 32768. While a plate is up, the wagon's.
extern "C" FloatList* op1f_tt_plate_levels(FloatList* list, int count) asm("op1f_tt_plate_levels");
extern "C" FloatList* op1f_tt_plate_levels(FloatList* list, int count) {
    int t, k;
    if (plate_wagon(&t, &k) == 0 || list == 0 || list->begin == 0) return list;
    int n = (int)(list->end - list->begin);
    if (n > count) n = count;
    if (n > LEVEL_WORDS * 2) n = LEVEL_WORDS * 2;
    for (int i = 0; i < n; ++i) {
        u32 word = live[t][k].levels[i >> 1];
        list->begin[i] = STOCK_FLOAT_DIV(STOCK_INT_TO_FLOAT((int)(short)(i & 1 ? word >> 16 : word)), 0x47000000u);   // 32768.0
    }
    return list;
}

// A value of one of the firmware's effects held to its row (a tape's file may carry what tape train 4's page wrote).
static u32 held(int type, int i, u32 value) {
    if ((u32)type >= (u32)TYPES || i >= 4) return value;
    return tt_held((const short*)(FX_ROWS + 48u * (u32)type + 6u * (u32)i), value);
}

// ---------------------------------------------------------------- shared by the threads

static u32 total_cost(int except_t, int except_k, int with_type) {
    u32 sum = 0;
    for (int t = 0, n = tracks_here(); t < n; ++t)
        for (int k = 0; k < WAGONS; ++k) {
            int mine = t == except_t && k == except_k;                // the slot asked about counts coupled, with that type
            int type = mine ? with_type : wagons[t][k].type;
            if (type >= 0 && (mine || wagons[t][k].coupled)) sum += cost_of(type);
        }
    return sum;
}

static void refuse(int k, int type, u32 ms) {
    refused_knob = k;
    refused_type = type;
    flash_until = ms + FLASH_MS;
    ++refusals;
}

// ---------------------------------------------------------------- the key thread

static int pick_index(int type) {
    for (int i = 0; i < STOCK_PICKS; ++i) if (PICKS[i] == type) return i;
    if (type >= TYPES && type < ALL_TYPES) return STOCK_PICKS + (type - TYPES);
    return 0;
}
static int pick_type(int index) { return index < STOCK_PICKS ? PICKS[index] : TYPES + (index - STOCK_PICKS); }

static volatile u32 skipped;                                     // picks passed over on a turn: over the room
static int step_pick(int track, int knob, int type, int by) {   // the next known type that way that fits the room, none included
    int count = STOCK_PICKS + PLUGS, i = pick_index(type);
    int dir = by > 0 ? 1 : -1, steps = by > 0 ? by : -by;
    while (steps-- > 0) {
        for (int n = 0; n < count; ++n) {
            i += dir;
            if (i < 0) i = count - 1;
            if (i >= count) i = 0;
            int ty = pick_type(i);
            if (ty == NONE) break;
            if (!known(ty)) continue;
            if (total_cost(track, knob, ty) > (u32)CEILING_CYCLES) { ++skipped; continue; }   // over the room: passed over, the knob goes on
            break;
        }
    }
    return pick_type(i);
}

static void show_train() {                                      // the train screen, or this pack's own page where the base has none
    values_knob = -1;
    if (&op1f_train_page_open != 0 && op1f_train_page_open(&op1f_card_tape_train)) { own_page = 0; return; }
    own_page = 1;
    if (document) op1f_page_open(&op1f_card_tape_train, document);
}

static void move_wagon(int t, int k, int by) {                  // one place left or right, as fx train's shift and a turn
    int p = position_of(t, k), q = p + (by > 0 ? 1 : -1);
    if (q < 0 || q >= WAGONS) return;
    u32 w = order_word[t];
    u32 a = (w >> (8 * p)) & 0xffu, b = (w >> (8 * q)) & 0xffu;
    w &= ~((0xffu << (8 * p)) | (0xffu << (8 * q)));
    order_word[t] = w | (a << (8 * q)) | (b << (8 * p));
    ++moves;
    ++changes;
}

static void tap(int t, int k, int shifted) {
    ++taps;
    int type = wagons[t][k].type;
    if (shifted) { if (type >= 0 && type < TYPES) random_asked |= 1u << k; return; }
    if (const Op1fWagon* w = wagon_of(type)) { if (w->page) { away = 1; w->page(wagons[t][k].params); } return; }   // its own page, the values of this wagon; the mixer key or the 1st knob's click comes back
    if (type >= 0 && type < TYPES) {                              // one of the firmware's: its own screen with this wagon's values
        u32 number = (u32)STOCK_FX_SCREEN(type);
        u32* screens = STOCK_SCREENS();
        if (number >= 1 && number <= (u32)LAST_SCREEN && screens && screens[number]) {
            plate_knob = k;
            plate_screen = number;
            asm volatile("" ::: "memory");                           // the plate before the page goes: the base asks for the screen when it closes the page
            ++plate_opens;
            op1f_page_close(&op1f_card_tape_train);
            return;
        }
        ++plate_none;
    }
    if (type >= 0 && document) { values_knob = k; op1f_page_open(&op1f_card_tape_train, document); }
}

extern "C" int tt_input(const Op1fInput* e) OP1F_NAMED("tt_input");
extern "C" int tt_input(const Op1fInput* e) {
    if (e->bytes < (u32)INPUT_LEVEL_2) return 0;
    u32 now = op1f_ms();
    int click = e->key >= (u32)KEY_CLICK_1 && e->key <= (u32)KEY_CLICK_4 ? (int)(e->key - KEY_CLICK_1) : -1;
    int press = e->key >= (u32)KEY_PRESS_1 && e->key <= (u32)KEY_PRESS_4 ? (int)(e->key - KEY_PRESS_1) : -1;
    if (e->what == (u32)OP1F_UP) {                                                // the up of a key whose down this pack took
        if (press >= 0) pressed[down_wagon[press]] = 0;                          // the wagon it went down on, moved or not (review)
        return 1;
    }
    if (plate_screen != 0 && e->mode == (u32)MODE_MIXER) {                        // the plate is up (our page closed, or closing at the next frame): its knobs and the way back
        int t = page_track, k = plate_knob;
        if (t < 0 || t >= TRACKS || k < 0 || k >= WAGONS) { plate_screen = 0; plate_knob = -1; return 0; }
        if (e->what == (u32)OP1F_TURN && e->key < (u32)WAGONS) {                  // the firmware's own knob law, on this wagon's word
            int type = wagons[t][k].type;
            if ((u32)type < (u32)TYPES)
                STOCK_KNOB(e->shift ? (int)(short)e->turn >> 4 : e->turn, (const short*)(FX_ROWS + 48u * (u32)type + 6u * e->key), &wagons[t][k].params[e->key], 0);
            ++plate_turns;
            ++changes;
            return 1;
        }
        if (press >= 0) return 1;                                                 // a knob pressed: nothing, and not the firmware's
        if (click >= 0 || ((e->what == (u32)OP1F_DOWN || e->what == (u32)OP1F_DOWN_SHIFT) && e->key == (u32)KEY_MIXER)) {
            plate_screen = 0;                                                     // a click or the mixer key: back to the train
            plate_knob = -1;
            ++keys;
            show_train();
            return 1;
        }
        if ((e->what == (u32)OP1F_DOWN || e->what == (u32)OP1F_DOWN_SHIFT) && e->key >= (u32)KEY_T1 && e->key <= (u32)KEY_T4) {
            plate_screen = 0;                                                     // a key under the screen: the firmware's page, which it asks for after the key
            plate_knob = -1;
        }
        return 0;
    }
    if (!e->mine && away && e->mode == (u32)MODE_MIXER && e->screen == (u32)PAGE_SCREEN &&
        ((e->what == (u32)OP1F_DOWN && e->key == (u32)KEY_MIXER) || ((e->what == (u32)OP1F_DOWN || e->what == (u32)OP1F_DOWN_SHIFT) && e->key == (u32)KEY_CLICK_1))) {
        away = 0;                                                                 // another pack's wagon page (it leaves the mixer key and the 1st knob's click alone): back to the train, as a click closes a plate
        ++backs;
        ++keys;
        show_train();
        return 1;
    }
    if (!e->mine) {                                                               // on the mixer: shift and the Nth knob's click
        if (e->mode != (u32)MODE_MIXER || e->what != (u32)OP1F_DOWN_SHIFT || click < 0) return 0;
        page_track = click + (&op1f_mixer_page != 0 && op1f_mixer_page ? STOCK_TRACKS : 0);   // the mixer key held: 8 tracks' page of tracks 5-8
        for (int k = 0; k < WAGONS; ++k) { pending[k] = NO_PICK; pressed[k] = 0; swallow[k] = 0; }
        turn_knob = -1;
        ++keys;
        show_train();
        return 1;
    }
    int t = page_track;
    if (t < 0 || t >= TRACKS) return 0;
    int ed = values_knob;
    const int raw_press = press;
    if (ed < 0) {                                                                 // on the train a knob acts on the wagon drawn above it, moved or not
        if (click >= 0) click = knob_at(t, click);                               // (hw 2026-11-21: after a move the 3rd knob turned the 4th wagon)
        if (press >= 0) press = knob_at(t, press);
    }
    if (raw_press >= 0 && e->what != (u32)OP1F_UP) down_wagon[raw_press] = press;  // the release clears this one
    if (e->what == (u32)OP1F_TURN && e->key < (u32)WAGONS) {                      // every knob is the page's
        int k = ed < 0 ? knob_at(t, (int)e->key) : (int)e->key, by = e->turn >> 10;
        // a move: the same knob, on the same track, carries its wagon while it keeps turning (600 ms); a plain turn of it in
        // the window (shift let go early) is swallowed (review). Before the bookkeeping below, so it lands on that wagon.
        static int carry, carry_pos, carry_track; static u32 carry_ms;          // wagon + 1 (0 none)
        const int carrying = ed < 0 && carry && carry_pos == (int)e->key && carry_track == t && now - carry_ms < 600u;
        if (carrying && !e->shift) return 1;
        if (ed < 0 && e->shift) { if (carrying) k = carry - 1; carry = k + 1; carry_pos = (int)e->key; carry_track = t; carry_ms = now; }
        ++turns;
        ++turns_by[k];
        last_turn_ms[k] = now;
        if (pressed[k]) acted[k] = 1;                                             // a turn while pressed is no hold
        if (by == 0) return 1;
        if (ed >= 0) {                                                            // the values page: knob k turns value k, 1/32 a step
            int v = (int)(wagons[t][ed].params[k] >> 16) + by * 1024;
            v = v < 0 ? 0 : v > 32767 ? 32767 : v;
            wagons[t][ed].params[k] = (u32)v << 16;
            ++changes;
            return 1;
        }
        if (e->shift) { move_wagon(t, k, by); turn_move = 1; }
        else {
            int from = pending[k] != NO_PICK ? pending[k] : wagons[t][k].type;
            pending[k] = step_pick(t, k, from, by);
            pending_ms[k] = now;
            turn_move = 0;
        }
        turn_knob = k;
        turn_ms = now;
        return 1;
    }
    if (e->what == (u32)OP1F_DOWN && e->key == (u32)KEY_MIXER) {                  // the mixer key: from the values back to the train, from the train out
        ++keys;
        if (ed >= 0) show_train();
        else op1f_page_close(&op1f_card_tape_train);
        return 1;
    }
    if (press >= 0) {                                                             // a press: a hold when it stays 400 ms with no turn
        swallow[press] = 0;                                                       // a new press: a hold's click that never came (a turn after the hold) is forgotten
        if (ed < 0) {
            pressed[press] = 1;
            press_ms[press] = now;
            press_shift[press] = e->what == (u32)OP1F_DOWN_SHIFT;
            hold_armed[press] = now - last_turn_ms[press] >= (u32)CLEAN_MS;
            acted[press] = 0;
        }
        return 1;
    }
    if (click >= 0) {
        ++keys;
        if (swallow[click]) { swallow[click] = 0; return 1; }                    // the click that ends a hold
        if (ed >= 0) show_train();
        else tap(t, click, e->what == (u32)OP1F_DOWN_SHIFT);
        return 1;
    }
    return 0;
}

// ---------------------------------------------------------------- the display thread

static struct {
    u32 asked, built, regions, region_refusals, saves, save_failures, loads, picks, randoms, resets, views;
    int tape;                              // the tape whose trains are in `wagons`, or -2 before the first look
    u32 changes_seen, changed_ms, saved_changes;
    u32 shown;                             // this pack's page was shown at the last frame
    u32 view_sig;                          // what the view last handed the base (the log says it once a change)
    int values_seen;                       // the values page's wagon at the last frame, -1 for the train
    u32 plate_seen, plate_up;              // the plate's screen number at the last frame; its "is up" line was written
    int away_seen;
    u32 blocks_seen, run_seen;
    int countdown;
    u32 frames;
    char text[FILE_ROOM];
    char line[LINE_ROOM];
    QuietGate quiet;
} st;

static char* put(char* p, const char* s) { while (*s) *p++ = *s++; *p = 0; return p; }
static char* put_num(char* p, u32 v) {                          // the digits by subtraction: nothing is divided
    static const u32 TEN[] = { 1000000000u, 100000000u, 10000000u, 1000000u, 100000u, 10000u, 1000u, 100u, 10u, 1u };
    int started = 0;
    for (int i = 0; i < 10; ++i) { char c = '0'; while (v >= TEN[i]) { v -= TEN[i]; ++c; } if (c != '0' || started || i == 9) { *p++ = c; started = 1; } }
    *p = 0;
    return p;
}
static u32 percent(u32 part, u32 whole) {                       // part * 100 / whole by subtraction (at most 255)
    u32 n = part * 100u, q = 0;
    for (u32 step = whole << 7, bit = 128; bit; step >>= 1, bit >>= 1) if (n >= step) { n -= step; q += bit; }
    return q;
}

static void defaults(int t, int k, int type) {
    const Op1fWagon* plug = wagon_of(type);
    for (int i = 0; i < PARAMS; ++i) wagons[t][k].params[i] = type < 0 ? 0u : (u32)(plug ? plug->defaults[i] : DEFAULTS[type][i]) << 16;
}

static void set_type(int t, int k, int type) {
    wagons[t][k].type = type;
    wagons[t][k].coupled = 1;
    defaults(t, k, type);
}

// A region for a slot: one that a wagon no longer needing it left (its instance does not touch it), else a new one
// while there are fewer than REGION_CAP. 0 when neither.
static u8* region_for(int t, int k) {
    for (int tt = 0; tt < TRACKS; ++tt)
        for (int kk = 0; kk < WAGONS; ++kk) {
            Live* o = &live[tt][kk];
            if (o->region == 0 || (tt == t && kk == k) || o->left == st.frames || needs_region(o->type) || needs_region(wagons[tt][kk].type)) continue;
            u8* r = o->region;
            o->region = 0;
            return r;
        }
    if (st.regions >= (u32)REGION_CAP) return 0;
    u8* r = (u8*)STOCK_HEAP_MALLOC(0, REGION_BYTES + 32);
    if (r == 0) return 0;
    ++st.regions;
    return (u8*)(((u32)r + 31u) & ~31u);
}
static int region_free() {                                       // a pick of a region's wagon has a region to go to
    if (st.regions < (u32)REGION_CAP) return 1;
    for (int tt = 0; tt < TRACKS; ++tt)
        for (int kk = 0; kk < WAGONS; ++kk)
            if (live[tt][kk].region && live[tt][kk].left != st.frames && !needs_region(live[tt][kk].type) && !needs_region(wagons[tt][kk].type)) return 1;
    return 0;
}

// An instance of the wagon's type in the spare buffer, published; a slot that still runs one is unpublished this
// frame and built at the next, when the audio thread has left the old one (a frame is 17 ms, a block 1.45 ms).
static void sync_live(int t, int k) {
    Live* l = &live[t][k];
    int type = wagons[t][k].type;
    if (!known(type)) type = NONE;
    if (l->type == type && (type == NONE || l->obj)) return;
    u32 bit = 1u << (t * WAGONS + k);
    if (l->obj) { any_live &= ~bit; l->obj = 0; l->type = NONE; l->left = st.frames; return; }
    l->type = NONE;
    if (type == NONE) return;
    if (needs_region(type)) {
        if (l->region == 0) {
            l->region = region_for(t, k);
            if (l->region == 0) { ++st.region_refusals; wagons[t][k].type = NONE; return; }
        }
        u32* r = (u32*)l->region;
        for (u32 i = 0, n = (region_bytes(type) + 3u) >> 2; i < n; ++i) r[i] = 0;
        if (type == TYPE_MOTHER) ((RegionCtorFn)MOTHER_REGION_CTOR)(l->region);
    }
    u32 which = l->which ^ 1u;
    u32* buf = l->buf[which];
    for (int i = 0; i < OBJECT_BYTES / 4; ++i) buf[i] = 0;
    if (const Op1fWagon* w = wagon_of(type)) { buf[0] = (u32)&PLUG_TABLE; buf[1] = (u32)w; buf[2] = (u32)l->region; }
    else ((CtorFn)CTOR[type])(buf);
    ((InitFn)(*(u32**)buf)[3])(buf, 0);
    l->which = which;
    l->type = type;
    l->delay = type == TYPE_DELAY;
    asm volatile("" ::: "memory");                               // the region and the kind before the pointer
    l->obj = buf;
    any_live |= bit;
    ++st.built;
    op1f_log(3, LOG_FILE, 1, "tape train: track %d wagon %d carries %s (%u cycles a block at most)", t + 1, k + 1, name_of(type), cost_of(type));
}

// The file of a tape: "tape<N>.txt" in the private folder: a line that names the format, the order of each track's
// wagons that is not the plain one ("order <track> <knob at 1> .. <knob at 4>", knobs from 1), and a line a wagon
// that carries something: "<track> <wagon> <name> <on 1 or 0> <eight values>".
static char* file_name(char* out, int tape) { return put(put_num(put(out, "tape"), (u32)(tape + 1)), ".txt"); }

static void save(int tape) {
    char* p = put(st.text, "op1f tape train 1\n");
    for (int t = 0; t < TRACKS; ++t) {
        if (order_word[t] != ORDER_PLAIN) {
            p = put_num(put(p, "order "), (u32)t + 1);
            for (int q = 0; q < WAGONS; ++q) { p = put(p, " "); p = put_num(p, (u32)knob_at(t, q) + 1); }
            p = put(p, "\n");
        }
        for (int k = 0; k < WAGONS; ++k) {
            const Wagon& w = wagons[t][k];
            if (w.type < 0) continue;
            p = put_num(p, (u32)t + 1); p = put(p, " "); p = put_num(p, (u32)k + 1); p = put(p, " ");
            p = put(p, name_of(w.type)); p = put(p, w.coupled ? " 1" : " 0");
            for (int i = 0; i < PARAMS; ++i) { p = put(p, " "); p = put_num(p, w.params[i] >> 16); }
            p = put(p, "\n");
        }
    }
    char name[16];
    file_name(name, tape);
    u32 bytes = (u32)(p - st.text);
    int answer = op1f_write(&op1f_card_tape_train, 0, name, st.text, bytes);
    if (answer == (int)bytes) { ++st.saves; st.saved_changes = st.changes_seen; }
    else if (answer != OP1F_NOT_NOW) { ++st.save_failures; st.saved_changes = st.changes_seen; }   // the base's line says why; not again until the next change
}

static int same_word(const char* a, const char* b) { while (*b) if (*a++ != *b++) return 0; return *a == ' ' || *a == '\n' || *a == 0; }

static void load(int tape) {
    for (int t = 0; t < TRACKS; ++t) { order_word[t] = ORDER_PLAIN; for (int k = 0; k < WAGONS; ++k) set_type(t, k, NONE); }
    if (tape < 0) return;
    char name[16];
    file_name(name, tape);
    int got = op1f_read(&op1f_card_tape_train, 0, name, st.text, FILE_ROOM - 1);
    if (got <= 0) return;
    st.text[got] = 0;
    ++st.loads;
    const char* p = st.text;
    while (*p && *p != '\n') ++p;                                 // the format's line
    while (*p) {
        while (*p == '\n' || *p == ' ') ++p;
        u32 n[2 + 1 + PARAMS];
        const char* word = 0;
        int count = 0, is_order = same_word(p, "order");
        if (is_order) p += 5;
        while (*p && *p != '\n') {
            if (*p == ' ') { ++p; continue; }
            if (count == 2 && !word && !is_order) { word = p; while (*p && *p != ' ' && *p != '\n') ++p; }
            else if (*p >= '0' && *p <= '9') { u32 v = 0; while (*p >= '0' && *p <= '9') v = v * 10u + (u32)(*p++ - '0'); if (count < 2 + 1 + PARAMS) n[count++] = v; }
            else ++p;
        }
        if (is_order) {                                           // a track and four knobs, each once
            if (count != 1 + WAGONS || n[0] < 1 || n[0] > TRACKS) continue;
            u32 w = 0, seen = 0;
            for (int q = 0; q < WAGONS; ++q) { u32 k = n[1 + q] - 1u; if (k >= (u32)WAGONS) break; seen |= 1u << k; w |= k << (8 * q); }
            if (seen == 0xfu) order_word[n[0] - 1] = w;
            continue;
        }
        if (count != 2 + 1 + PARAMS || !word || n[0] < 1 || n[0] > TRACKS || n[1] < 1 || n[1] > WAGONS) continue;
        int type = NONE;
        for (int ty = 0; ty < ALL_TYPES; ++ty) if (known(ty) && same_word(word, name_of(ty))) { type = ty; break; }
        if (type == NONE) continue;                               // a wagon whose pack is away: the slot stays empty
        Wagon& w = wagons[n[0] - 1][n[1] - 1];
        w.type = type;
        w.coupled = n[2] != 0;
        for (int i = 0; i < PARAMS; ++i) w.params[i] = held(type, i, n[3 + i] > 32767u ? 32767u : n[3 + i]) << 16;
    }
}

// The view the base's train unit dresses the train screen from, in the mixer, as fx train's op1f_chain_view.
extern "C" void op1f_tapetrain_view(Op1fChainView* out) asm("op1f_tapetrain_view");
extern "C" void op1f_tapetrain_view(Op1fChainView* out) {
    int t = page_track;
    u32 ms = op1f_ms();
    ++st.views;
    out->open = st.shown && values_knob < 0 && !own_page && t >= 0 && t < TRACKS;
    out->known = 1;
    out->slot = t < 0 ? 0 : t;
    if (t < 0 || t >= TRACKS) t = 0;
    for (int p = 0; p < WAGONS; ++p) out->order[p] = knob_at(t, p);
    for (int k = 0; k < WAGONS; ++k) {
        int type = pending[k] != NO_PICK ? pending[k] : wagons[t][k].type;   // the label at once, the instance at the rest
        out->type[k] = known(type) ? type : -1;
        out->coupled[k] = wagons[t][k].coupled;
    }
    out->mirror = -1;                                              // no effect slot of the firmware's on a tape track: no lamp
    out->full = ms < flash_until;
    out->refused_knob = out->full ? refused_knob : -1;
    out->refused_type = out->full ? refused_type : -1;
    out->cost_percent = (int)percent(total_cost(-1, -1, NONE), CEILING_CYCLES);
    out->turn_knob = turn_knob;
    out->turn_age = (int)((ms - turn_ms) >> 4);                    // frames, near enough (a frame is some 17 ms)
    out->turn_move = turn_move;
    out->bypassed = 0;
    out->peak = peak;
    peak = 0;
    u32 sig = quiet_mix(quiet_start(), (u32)out->open);
    sig = quiet_mix(sig, (u32)out->slot);
    for (int k = 0; k < WAGONS; ++k) { sig = quiet_mix(sig, (u32)out->type[k]); sig = quiet_mix(sig, (u32)out->coupled[k]); sig = quiet_mix(sig, (u32)out->order[k]); }
    if (sig != st.view_sig) {                                      // what the screen draws, once a change
        st.view_sig = sig;
        op1f_log(3, LOG_FILE, 6, "tape train view: open %d, track %d; by knob: 1st %s %s, 2nd %s %s, 3rd %s %s, 4th %s %s; order %d%d%d%d; room %d%%",
                 out->open, out->slot + 1,
                 name_of(out->type[0]), out->coupled[0] ? "on" : "parked", name_of(out->type[1]), out->coupled[1] ? "on" : "parked",
                 name_of(out->type[2]), out->coupled[2] ? "on" : "parked", name_of(out->type[3]), out->coupled[3] ? "on" : "parked",
                 out->order[0] + 1, out->order[1] + 1, out->order[2] + 1, out->order[3] + 1, out->cost_percent);
    }
}

// This pack's own page: the values of one of the firmware's effects, or the whole train in words where the base has no
// train screen.
static void dress(void* d, int t) {
    static const char* const NUM[WAGONS] = { "tt_num1", "tt_num2", "tt_num3", "tt_num4" };
    static const char* const NAME[WAGONS] = { "tt_name1", "tt_name2", "tt_name3", "tt_name4" };
    static const char* const VAL[WAGONS] = { "tt_val1", "tt_val2", "tt_val3", "tt_val4" };
    int ed = values_knob;
    char* p = put(put_num(put(st.line, "track "), (u32)t + 1), ed >= 0 ? ": values of " : ": tape train");
    if (ed >= 0) put(p, name_of(wagons[t][ed].type));
    op1f_text(d, "tt_title", st.line, 340);
    if (op1f_ms() < flash_until) put(st.line, "full");
    else put(put_num(st.line, percent(total_cost(-1, -1, NONE), CEILING_CYCLES)), "%");   // the room used; 96 px hold some 7 letters
    op1f_text(d, "tt_cost", st.line, 96);
    for (int q = 0; q < WAGONS; ++q) {
        int k = ed >= 0 ? q : knob_at(t, q);                        // the train in its order; the values by knob
        const Wagon& w = wagons[t][k];
        put_num(st.line, (u32)k + 1);
        op1f_text(d, NUM[q], st.line, 90);
        if (ed >= 0) {
            int ty = wagons[t][ed].type;
            const char* stock = ty >= 0 && ty < TYPES ? *(const char* const*)(FX_PARAM_NAMES + 16u * (u32)ty + 4u * (u32)k) : 0;
            if (stock && *stock) put(st.line, stock);              // stock's own name of the value, as its effect page shows it
            else put_num(put(st.line, "value "), (u32)k + 1);
            op1f_text(d, NAME[q], st.line, 90);
            put(put_num(st.line, percent(wagons[t][ed].params[k] >> 16, 32767)), "%");
        } else {
            op1f_text(d, NAME[q], name_of(pending[k] != NO_PICK ? pending[k] : w.type), 90);
            put(st.line, w.type < 0 ? "" : w.coupled ? "on" : "parked");
        }
        op1f_text(d, VAL[q], st.line, 100);
    }
    op1f_text(d, "tt_hint", ed >= 0 ? "turn: value   click: train" : "turn pick  hold park  click edit", 440);   // 440 px hold some 32 letters
}

extern "C" void tt_frame(const Op1fFrame* now) OP1F_NAMED("tt_frame");
extern "C" void tt_frame(const Op1fFrame* now) {
    if (now->bytes < (u32)FRAME_LEVEL_3) return;
    ++st.frames;
    if (!st.asked) {
        st.asked = 1;
        st.values_seen = -1;
        st.tape = -2;
        for (int k = 0; k < WAGONS; ++k) pending[k] = NO_PICK;
        for (int t = 0; t < TRACKS; ++t) { order_word[t] = ORDER_PLAIN; for (int k = 0; k < WAGONS; ++k) { live[t][k].type = NONE; set_type(t, k, NONE); } }   // zeroed data reads as the type 0, the delay
        document = op1f_picture(&op1f_card_tape_train, "tapetrain.svg");
        op1f_log(3, LOG_FILE, 2, "tape train: own page %s, the train screen %s; shift and a knob's click on the mixer opens a track's train",
                 document ? "made" : "NOT made", &op1f_train_page_open != 0 ? "offered by the base" : "not offered (an older base): the own page shows the train");
    }
    // tapeclone.pack (when there): TE cloned or deleted a tape - copy / empty our tape<N>.txt in our own folder (the base only
    // lets a pack touch its folder from its own frame), then read the mounted tape's trains again.
    { static unsigned tc_seen; if (&op1f_tapeclone_follow && op1f_tapeclone_follow(&op1f_card_tape_train, 0, &tc_seen) > 0) st.tape = -2; }
    int tape = STOCK_MOUNTED_TAPE();
    if (tape != st.tape && !now->disk) {                          // another tape: the old one's trains kept, the new one's read
        if (st.tape >= 0 && st.saved_changes != st.changes_seen) save(st.tape);
        load(tape);
        st.tape = tape;
        st.changes_seen = st.saved_changes = changes;
        op1f_log(3, LOG_FILE, 3, "tape train: tape %d mounted, %u cycles a block of %u for its trains", tape + 1, total_cost(-1, -1, NONE), (u32)CEILING_CYCLES);
    }
    int t = page_track;
    u32 ms = now->ms;
    if (values_knob != st.values_seen || away != st.away_seen) {
        op1f_log(3, LOG_FILE, 9, "tape train: %s; %s; %u keys, %u turns so far, %u back from another pack's page",
                 values_knob >= 0 ? "values page of the wagon on the knob" : "the train (no values page)",
                 away ? "another pack's wagon page is up: the mixer key or the 1st knob's click comes back" : "no other pack's page", keys, turns, backs);
        if (values_knob >= 0) op1f_log(3, LOG_FILE, 10, "tape train values page: track %d, %s knob, %s", t + 1, NTH[values_knob & 3], name_of(wagons[t < 0 ? 0 : t][values_knob & 3].type));
        st.values_seen = values_knob;
        st.away_seen = away;
    }
    u32 plate = plate_screen;
    if (plate != 0) {                                               // the plate ends with the mixer, under another pack's page, and with its effect
        int k = plate_knob;
        int type = t >= 0 && t < TRACKS && k >= 0 && k < WAGONS ? (int)wagons[t][k].type : NONE;
        if (now->mode != (u32)MODE_MIXER || (now->page != 0 && now->page != &op1f_card_tape_train) || (u32)type >= (u32)TYPES) { plate_screen = plate = 0; plate_knob = -1; }
    }
    if (plate != st.plate_seen) {
        if (plate != 0) op1f_log(3, LOG_FILE, 11, "tape train plate: track %d, %s knob, %s: the firmware's own screen %u asked for, with this wagon's values (%u plates so far, %u taps found no screen)",
                                 t + 1, NTH[plate_knob & 3], name_of(wagons[t < 0 ? 0 : t][plate_knob & 3].type), plate, plate_opens, plate_none);
        else op1f_log(3, LOG_FILE, 12, "tape train plate: closed; so far %u knob turns on plates, %u value lists filled, %u screen answers", plate_turns, plate_draws, plate_asks);
        st.plate_seen = plate;
        st.plate_up = 0;
    }
    if (plate != 0 && !st.plate_up && now->screen == plate && plate_draws != 0) {
        st.plate_up = 1;
        const Wagon& w = wagons[t][plate_knob & 3];
        op1f_log(3, LOG_FILE, 13, "tape train plate: screen %u is up and draws this wagon's values %u %u %u %u (%u lists filled, %u screen answers)",
                 plate, w.params[0] >> 16, w.params[1] >> 16, w.params[2] >> 16, w.params[3] >> 16, plate_draws, plate_asks);
    }
    u32 was_shown = st.shown;
    st.shown = now->page == &op1f_card_tape_train;
    if (st.shown != was_shown)
        op1f_log(3, LOG_FILE, 7, "tape train page: %s, track %d, %s; mode word %u, the base's train mode word %u; %u views so far",
                 st.shown ? "open" : "closed", t + 1, own_page ? "own page" : values_knob >= 0 ? "values page" : "the train screen",
                 now->mode, *(volatile u32*)0x84d21088u, st.views);
    if (st.shown && t >= 0 && t < TRACKS) {
        for (int k = 0; k < WAGONS; ++k) {
            int type = pending[k];                                 // a pick, once its knob rests
            if (type != NO_PICK && ms - pending_ms[k] >= (u32)REST_MS) {
                pending[k] = NO_PICK;
                int was = wagons[t][k].type;
                const char* result = "unchanged";
                if (type != was) {
                    if (type >= 0 && total_cost(t, k, type) > (u32)CEILING_CYCLES) { refuse(k, type, ms); result = "refused (room)"; }
                    else if (type >= 0 && needs_region(type) && live[t][k].region == 0 && !region_free()) { refuse(k, type, ms); result = "refused (memory)"; }
                    else { set_type(t, k, type); ++changes; ++st.picks; result = "carried"; }
                }
                op1f_log(3, LOG_FILE, 8, "tape train pick: track %d, %s knob: %s -> %s: %s (%u turns of that knob so far)",
                         t + 1, NTH[k], name_of(was), name_of(type), result, turns_by[k]);
            }
            if (pressed[k] && hold_armed[k] && !acted[k] && ms - press_ms[k] >= (u32)HOLD_MS) {   // a hold, while the knob is still down
                acted[k] = 1;
                swallow[k] = 1;
                ++holds;
                int ty = wagons[t][k].type;
                if (press_shift[k]) { if (ty >= 0) { defaults(t, k, ty); ++changes; ++st.resets; } }
                else if (ty >= 0) {
                    if (!wagons[t][k].coupled && total_cost(t, k, ty) > (u32)CEILING_CYCLES) refuse(k, ty, ms);
                    else { wagons[t][k].coupled = !wagons[t][k].coupled; ++changes; }
                }
            }
            if ((random_asked >> k) & 1u) {                        // shift and a tap: stock's own random values, as fx train's
                random_asked &= ~(1u << k);
                int ty = wagons[t][k].type;
                if (ty >= 0 && ty < TYPES) {
                    for (int i = 0; i < PARAMS; ++i) wagons[t][k].params[i] = (u32)(i < 4 ? (int)(short)STOCK_RANDOM_PARAM(ty, i, 0) : DEFAULTS[ty][i]) << 16;
                    ++changes;
                    ++st.randoms;
                }
            }
        }
    }
    for (int tt = 0, n = tracks_here(); tt < n; ++tt) for (int k = 0; k < WAGONS; ++k) sync_live(tt, k);   // tracks 5-8 only with 8 tracks there
    if (changes != st.changes_seen) { st.changes_seen = changes; st.changed_ms = ms; }
    if (st.tape >= 0 && st.saved_changes != st.changes_seen && !now->disk && (ms - st.changed_ms >= (u32)SAVE_MS || now->popup)) save(st.tape);
    void* d = document;
    if (d && st.shown && (values_knob >= 0 || own_page) && t >= 0 && t < TRACKS) dress(d, t);
    if (now->page == 0 || now->mode != (u32)MODE_MIXER) away = 0;   // the other pack's page is gone: the mixer key is the firmware's again
    if (!st.shown) { values_knob = -1; if (!away && (now->page != 0 || now->mode != (u32)MODE_MIXER)) page_track = -1; }

    int why = quiet_popup(&st.quiet, now->popup != 0);
    int period = --st.countdown <= 0;
    if (!period && !why) return;
    u32 m[TRACKS];
    for (int i = 0; i < TRACKS; ++i) { m[i] = cycles_max[i]; cycles_max[i] = 0; }
    if (period) {
        st.countdown = PERIOD_FRAMES;
        u32 s = quiet_mix(quiet_start(), (u32)st.tape);
        s = quiet_mix(s, st.built);
        s = quiet_mix(s, st.picks + refusals + holds + taps + moves);
        s = quiet_mix(s, st.saves + st.save_failures + st.loads);
        s = quiet_mix(s, keys);
        s = quiet_mix(s, blocks_run != st.run_seen);
        why |= quiet_period(&st.quiet, s, st.shown);
    }
    u32 b = blocks, r = blocks_run;
    u32 nb = b - st.blocks_seen, nr = r - st.run_seen;
    st.blocks_seen = b; st.run_seen = r;
    if (!why) return;
    op1f_log(3, LOG_FILE, 4, "tape train: tape %d, %u blocks (%u with a train) this period; longest train a block by track %u %u %u %u %u %u %u %u cycles; room used %u of %u",
             st.tape + 1, nb, nr, m[0], m[1], m[2], m[3], m[4], m[5], m[6], m[7], total_cost(-1, -1, NONE), (u32)CEILING_CYCLES);
    op1f_log(3, LOG_FILE, 5, "tape train: %u built, %u picks, %u refused, %u holds, %u taps, %u moves, %u random, %u reset; %u regions (%u refused); %u saves (%u failed), %u loads; %u views, %u keys, %u turns (by knob %u %u %u %u), %u passed over (room), %u back",
             st.built, st.picks, refusals, holds, taps, moves, st.randoms, st.resets, st.regions, st.region_refusals, st.saves, st.save_failures, st.loads, st.views, keys, turns, turns_by[0], turns_by[1], turns_by[2], turns_by[3], skipped, backs);
}
