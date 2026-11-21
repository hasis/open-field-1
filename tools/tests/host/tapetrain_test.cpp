// Host test of tape train 12's value (module/build_t_tape.cpp): the trains written as the tape's value tape_train and
// read back, a value of another form refused with the trains left as they were, and tape train 10's file read.
//   em++ -std=c++11 -DOP1F_HOST -I module tools/tests/host/tapetrain_test.cpp -o <out>.js && node <out>.js
// tools/tests/test_tapes.py runs it so where both are at hand.
#include <cassert>
#include <cstdio>
#include <cstring>
#include <string>
#include "../../../module/build_t_tape.cpp"

// The rows of the firmware's table, as the test has them: every value from 0 to 30000 (the delay's first from 1000).
extern const short tt_host_rows[TYPES * 24];
const short tt_host_rows[TYPES * 24] = { 1000, 30000, 1, 0, 30000, 1, 0, 30000, 1, 0, 30000, 1 };
const Op1fCard op1f_card_tape_train = {};
volatile u32 op1f_mother_base;                      // fx train there: MOTHER offered
static std::string file_text;
extern "C" void op1f_log(int, const char*, int, const char*, ...) {}
extern "C" unsigned op1f_ms() { return 0; }
extern "C" int op1f_read(const Op1fCard*, unsigned, const char*, void* b, unsigned room) {
    if (file_text.empty()) return OP1F_NO_FILE;
    memcpy(b, file_text.data(), file_text.size()); return (int)file_text.size();
}
extern "C" int op1f_write(const Op1fCard*, unsigned, const char*, const void*, unsigned n) { return (int)n; }
extern "C" int op1f_value_get(const Op1fCard*, unsigned, unsigned, const char*, char*, unsigned) { return OP1F_NO_FILE; }
extern "C" int op1f_value_set(const Op1fCard*, unsigned, unsigned, const char*, const char*) { return 0; }
extern "C" void* op1f_picture(const Op1fCard*, const char*) { return 0; }
extern "C" int op1f_page_open(const Op1fCard*, void*) { return 0; }
extern "C" void op1f_page_close(const Op1fCard*) {}
extern "C" int op1f_text(void*, const char*, const char*, int) { return 0; }

int main() {
    static Live host_live[TRACKS][WAGONS]; live = host_live;                      // tape train 12: its working memory, here the test's own
    clear_trains();
    text_of(st.text);
    assert(!strcmp(st.text, "[1,null,null,null,null,null,null,null,null]"));
    set_type(0, 1, 3);                                                              // track 1, 2nd knob: phone
    wagons[0][1].params[2] = 1234u << 16;
    set_type(5, 0, TYPE_MOTHER); wagons[5][0].coupled = 0;                          // track 6: MOTHER, parked
    set_type(5, 3, TYPE_DELAY); wagons[5][3].params[0] = 1500u << 16;
    order_word[5] = 0x00010203u;                                                    // reversed
    text_of(st.text);
    std::string v = st.text;
    assert(v.size() < 2048);
    clear_trains();
    assert(parse_value(v.c_str()));
    assert(wagons[0][1].type == 3 && wagons[0][1].coupled && (wagons[0][1].params[2] >> 16) == 1234 && (wagons[0][1].params[5] >> 16) == 8000);
    assert(wagons[5][0].type == TYPE_MOTHER && !wagons[5][0].coupled && order_word[5] == 0x00010203u && order_word[0] == ORDER_PLAIN);
    assert(wagons[5][3].type == TYPE_DELAY && (wagons[5][3].params[0] >> 16) == 1500);
    text_of(st.text);
    assert(v == st.text);                                                           // the same again
    std::string spaced;                                                             // a value back from a file, with blanks
    for (char ch : v) { spaced += ch; if (ch == ',') spaced += ' '; }
    clear_trains();
    assert(parse_value(spaced.c_str()) && wagons[0][1].type == 3);
    assert(parse_value("[1,null,null,null,null,null,null,null,[50462976,[\"delay\",1,5,0,0,0],null,null,null]]") && (wagons[7][0].params[0] >> 16) == 1000);   // held to the row as read
    assert(!parse_value("[2,null,null,null,null,null,null,null,null]") && wagons[7][0].type == TYPE_DELAY);   // another version: left as they were
    assert(!parse_value("null") && !parse_value("[1,null]") && !parse_value("") && wagons[7][0].type == TYPE_DELAY);
    assert(parse_value("[1,null,null,null,null,null,null,null,[50462976,[\"nitro\",1,1,2,3,4],null,null,[\"grid\",1,1,2,3,40000]]]"));
    assert(wagons[7][0].type == NONE && wagons[7][3].type == 1 && (wagons[7][3].params[3] >> 16) == 32767);   // an unknown effect left out; a value past 32767 held to it
    file_text = "op1f tape train 1\norder 2 4 3 2 1\n2 1 fazer 1 1 2 3 4 5 6 7 8\n";  // tape train 10's file
    assert(load_file(0));
    assert(wagons[1][0].type == 10 && (wagons[1][0].params[3] >> 16) == 4 && order_word[1] == 0x00010203u && wagons[7][3].type == NONE);
    // tape train 13: fx train 19's view of the open track (the wagons in their order, a pick shown at once), closed by the plate
    for (int k = 0; k < WAGONS; ++k) pending[k] = NO_PICK;
    pending[2] = 2; page_track = 5; fx_page = 1; turn_knob = -1; order_word[5] = 0x00010203u;   // reversed
    Op1fChainView cv; op1f_tapetrain_train_view(&cv);
    assert(op1f_tapetrain_train_open() && cv.open && cv.known && cv.slot == 5 && cv.mirror == -1 && cv.order[0] == 3 && cv.order[3] == 0);
    assert(cv.type[0] == wagons[5][0].type && cv.type[2] == 2 && cv.coupled[0] == wagons[5][0].coupled && cv.turn_knob == -1);
    plate_screen = 23; assert(!op1f_tapetrain_train_open()); plate_screen = 0;
    fx_page = 0; op1f_tapetrain_train_view(&cv); assert(!cv.open && !op1f_tapetrain_train_open());
    puts("tape train value host test: ok");
}
