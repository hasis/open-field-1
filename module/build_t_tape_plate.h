// The pack `tape train`, the plate's arithmetic (module/build_t_tape.cpp says what the plate is), apart so that the
// PC's check compiles these same lines. A row is three half-words of the firmware's table of an effect's values
// (0x840afe60, 48 bytes a type, 6 a value): the value's lowest, its highest, its step. A value's word carries it in
// its high half, as the firmware's effects read it. Nothing here is divided.
#ifndef BUILD_T_TAPE_PLATE_H
#define BUILD_T_TAPE_PLATE_H

// The row's width, and a value's place above the row's lowest, held to 0..width: the effect screen is handed place / width.
static inline int tt_width(const short* row) { return row[1] - row[0]; }
static inline int tt_place(const short* row, unsigned word) {
    int width = row[1] - row[0], at = (int)(word >> 16) - row[0];
    return at < 0 ? 0 : at > width ? width : at;
}

// A stored value held to its row; a row that is not filled (highest not above lowest) holds nothing.
static inline unsigned tt_held(const short* row, unsigned value) {
    int lowest = row[0], highest = row[1];
    if (highest <= lowest) return value;
    return (int)value < lowest ? (unsigned)lowest : (int)value > highest ? (unsigned)highest : value;
}

// Around a firmware effect's call on the audio thread: the wagon's own levels into the words the effect's code writes
// (the instrument's effect's), and back, with the instrument's put back as they stood.
enum { TT_LEVEL_WORDS = 4 };
static inline void tt_levels_in(volatile unsigned* shared, volatile unsigned* own, unsigned* kept) {
    for (int i = 0; i < TT_LEVEL_WORDS; ++i) { kept[i] = shared[i]; shared[i] = own[i]; }
}
static inline void tt_levels_out(volatile unsigned* shared, volatile unsigned* own, const unsigned* kept) {
    for (int i = 0; i < TT_LEVEL_WORDS; ++i) { own[i] = shared[i]; shared[i] = kept[i]; }
}

#endif
