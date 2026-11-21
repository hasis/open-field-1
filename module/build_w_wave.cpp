// Made for OS 1.7.3. The pack `tape wave`: the tape tracks' waveforms on the tape screen, one lane a track (4, or 8
// with the pack 8 tracks), with the loop's in and out marks; shift and the 4th knob's click switches between the
// waves and the classic screen. Nothing runs on the audio thread and no place of the firmware is changed: the pack
// reads what the tape already keeps in memory and draws over the frame the firmware has just drawn.
//
// Waves. The lanes stand in one band, x 48 to 435, from row 21 down to the last lane's bottom. While the waves show,
// the pack hides what the firmware draws under the band, so that the firmware leaves it black and does not spend a
// frame's time on it: the deck's picture (the reels; its root part, see below) and the tape picture's transport
// signs (the part play_indicators), both shown again in the classic view and when the tape screen is left. The
// firmware's clip bars are no parts but fills, so the band's foot (below the grid) is still painted black on every
// frame, beside the band too, so no bar shows. What stays the firmware's: the timecode, the track number, the left
// icons, the record level, the meter on the right, and the strip of the grid and the loop (see the loop). In the
// band, each lane draws its track's peaks in the encoder colour of the track's index (tracks 5 to 8 take the 1st to
// 4th again; the lane's number says which, the selected track's number lit), dimmed before the play-head; a recorded
// part not summed yet is a dotted line, nothing recorded is nothing, a dotted grey line is where the tape begins, a
// light line is the play-head. Classic: nothing is drawn.
//
// The loop is the firmware's own: its line and its in and out circles, 12 rows over the first of its lanes, with
// the grid's ticks around them. The pack never clears that strip (19 to 5 rows over the first lane) and stores a
// pixel of its own there only where the firmware left black, so the firmware's marks lie over the waves. (Up to v7
// the band covered them and the pack drew a dashed and a solid line of its own.) The points and the transport's
// state word [0x848ce528] are still logged on each change.
//
// The lanes of the firmware are taken from the frame when they agree with the served pictures' drawing (8 tracks:
// centres 168 + 7t, rows -2..+2; stock: 190, 197, 205, 212, rows -3..+3), else from the drawing; logged on change.
//
// The deck. The tape screen (the object in the screens' table at 27; its document at +4) keeps its deck at +0xf0,
// one of three classes told by the first word: 0x848da998 (reels: tape_4track.svg or tape_vintage.svg; its picture's
// holder at +0x160), 0x848da6ec (tape_cassette.svg, +0xb4), 0x848dada8 (tape_minidisk.svg, +0x94). A holder's first
// word is 0x848d254c and its document is at +4. A document is its picture's root part: a part's list of parts is at
// +0x48 (begin) and +0x4c (end), and its draw does nothing while the byte at +0x5c is 0 (what op1f_show writes).
// Each link is checked before it is followed; where one does not hold, the deck stays and the band is cleared as
// in v7.
//
// Cost. A store into the frame costs what its cache line costs (v7 on the unit: 0.7M cycles a frame stopped, 1.1M
// playing, for about 5,400 lines of 32 bytes; one column's clear 420 cycles cold, 150 warm). So v8 touches fewer
// lines and, more, gives the firmware less to draw. Before it draws, the pack looks at 4 marks of its own from the
// frame before and at 40 places of the band: all black means the firmware cleared the frame and drew nothing
// there, and only the band's foot is cleared and the lanes' own pixels stored ("sparse" in the log); anything else
// (the first frame after a switch, a deck that could not be hidden, a firmware that does not clear) and the band
// is cleared first, as v7 did.
//
// The peaks. The tape streams from its partition through a cache of 24 slots: a slot holds one logical chunk
// (16,384 frames) of every track, track t at data + t x 128 KiB, each frame a left and a right word (Q31); 8 tracks
// makes a slot hold 8 tracks (1 MiB apart) in place of 4 (512 KiB apart). For each track chunk the pack has not
// summed, or that the firmware marks dirty (recording), it keeps one peak byte per 1,024 frames, from every 4th
// frame. A chunk is summed again when the live block map points it at another partition chunk (undo, redo, an
// edit). The peaks are kept per tape and track in the pack's folder (tapeNtK.pk, 17 KB each): written one file a
// frame for the tracks that changed, 3 s after the last change (all at once at the power popup), and read one a
// frame when a tape is mounted; a chunk whose map entry changed meanwhile counts as not known.
//
// The view: a column x shows the frames around (view + (x - 240) / scale) seconds, as the firmware's tape view
// places them. Each column's height is kept by the column's place on the tape, so a frame computes only the
// columns that scrolled in, the columns of a chunk just summed, and all of them after a zoom.
//
// What our code needs of the firmware (OS 1.7.3+0):
//   0x84c68ae8   the 24 slot descriptors, 28 bytes each: valid (byte 0), stale (1), dirty tracks (half at 4),
//                logical chunk (signed half at 6), data (word at 16)
//   0x84c68d88   the block map records, 22,160 bytes each, the live one at index [0x848cff90], the count of
//                records at [0x848cff94]; track t's 969 partition chunk numbers at t x 1,938 (0xffff = nothing)
//   0x848cfcec   the mounted tape, -1 for none, 0 to 7
//   0x84c9fdbc   the tape screen's view position, seconds (float)
//   0x848d9ce4   the tape screen's current scale, pixels a second (float)
//   0x84c62220, 0x84c62224   the loop's in and out points, frames
//   0x11905a4d   shift held (the tape screen hides its loop marks then)
//   0x848ce528   the transport's state word (logged only)
//   0x11905a08   the selected track
//   0x84c96580   the screens' table (a word a screen), for the tape screen's object; the deck as said above
//   0x0801b804   the frame buffer the base's frame hook is about to show (480 columns of 256 rows, RGB565, index
//                y + (479 - x) x 256); a card's frame function runs after the firmware drew the frame
//   0x8fcc5a68(0, n)  a block of the firmware's heap 0
// The tape screen is screen 27.
//
// Keys: on the tape screen, shift and the 4th knob's click switches the view; the choice is kept in the pack's
// folder (mode). The tape controller's own handler for that key (its shift table) resets a value of the tape's
// (a balance pair at 0x848ce550, likely the 4th knob's): while this pack runs that reset is not reached. The 2nd
// knob's click is free in both of its tables, if that reset is missed.
// Threads: tw_input on the thread that handles keys (one word written); tw_frame on the display thread.

#include "build_m3_card.h"
#include "build_q_quiet.h"

typedef unsigned int u32;
typedef unsigned short u16;
typedef unsigned char u8;
typedef int i32;
typedef short i16;
typedef unsigned int __attribute__((may_alias)) u32w;   // a word store over 16-bit pixels

typedef void* (*HeapMallocFn)(int heap_index, u32 size);

#ifdef OP1F_HOST
extern u8 host_slots[], host_records[];
extern i32 host_record_index, host_record_count, host_tape, host_loop_a, host_loop_b, host_selected, host_state;
extern u8 host_shift;
extern u32 host_view_bits, host_scale_bits;
extern u16* host_fb;
extern "C" void* host_malloc(int, u32);
extern u8 host_deck_root[];
#define SLOTS ((volatile u8*)host_slots)
#define RECORDS ((const u8*)host_records)
#define CURRENT_RECORD host_record_index
#define RECORD_COUNT host_record_count
#define MOUNTED_TAPE host_tape
#define VIEW_BITS host_view_bits
#define SCALE_BITS host_scale_bits
#define LOOP_A host_loop_a
#define LOOP_B host_loop_b
#define SELECTED_TRACK host_selected
#define TRANSPORT_STATE host_state
#define SHIFT_HELD host_shift
#define SHIFT_BYTE_LOG host_shift
#define FRAME_BUFFER host_fb
#define STOCK_HEAP_MALLOC host_malloc
#else
#define STOCK_HEAP_MALLOC ((HeapMallocFn)0x8fcc5a68u)
#define SLOTS ((volatile u8*)0x84c68ae8u)
#define RECORDS ((const u8*)0x84c68d88u)
#define CURRENT_RECORD (*(volatile i32*)0x848cff90u)
#define RECORD_COUNT (*(volatile i32*)0x848cff94u)
#define MOUNTED_TAPE (*(volatile i32*)0x848cfcecu)
#define VIEW_BITS (*(volatile u32*)0x84c9fdbcu)
#define SCALE_BITS (*(volatile u32*)0x848d9ce4u)
#define LOOP_A (*(volatile i32*)0x84c62220u)
#define LOOP_B (*(volatile i32*)0x84c62224u)
#define SELECTED_TRACK (*(volatile i32*)0x11905a08u)
#define TRANSPORT_STATE (*(volatile i32*)0x848ce528u)
#define SHIFT_HELD shift_now                     // the base's shift (v5 read 0x11905a4d: never 0, so no marks were drawn)
#define SHIFT_BYTE_LOG (*(volatile u8*)0x11905a4du)
#define FRAME_BUFFER (*(u16* volatile*)0x0801b804u)
#define SCREEN_TABLE ((u32* volatile*)0x84c96580u)
#endif

enum {
    SLOT_COUNT = 24, SLOT_BYTES = 28, CHUNKS = 969, CHUNK_BYTES = 0x20000,
    BUCKET_SHIFT = 10, BUCKETS_PER_CHUNK = 16, BUCKETS = CHUNKS * BUCKETS_PER_CHUNK, STEP = 4,
    STOCK_TRACKS = 4, MAX_TRACKS = 8, RECORD_BYTES = 22160, TRACK_MAP_BYTES = 1938, UNALLOCATED = 0xffff,
    TAPE_FRAMES = 15876000, SAMPLE_RATE = 44100,
    TAG_UNKNOWN = 0, TAG_NO_MAP = 0xffff,
    SCAN_BUDGET = 2,                          // track chunks summed a frame (v1's device log: about 60k cycles each)
    RING = 512, COLUMN_UNKNOWN = 0xff, COLUMN_EMPTY = 0xfe, CRUMB_FRAMES = 12,
    TAPE_SCREEN = 27, MODE_TAPE = 2, KEY_CLICK_4 = 57, XP = 240,
    BAND_X0 = 48, BAND_X1 = 436, BAND_Y0 = 21,
    PROBE_X = 2, PROBE_Y0 = 160, PROBE_Y1 = 224,
    STRIP_OVER = 19, STRIP_UNDER = 4,         // the grid and the loop: from 19 rows over the first lane to 5 over it
    MARK_PIXEL = 0x0020,                      // a mark of ours for the next frame: the least green, not seen
    NODE_SHOWN = 0x5c, NODE_PARTS = 0x48,
    SAVE_QUIET_MS = 3000, FILE_MAGIC = 0x32565754,   // "TWV2"
    FRAME_LEVEL_3 = 36, INPUT_LEVEL_2 = 36, PERIOD_FRAMES = 256
};

static const char LOG_FILE[] = "op1f/tapewave.cpp";
extern "C" const Op1fCard op1f_card_tape_wave OP1F_NAMED("op1f_card_tape_wave");
extern "C" u16 op1f_ext_records[8][4][CHUNKS] OP1F_NAMED("op1f_ext_records") __attribute__((weak));   // 8 tracks, when it offers it

struct TrackFile {                            // tapeNtK.pk, as in memory and on the disk
    u32 magic, tape, track, spare;
    u16 tags[CHUNKS];                         // TAG_UNKNOWN, partition chunk + 1, or TAG_NO_MAP
    u16 pad;
    u8 peaks[BUCKETS];
};

static volatile u32 toggles_asked;
static u32 shift_now;                         // now->shift, taken at the top of each frame            // written by tw_input

static struct {
    u32 asked, tracks, waves;
    TrackFile* tf;                            // [MAX_TRACKS]
    u8* level;                                // [RING][MAX_TRACKS]: a column's heights, one byte a track
    u32* key;                                 // [RING]: the column (+1) the heights are of, KEY_NONE for none
    u8 curve[256];
    i32 tape, sig;
    u32 cursor, toggles_seen, dirty, changed_ms, to_load;
    i32 fpp8, base_frame, kview;
    u32 pitch;
    u32 lanes, lane_top[MAX_TRACKS], lane_bottom[MAX_TRACKS], probed, lanes_said;
    i32 loop_a_said, loop_b_said, state_said;
    u32 drawn_ever, said_at, crumbs, crumb_frame, crumb_on;
    u32 summed, rescans, known, drawn, sparse, computed, saves, loads, loop_shown, draw_cycles, scan_cycles, cold, warm;
    void* doc;                                // the tape screen's document the signs were looked up in
    void* signs;                              // its part play_indicators, or 0
    u32 hidden, hide_said, deck_class, period_ms;
    int countdown;
    QuietGate quiet;
} st;

// The first frames after every switch into the waves (and a start in them) name each step in the log, so a hang
// names the step it is in: CRUMB_FRAMES frames, about ten lines each.
#define CRUMB(what) do { if (st.crumb_on) op1f_log(3, LOG_FILE, 17, "tape wave: frame %d: %s", st.crumb_frame, what); } while (0)

static inline u32 cycles() {
#ifdef OP1F_HOST
    return 0;
#else
    u32 c;
    asm volatile("%0 = CYCLES;" : "=d"(c));
    return c;
#endif
}

static u32 udiv(u32 n, u32 d) {               // a few times a frame: no library division on the unit
    u32 q = 0, r = 0;
    for (int i = 31; i >= 0; --i) { r = (r << 1) | ((n >> i) & 1u); if (r >= d) { r -= d; q |= 1u << i; } }
    return q;
}

static u32 fix16(u32 bits) {                  // a positive float's value in 16.16; 0 or all ones when out of reach
    int e = (int)((bits >> 23) & 0xff) - 127 - 23 + 16;
    u32 m = (bits & 0x7fffff) | 0x800000;
    if ((bits & 0x7fffffff) == 0 || (bits >> 31)) return 0;
    if (e >= 8) return 0xffffffffu;
    return e >= 0 ? m << e : (e > -32 ? m >> -e : 0);
}

static u32 chunk_tag(u32 t, u32 logical) {    // partition chunk + 1, 0 for nothing recorded, TAG_NO_MAP when not ours to read
    u32 phys;
    if (t < STOCK_TRACKS) phys = *(const u16*)(RECORDS + CURRENT_RECORD * RECORD_BYTES + t * TRACK_MAP_BYTES + logical * 2);
    else if (&op1f_ext_records != 0) phys = op1f_ext_records[CURRENT_RECORD][t - STOCK_TRACKS][logical];
    else return TAG_NO_MAP;
    return phys == UNALLOCATED ? 0 : phys + 1;
}

static u32 slot_tracks() {
    u32 a = *(volatile u32*)(SLOTS + 16), b = *(volatile u32*)(SLOTS + SLOT_BYTES + 16);
    return b - a == 8u * CHUNK_BYTES ? 8u : 4u;
}

// No column's k + 1 is KEY_NONE: k runs from -240 (kview >= 0) up. v4 used 0, which is k + 1 for k = -1 (the column
// 239 - kview, inside the band whenever the view is under about 4.8 s at 40 px/s, at the tape's start always): the
// heap's garbage was then taken for that column's height and drawn past column_buffer into st, which follows it.
static const u32 KEY_NONE = 0x80000000u;
static void forget_columns() { for (u32 i = 0; i < RING; ++i) st.key[i] = KEY_NONE; }

static void forget_chunk_columns(u32 logical) {             // the columns showing a chunk just summed
    if (st.fpp8 <= 0) return;
    u32 k0 = udiv((logical << 14) << 8, (u32)st.fpp8), k1 = udiv(((logical + 1) << 14) << 8, (u32)st.fpp8);
    if (k1 - k0 >= RING) { forget_columns(); return; }
    for (u32 k = k0; k <= k1; ++k) if (st.key[k & (RING - 1)] == k + 1) st.key[k & (RING - 1)] = KEY_NONE;
}

static int sum_chunk(volatile u8* slot, u32 t, i32 logical, u32 tag) {
    const i32* data = (const i32*)(*(u8* volatile*)(slot + 16) + t * CHUNK_BYTES);
    u8 out[BUCKETS_PER_CHUNK];
    for (u32 b = 0; b < BUCKETS_PER_CHUNK; ++b) {
        const i32* p = data + (b << BUCKET_SHIFT) * 2;
        u32 m = 0;
        for (u32 i = 0; i < (1u << BUCKET_SHIFT); i += STEP) {   // ponytail: every 4th frame; a click shorter than 4 frames can hide
            i32 l = p[2 * i], r = p[2 * i + 1];
            u32 al = (u32)(l ^ (l >> 31)), ar = (u32)(r ^ (r >> 31));
            if (al > m) m = al;
            if (ar > m) m = ar;
        }
        out[b] = (u8)(m >> 23);
    }
    if (*(volatile i16*)(slot + 6) != logical || !slot[0]) return 0;
    u8* dst = st.tf[t].peaks + (u32)logical * BUCKETS_PER_CHUNK;
    for (u32 b = 0; b < BUCKETS_PER_CHUNK; ++b) dst[b] = out[b];
    st.tf[t].tags[logical] = (u16)tag;
    forget_chunk_columns((u32)logical);
    return 1;
}

static void scan() {
    u32 budget = SCAN_BUDGET;
    for (u32 n = 0; n < SLOT_COUNT && budget; ++n) {
        u32 s = st.cursor;
        st.cursor = st.cursor + 1 == SLOT_COUNT ? 0 : st.cursor + 1;
        volatile u8* slot = SLOTS + s * SLOT_BYTES;
        i32 logical = *(volatile i16*)(slot + 6);
        if (!slot[0] || slot[1] || logical < 0 || logical >= CHUNKS) continue;
        u32 dirty = *(volatile u16*)(slot + 4);
        for (u32 t = 0; t < st.tracks && budget; ++t) {
            if (st.to_load <= t) break;       // its file is not read yet: wait, so the file does not undo a sum
            u32 tag = chunk_tag(t, (u32)logical);
            if (tag == 0) continue;
            u16 have = st.tf[t].tags[logical];
            int again = (dirty >> t) & 1;
            if (have == tag && !again) continue;
            --budget;
            if (sum_chunk(slot, t, logical, tag)) {
                if (have == TAG_UNKNOWN) { ++st.summed; ++st.known; } else ++st.rescans;
                st.dirty |= 1u << t;
                st.changed_ms = op1f_ms();
            }
        }
    }
}

// ---- the frame: lanes, columns, loop marks ----

static void table_lanes() {
    static const u8 STOCK_CENTRE[4] = {190, 197, 205, 212};
    for (u32 t = 0; t < st.tracks; ++t) {
        u32 c = st.tracks == 8 ? 168 + 7 * t : STOCK_CENTRE[t], h = st.tracks == 8 ? 2 : 3;
        st.lane_top[t] = c - h;
        st.lane_bottom[t] = c + h;
    }
    st.lanes = st.tracks;
}

static void probe_lanes(const u16* fb) {     // the firmware's lanes at x = 2, taken only near the drawing's own
    const u16* col = fb + ((479 - PROBE_X) << 8);
    u32 n = 0, top[MAX_TRACKS + 1], bottom[MAX_TRACKS + 1];
    for (u32 y = PROBE_Y0; y < PROBE_Y1; ++y) {
        if (col[y] == 0) continue;
        if (n && bottom[n - 1] + 1 == y) { bottom[n - 1] = y; continue; }
        if (n == MAX_TRACKS + 1) { st.probed = 0; return; }
        top[n] = bottom[n] = y;
        ++n;
    }
    table_lanes();
    st.probed = 0;
    if (n != st.tracks) return;
    for (u32 t = 0; t < n; ++t) {
        int d = (int)(top[t] + bottom[t]) - (int)(st.lane_top[t] + st.lane_bottom[t]);
        if (d < -2 || d > 2 || bottom[t] - top[t] < 3 || bottom[t] - top[t] > 8) return;
    }
    for (u32 t = 0; t < n; ++t) { st.lane_top[t] = top[t]; st.lane_bottom[t] = bottom[t]; }
    st.probed = 1;
}

static u32 column_level(u32 t, i32 fa, i32 fb_, u32 half) {
    if (fa < 0 || fa >= TAPE_FRAMES) return COLUMN_EMPTY;
    u32 b0 = (u32)fa >> BUCKET_SHIFT, b1 = (u32)(fb_ > fa ? fb_ - 1 : fa) >> BUCKET_SHIFT;
    if (b1 >= BUCKETS) b1 = BUCKETS - 1;
    if (b1 > b0 + 63) b1 = b0 + 63;
    u32 peak = 0, last = 0xffffffffu, known = 0, recorded = 0;
    const u8* peaks = st.tf[t].peaks;
    for (u32 b = b0; b <= b1; ++b) {
        u32 logical = b >> 4;
        if (logical != last) {
            last = logical;
            u32 tag = chunk_tag(t, logical), have = st.tf[t].tags[logical];
            known = 0;
            if (have != TAG_UNKNOWN && (have == tag || tag == TAG_NO_MAP)) { known = 1; recorded = 1; }
            else if (tag != 0 && tag != TAG_NO_MAP) return COLUMN_UNKNOWN;
        }
        if (known && peaks[b] > peak) peak = peaks[b];
    }
    if (!recorded) return COLUMN_EMPTY;
    u32 l = (st.curve[peak] * (half + 1)) >> 8;
    return l > half ? half : l;
}

static int frame_x(i32 frame) {               // the column of a tape frame, or -1 off the screen
    i32 d = frame - st.base_frame, fpp = st.fpp8 >> 8;
    if (fpp <= 0) return -1;
    if (d >= 0 ? d > 260 * fpp : -d > 260 * fpp) return -1;
    i32 dx = (i32)udiv((u32)(d < 0 ? -d : d) << 8, (u32)st.fpp8);
    i32 x = XP + (d < 0 ? -dx : dx);
    return x >= 0 && x < 480 ? x : -1;
}

static const u16 LANE[4] = {0x3BDF, 0x3FED, 0xFFFF, 0xFC40};   // the encoder colours, 1st..4th; track 5 takes the 1st again
static const u16 LIGHT = 0xCE9F, UNLIT = 0x4208;
static const u8 DIGITS[9][5] = {{0}, {2, 6, 2, 2, 7}, {6, 1, 2, 4, 7}, {6, 1, 2, 1, 6}, {5, 5, 7, 1, 1},
                                {7, 4, 6, 1, 6}, {3, 4, 6, 5, 2}, {7, 1, 2, 2, 2}, {2, 5, 2, 5, 2}};   // 3 x 5, ours, drawn twice the size

static inline u32 loop_shown(i32 a, i32 b) { return !SHIFT_HELD && a >= 0 && b > a && b <= TAPE_FRAMES && !(a == 0 && b == TAPE_FRAMES); }

#ifdef OP1F_HOST
u32 host_stores;                              // the stores into the frame, counted on the Mac only
#define STORES(n) (host_stores += (n))
#else
#define STORES(n) ((void)0)
#endif

// n pixels of one colour down a column: a hardware loop of word stores, a pixel before and after where they do
// not pair up. Its own function, so the loop keeps its registers.
static __attribute__((noinline)) void fill_rows(u16* p, u32 n, u32 c) {
    if (!n) return;
    STORES((n + 1 + (((unsigned long)p >> 1) & 1)) >> 1);
    if ((unsigned long)p & 2) { *p++ = (u16)c; --n; }
    u32w* w = (u32w*)p;
    u32 v = c | (c << 16);
    for (u32 i = n >> 1; i; --i) *w++ = v;
    if (n & 1) *(u16*)w = (u16)c;
}

// n rows from row a of a column in one colour of ours: in the strip s0 <= row < s1 only where the firmware left
// black, so its loop marks and grid stay on top.
static void put_rows(u16* col, u32 a, u32 n, u32 c, u32 s0, u32 s1) {
    u32 b = a + n;
    if (b <= s0 || a >= s1) { fill_rows(col + a, n, c); return; }
    if (a < s0) fill_rows(col + a, s0 - a, c);
    u32 e = b < s1 ? b : s1;
    for (u32 y = a > s0 ? a : s0; y < e; ++y) if (!col[y]) { col[y] = (u16)c; STORES(1); }
    if (b > s1) fill_rows(col + s1, b - s1, c);
}

#define DIM(c) (u16)(((((c) >> 11) * 3 >> 3) << 11) | (((((c) >> 5) & 63) * 3 >> 3) << 5) | (((c) & 31) * 3 >> 3))
static const u16 LANE_DIM[4] = {DIM(0x3BDF), DIM(0x3FED), DIM(0xFFFF), DIM(0xFC40)};   // LANE, before the play-head

// Did the firmware clear the frame and leave the band black? Our 4 marks of the frame before must be gone and 40
// places of the band black: 9 x 4 over where any deck draws, 4 where the transport signs stand.
static u32 band_black(const u16* fb) {
    u32 any = 0;
    for (int x = 100; x <= 400; x += 100) any |= fb[BAND_Y0 + ((479 - x) << 8)];
    for (int x = 104; x <= 376; x += 34) {
        const u16* col = fb + ((479 - x) << 8);
        any |= col[40] | col[70] | col[100] | col[130];
    }
    any |= fb[76 + ((479 - 236) << 8)] | fb[84 + ((479 - 236) << 8)] | fb[76 + ((479 - 244) << 8)] | fb[84 + ((479 - 244) << 8)];
    return any == 0;
}

static void draw(u16* fb) {
    u32 lanes_top = st.lane_top[0], lanes_bottom = st.lane_bottom[st.lanes - 1];
    if (loop_shown(LOOP_A, LOOP_B)) ++st.loop_shown;
    u32 y1 = lanes_bottom + 1;
    u32 tracks = st.tracks;
    if (st.lanes != tracks || lanes_top < 150 || y1 > 224 || lanes_top >= y1 || y1 < BAND_Y0 + 8 * tracks) return;   // lanes not where any drawing puts them: draw nothing
    u32 pitch = udiv(y1 - BAND_Y0, tracks), half = pitch / 2 - 2, rows = y1 - BAND_Y0;
    u32 s0 = lanes_top - STRIP_OVER, s1 = lanes_top - STRIP_UNDER, foot = y1 - s1;   // the strip that stays the firmware's; the foot we clear
    u32 dense = !band_black(fb);
    if (!dense) ++st.sparse;
    int x_start = frame_x(0);
    i32 base = st.base_frame, fpp8 = st.fpp8, kview = st.kview;
    u32* keys = st.key;
    u8* levels = st.level;
    if (st.countdown == 1) {                  // once a period, for the log: one column's foot cleared from the external
        u16* col = fb + ((479 - BAND_X0) << 8) + s1;        // memory (cold), then again (now in the cache): what a store costs
        u32 c0 = cycles();
        fill_rows(col, foot, 0);
        u32 c1 = cycles();
        fill_rows(col, foot, 0);
        st.cold = c1 - c0;
        st.warm = cycles() - c1;
    }
    for (int x = 0; x < 480; ++x) {
        u16* col = fb + ((479 - x) << 8);
        fill_rows(col + s1, foot, 0);         // over the firmware's clip bars, beside the band too
        if (x < BAND_X0 || x >= BAND_X1) continue;
        if (dense) fill_rows(col + BAND_Y0, s0 - BAND_Y0, 0);   // over what the firmware drew, where it drew
        u32 k = (u32)(kview + (x - XP)), slot = k & (RING - 1);
        u8* level = levels + slot * MAX_TRACKS;
        if (keys[slot] != k + 1) {
            i32 fa = base + (((x - XP) * fpp8) >> 8), fb_ = base + (((x + 1 - XP) * fpp8) >> 8);
            for (u32 t = 0; t < MAX_TRACKS; ++t) level[t] = t < tracks ? (u8)column_level(t, fa, fb_, half) : (u8)COLUMN_EMPTY;
            keys[slot] = k + 1;
            st.computed += tracks;
        }
        u32 w0 = ((const u32w*)level)[0], w1 = ((const u32w*)level)[1];   // the eight heights, track 1 in the low byte
        if (w0 != 0xfefefefeu || w1 != 0xfefefefeu) {                     // not all COLUMN_EMPTY
            const u16* colours = x < XP ? LANE_DIM : LANE;
            u32 cy = BAND_Y0 + pitch / 2;
            for (u32 t = 0; t < tracks; ++t, cy += pitch) {
                u32 l = ((t < 4 ? w0 : w1) >> ((t & 3) * 8)) & 0xff;
                if (l == COLUMN_EMPTY) continue;
                if (l == COLUMN_UNKNOWN) { if ((x & 3) == 0) put_rows(col, cy, 1, UNLIT, s0, s1); continue; }   // recorded, not summed yet: dotted
                if (l > half) l = half;       // never past the lane, whatever the ring holds
                put_rows(col, cy - l, 2 * l + 1, colours[t & 3], s0, s1);
            }
        }
        if (x == x_start) for (u32 y = BAND_Y0; y < y1; y += 2) put_rows(col, y, 1, UNLIT, s0, s1);   // where the tape begins
        if (x == XP) put_rows(col, BAND_Y0, rows, LIGHT, s0, s1);                                    // the play-head
    }
    for (u32 t = 0; t < tracks; ++t) {        // the lane numbers; the selected track's lit (luminance, not colour)
        u32 cy = BAND_Y0 + t * pitch + pitch / 2;
        u32 lit = (u32)SELECTED_TRACK == t;
        for (int x = BAND_X0; x < BAND_X0 + 10; ++x) fill_rows(fb + (cy - 6) + ((479 - x) << 8), 13, lit ? LIGHT : 0);
        for (int r = 0; r < 10; ++r) for (int k = 0; k < 6; ++k)
            if (DIGITS[t + 1][r >> 1] & (4 >> (k >> 1))) { fb[(cy - 5 + r) + ((479 - (BAND_X0 + 2 + k)) << 8)] = lit ? 0 : DIM(LIGHT); STORES(1); }
    }
    for (int x = 100; x <= 400; x += 100) fb[BAND_Y0 + ((479 - x) << 8)] = (u16)MARK_PIXEL;   // gone by the next frame if the firmware clears
}

// ---- the deck and the transport signs, hidden under the waves ----

static const u32 DECK_REELS = 0x848da998u, DECK_CASSETTE = 0x848da6ecu, DECK_DISK = 0x848dada8u, HOLDER_CLASS = 0x848d254cu;

static u8* deck_root(void* doc) {             // the root part of the deck's picture, or 0 where a link does not hold
#ifdef OP1F_HOST
    st.deck_class = 1;
    return doc ? host_deck_root : 0;
#else
    u32* screen = SCREEN_TABLE[TAPE_SCREEN];
    if (!screen || (void*)screen[1] != doc) return 0;
    u32* deck = (u32*)screen[0xf0 / 4];
    if (!deck) return 0;
    u32 c = deck[0], at = c == DECK_REELS ? 0x160u : c == DECK_CASSETTE ? 0xb4u : c == DECK_DISK ? 0x94u : 0u;
    st.deck_class = c;
    if (!at) return 0;
    u32* holder = (u32*)deck[at / 4];
    if (!holder || holder[0] != HOLDER_CLASS) return 0;
    u8* root = (u8*)holder[1];
    if (!root || ((u32)root & 3)) return 0;
    u32 a = *(u32*)(root + NODE_PARTS), b = *(u32*)(root + NODE_PARTS + 4);
    if (b <= a || b - a > 256 || ((b - a) & 3) || root[NODE_SHOWN] > 1) return 0;   // 1 to 64 parts, shown or hidden
    return root;
#endif
}

static void show_stock(u32 hide) {
    void* doc = op1f_screen(TAPE_SCREEN);
    if (!doc) return;
    if (doc != st.doc) { st.doc = doc; st.signs = op1f_node(doc, "play_indicators"); }
    if (st.signs) op1f_show(st.signs, !hide);
    u8* root = deck_root(doc);
    if (root) op1f_show(root, !hide);
    st.hidden = hide;
    u32 said = 8 | (hide ? 1 : 0) | (root ? 2 : 0) | (st.signs ? 4 : 0);
    if (said != st.hide_said) {
        st.hide_said = said;
        op1f_log(3, LOG_FILE, 19, "tape wave: deck %s (class %08x, picture %08x), transport signs %s", !root ? "not found: stays" : hide ? "hidden" : "shown",
                 st.deck_class, (u32)(unsigned long)root, !st.signs ? "not found: stay" : hide ? "hidden" : "shown");
    }
}

// ---- keys, files, the frame function ----

extern "C" int tw_input(const Op1fInput* e) OP1F_NAMED("tw_input");
extern "C" int tw_input(const Op1fInput* e) {
    if (e->bytes < (u32)INPUT_LEVEL_2) return 0;
    if (e->what == (u32)OP1F_DOWN_SHIFT && e->key == (u32)KEY_CLICK_4 && e->mode == (u32)MODE_TAPE && e->screen == (u32)TAPE_SCREEN) {
        toggles_asked = toggles_asked + 1;
        return 1;
    }
    return e->what == (u32)OP1F_UP ? 1 : 0;   // only the ups of downs this pack took reach it
}

static char* put_num(char* p, u32 v) { char d[10]; int n = 0; do { u32 q = udiv(v, 10); d[n++] = (char)('0' + (v - q * 10)); v = q; } while (v); while (n) *p++ = d[--n]; return p; }
static void file_name(char* out, i32 tape, u32 t) {
    char* p = out;
    const char* s = "tape";
    while (*s) *p++ = *s++;
    p = put_num(p, (u32)(tape + 1));
    *p++ = 't';
    p = put_num(p, t + 1);
    *p++ = '.'; *p++ = 'p'; *p++ = 'k'; *p = 0;
}

static void forget_track(u32 t) {
    TrackFile* f = &st.tf[t];
    for (u32 i = 0; i < CHUNKS; ++i) f->tags[i] = TAG_UNKNOWN;
}

static void forget_tape() {
    for (u32 t = 0; t < MAX_TRACKS; ++t) forget_track(t);
    st.known = 0;
    st.dirty = 0;
    forget_columns();
}

static void save_track(u32 t, const char* why) {
    char name[20];
    file_name(name, st.tape, t);
    TrackFile* f = &st.tf[t];
    f->magic = FILE_MAGIC;
    f->tape = (u32)st.tape;
    f->track = t;
    op1f_log(3, LOG_FILE, 10, "tape wave: writing %s (%s)", name, why);
    int r = op1f_write(&op1f_card_tape_wave, 0, name, f, sizeof(TrackFile));
    op1f_log(r == (int)sizeof(TrackFile) ? 3 : 2, LOG_FILE, 11, "tape wave: wrote %s: answer %d", name, r);
    if (r == (int)sizeof(TrackFile)) { st.dirty &= ~(1u << t); ++st.saves; }
}

static void save_all(const char* why) {
    if (st.tape < 0) return;
    u32 n = 0;
    for (u32 t = 0; t < MAX_TRACKS; ++t) if (st.dirty & (1u << t)) { save_track(t, why); ++n; }
    if (n) op1f_log(3, LOG_FILE, 4, "tape wave: tape %d: %d track files saved (%s), %d chunks known", st.tape + 1, n, why, st.known);
}

static void load_track(u32 t) {               // one a frame after a tape is mounted
    char name[20];
    file_name(name, st.tape, t);
    TrackFile* f = &st.tf[t];
    op1f_log(3, LOG_FILE, 12, "tape wave: reading %s", name);
    int r = op1f_read(&op1f_card_tape_wave, 0, name, f, sizeof(TrackFile));
    op1f_log(3, LOG_FILE, 13, "tape wave: read %s: answer %d", name, r);
    if (r != (int)sizeof(TrackFile) || f->magic != FILE_MAGIC || f->tape != (u32)st.tape || f->track != t) {
        forget_track(t);
        if (r != OP1F_NO_FILE) op1f_log(2, LOG_FILE, 6, "tape wave: %s not used (answer %d)", name, r);
        return;
    }
    u32 known = 0, stale = 0;
    for (u32 i = 0; i < CHUNKS; ++i) {
        u32 have = f->tags[i];
        if (have == TAG_UNKNOWN) continue;
        u32 tag = t < st.tracks ? chunk_tag(t, i) : 0;
        if (have != tag && tag != TAG_NO_MAP) { f->tags[i] = TAG_UNKNOWN; ++stale; } else ++known;
    }
    st.known += known;
    ++st.loads;
    forget_columns();
    op1f_log(3, LOG_FILE, 5, "tape wave: %s read: %d chunks known, %d changed since and to be summed again", name, known, stale);
}

static void start() {
    st.asked = 1;
    u32 bytes = MAX_TRACKS * sizeof(TrackFile) + RING * (4 + MAX_TRACKS);
    u8* block = (u8*)STOCK_HEAP_MALLOC(0, bytes);
    if (!block) { op1f_log(1, LOG_FILE, 1, "tape wave: no memory for the peaks (%d bytes): nothing is drawn", bytes); return; }
    st.tf = (TrackFile*)block;
    st.key = (u32*)(block + MAX_TRACKS * sizeof(TrackFile));
    st.level = block + MAX_TRACKS * sizeof(TrackFile) + RING * 4;
    for (u32 v = 0, r = 0; v < 256; ++v) { while ((r + 1) * (r + 1) <= v * 255) ++r; st.curve[v] = (u8)r; }   // sqrt(v / 255) in 256ths
    st.tape = -2;
    st.tracks = slot_tracks();
    st.waves = 1;
    st.loop_a_said = st.loop_b_said = st.state_said = -2;
    u8 mode = 1;
    op1f_log(3, LOG_FILE, 12, "tape wave: reading mode");
    int r = op1f_read(&op1f_card_tape_wave, 0, "mode", &mode, 1);
    op1f_log(3, LOG_FILE, 13, "tape wave: read mode: answer %d", r);
    if (r == 1) st.waves = mode ? 1 : 0;
    if (st.waves) st.crumbs = CRUMB_FRAMES;
    forget_tape();
    st.to_load = MAX_TRACKS;
    op1f_log(3, LOG_FILE, 2, "tape wave: %d tracks in the cache, ext map %s, %s view, %d bytes at %08x", st.tracks,
             &op1f_ext_records != 0 ? "offered" : "away", st.waves ? "waves" : "classic", bytes, (u32)(unsigned long)block);
}

static void say_changes() {                   // the loop, the transport's state and the lanes, once per change
    i32 a = LOOP_A, b = LOOP_B, s = TRANSPORT_STATE;
    if ((a != st.loop_a_said || b != st.loop_b_said || s != st.state_said) && st.said_at++ >= 30) {   // at most every 30 frames
        st.said_at = 0;
        st.loop_a_said = a; st.loop_b_said = b; st.state_said = s;
        op1f_log(3, LOG_FILE, 9, "tape wave: loop in %d out %d frames (%s), transport state %d, shift %d byte %d", a, b, loop_shown(a, b) ? "stock marks" : "no marks", s, shift_now, SHIFT_BYTE_LOG);
    }
    u32 sig = st.lanes ^ (st.probed << 5) ^ (st.lane_top[0] << 8) ^ (st.lane_bottom[st.lanes ? st.lanes - 1 : 0] << 16);
    if (st.lanes && sig != st.lanes_said) {
        st.lanes_said = sig;
        op1f_log(3, LOG_FILE, 8, "tape wave: lanes %s: %d at rows %d-%d %d-%d %d-%d %d-%d %d-%d %d-%d %d-%d %d-%d",
                 st.probed ? "found in the frame" : "from the drawing", st.lanes, st.lane_top[0], st.lane_bottom[0], st.lane_top[1], st.lane_bottom[1],
                 st.lane_top[2], st.lane_bottom[2], st.lane_top[3], st.lane_bottom[3], st.lane_top[4], st.lane_bottom[4], st.lane_top[5], st.lane_bottom[5],
                 st.lane_top[6], st.lane_bottom[6], st.lane_top[7], st.lane_bottom[7]);
    }
}

extern "C" void tw_frame(const Op1fFrame* now) OP1F_NAMED("tw_frame");
extern "C" void tw_frame(const Op1fFrame* now) {
    if (now->bytes < (u32)FRAME_LEVEL_3) return;
    shift_now = now->shift ? 1u : 0u;
    if (!st.asked) {
        op1f_log(3, LOG_FILE, 14, "tape wave: version 8, first frame (mode %d, screen %d)", now->mode, now->screen);
        start();
    }
    if (!st.tf) return;
    st.crumb_on = st.crumbs && now->mode == (u32)MODE_TAPE && now->screen == (u32)TAPE_SCREEN;   // counted on the tape screen only
    CRUMB("begin");
    u32 ms = op1f_ms();
    if (toggles_asked != st.toggles_seen) {
        st.toggles_seen = toggles_asked;
        st.waves = !st.waves;
        st.crumbs = st.waves ? CRUMB_FRAMES : 0;
        st.crumb_frame = 0;
        u8 mode = (u8)st.waves;
        op1f_log(3, LOG_FILE, 10, "tape wave: writing mode");
        int r = now->disk ? OP1F_NOT_NOW : op1f_write(&op1f_card_tape_wave, 0, "mode", &mode, 1);
        op1f_log(3, LOG_FILE, 7, "tape wave: toggle -> %s view (kept: %d)", st.waves ? "waves" : "classic", r);
    }
    if (MOUNTED_TAPE != st.tape) {
        if (st.dirty && !now->disk) save_all("another tape");
        st.tape = MOUNTED_TAPE;
        forget_tape();
        st.to_load = st.tape >= 0 ? 0 : MAX_TRACKS;
    }
    if (st.to_load < MAX_TRACKS && !now->disk) { load_track(st.to_load); ++st.to_load; }
    i32 sig = CURRENT_RECORD * 16 + RECORD_COUNT;
    if (sig != st.sig) { st.sig = sig; forget_columns(); }
    u32 scale16 = fix16(SCALE_BITS);
    i32 fpp8 = scale16 >= (1u << 16) && scale16 != 0xffffffffu ? (i32)udiv((u32)SAMPLE_RATE << 16, scale16 >> 8) : 0;
    if (fpp8 != st.fpp8) { st.fpp8 = fpp8; forget_columns(); }
    u32 c0 = cycles();
    if (st.tape >= 0) scan();
    u32 c1 = cycles();
    st.scan_cycles += c1 - c0;
    u32 draws = now->mode == (u32)MODE_TAPE && now->screen == (u32)TAPE_SCREEN && st.waves && st.tape >= 0 && st.fpp8 > 0;
    if (draws || st.hidden) show_stock(draws);   // for the next frame the firmware draws: this one is covered or cleared below
    if (draws) {
        u16* fb = FRAME_BUFFER;
        i32 view = (i32)((fix16(VIEW_BITS) >> 8) * (u32)SAMPLE_RATE >> 8);
        st.kview = (i32)udiv((u32)view << 8, (u32)st.fpp8);
        st.base_frame = (i32)(((u32)st.kview * (u32)st.fpp8) >> 8);
        if (st.crumb_on) op1f_log(3, LOG_FILE, 18, "tape wave: frame %d: frame buffer %08x, view %d, kview %d", st.crumb_frame, (u32)(unsigned long)fb, view, st.kview);
        if (!st.drawn_ever) op1f_log(3, LOG_FILE, 15, "tape wave: first draw: begin (frame buffer %08x, view %d, frames a pixel %d/256)", (u32)(unsigned long)fb, view, st.fpp8);
        probe_lanes(fb);
        CRUMB("draw begin");
        draw(fb);
        CRUMB("draw end");
        if (!st.drawn_ever) { st.drawn_ever = 1; op1f_log(3, LOG_FILE, 16, "tape wave: first draw: end, %u cycles", cycles() - c1); }
        ++st.drawn;
        st.draw_cycles += cycles() - c1;
    }
    say_changes();
    CRUMB("save");
    if (st.dirty && !now->disk) {             // the peaks, one track file a frame once quiet; all at the popup
        if (now->popup) save_all("power");
        else if (ms - st.changed_ms >= (u32)SAVE_QUIET_MS) {
            for (u32 t = 0; t < MAX_TRACKS; ++t) if (st.dirty & (1u << t)) { save_track(t, "quiet"); break; }
            if (!st.dirty) op1f_log(3, LOG_FILE, 4, "tape wave: tape %d saved (quiet), %d chunks known", st.tape + 1, st.known);
        }
    }
    int why = quiet_popup(&st.quiet, now->popup != 0);
    if (--st.countdown <= 0) {
        st.countdown = PERIOD_FRAMES;
        u32 s = quiet_mix(quiet_start(), st.summed);
        s = quiet_mix(s, st.rescans);
        s = quiet_mix(s, (u32)st.tape);
        s = quiet_mix(s, st.waves);
        why |= quiet_period(&st.quiet, s, st.drawn != 0);
        if (why)
            op1f_log(3, LOG_FILE, 3, "tape wave: tape %d, %d tracks, %s; %d chunks (+%d, %d again); drawn %d (%d sparse), %d columns, loop %d; cycles scan %u draw %u, foot cold %u warm %u; a frame every %u us; %d saves %d loads",
                     st.tape + 1, st.tracks, st.waves ? "waves" : "classic", st.known, st.summed, st.rescans, st.drawn, st.sparse, st.computed, st.loop_shown,
                     st.scan_cycles, st.draw_cycles, st.cold, st.warm, ((ms - st.period_ms) * 1000u) >> 8, st.saves, st.loads);   // 256 frames a period
        st.period_ms = ms;
        st.summed = st.rescans = st.drawn = st.sparse = st.computed = st.loop_shown = st.scan_cycles = st.draw_cycles = 0;
    }
    CRUMB("end");
    if (st.crumb_on) { --st.crumbs; ++st.crumb_frame; }
}
