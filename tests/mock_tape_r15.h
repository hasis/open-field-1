// The PC's stand-ins for what build_r15_tape.cpp reaches of the firmware and of the rest of the pack, for
// tests/tape_r15_test.cpp: a row for every value (0 to 32767, the delay's first 1000 to 30000), random values that say
// where they came from, names, the tape's value as a text kept here, the pages as words. No byte of the firmware.
#include <cstring>
static short mock_rows[11 * 24];
static int mock_sums[2][64];
static unsigned mock_delay_entry[1];
static int mock_tracks[8 * 128];
static unsigned mock_mixed, mock_now_ms;
static void mock_mixer(int, void*) { ++mock_mixed; }
static int* mock_output(int) { return mock_tracks; }
static char mock_heap[3][512 * 1024 + 32];
static int mock_heaps;
static void* mock_malloc(int, unsigned) { return mock_heaps < 3 ? mock_heap[mock_heaps++] : 0; }
static int mock_random(int type, int index, int) { return 1000 * (index + 1) + type; }
static void mock_region_ctor(void*) {}
static unsigned cycles() { return 0; }
static unsigned mock_built[11], mock_runs;                  // the instances made, and the blocks they ran
static void mock_init(void*, int) {}
static void mock_process(void* self, int* left, int*, void*) { ++mock_runs; left[0] += 1 + (int)((unsigned*)self)[1]; }
static unsigned mock_vtable[4] = { 0, 0, (unsigned)(void*)0, (unsigned)(void*)0 };
static void construct(void* storage, int type) {           // an object whose process adds 1 + its type to the first left sample
    mock_vtable[2] = (unsigned)(unsigned long)&mock_process;
    mock_vtable[3] = (unsigned)(unsigned long)&mock_init;
    ((unsigned*)storage)[0] = (unsigned)(unsigned long)mock_vtable;
    ((unsigned*)storage)[1] = (unsigned)type;
    ++mock_built[type];
}
static const char* mock_fx_name(int type) {
    static const char* const N[11] = { "delay", "grid", "punch", "phone", "spring", "mother", "nitro", "cwo", "vocoder", "terminal", "fazer" };
    return type >= 0 && type < 11 ? N[type] : "?";
}
static const char* mock_value_name(int, int i) { static const char* const N[4] = { "a", "b", "c", "d" }; return N[i & 3]; }
#define STOCK_TAPE_MIXER mock_mixer
#define STOCK_TRACK_OUTPUT mock_output
#define STOCK_HEAP_MALLOC mock_malloc
#define STOCK_RANDOM_PARAM mock_random
#define SUM_LEFT (mock_sums[0])
#define SUM_RIGHT (mock_sums[1])
#define DELAY_ENTRY (mock_delay_entry)
#define FX_ROWS ((const short*)mock_rows)
static void (*const MOTHER_REGION_CTOR)(void*) = mock_region_ctor;

extern "C" {
const Op1fCard op1f_card_fx_train = {};
volatile unsigned op1f_mother_base;
static int mock_doc = 1;
void* op1f_train_document() { return &mock_doc; }
static void* mock_shown = (void*)-1;
static int mock_shows, mock_closes, mock_paints;
int op1f_page_show(const Op1fCard*, void* document, unsigned) { mock_shown = document; ++mock_shows; return 1; }
void op1f_page_close(const Op1fCard*) { mock_shown = (void*)-1; ++mock_closes; }
void op1f_train_values_paint(void*, const Op1fValuesView*) { ++mock_paints; }
unsigned op1f_ms() { return mock_now_ms; }
void op1f_log(int, const char*, int, const char*, ...) {}
static char mock_memory[40000];
void* op1f_memory(const Op1fCard*, unsigned) { return mock_memory; }
static char mock_value[2000];
int op1f_value_get(const Op1fCard*, unsigned, unsigned, const char*, char* out, unsigned room) {
    unsigned n = (unsigned)strlen(mock_value);
    if (n + 1 > room) return -2;
    memcpy(out, mock_value, n + 1);
    return (int)n;
}
int op1f_value_set(const Op1fCard*, unsigned, unsigned, const char*, const char* text) { strcpy(mock_value, text); return 0; }
}
