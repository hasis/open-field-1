// The tape tracks' trains of fx train 19 (fx train/build_r15_tape.cpp) on the PC: the walk and the ceiling, the
// tape's value written and read back (and tape train 13's and snowtrain's form read), the keys on the mixer (the
// opening, a pick resting, a move, the values page, a hold, T1 to T4 and the mixer key), the view the page unit
// dresses. tests/test_fx_train_tape.py builds and runs it.
#include <cassert>
#include <cstdio>
#include "build_r6e_card.h"
#include "build_h_chain.h"
extern "C" { volatile unsigned char op1f_mixer_page, op1f_gui_selected_track; }   // our 8 tracks is there: eight tracks
#include "../fx train/build_r15_tape.cpp"

static Op1fInput key(unsigned what, unsigned k, int mine, unsigned mode = 3) {
    Op1fInput e = {};
    e.bytes = 40; e.what = what; e.key = k; e.mode = mode; e.mine = (unsigned)mine; e.thread = OP1F_KEY_THREAD;
    return e;
}
static Op1fInput turn(unsigned k, int detents, int shift = 0) {
    Op1fInput e = key(OP1F_TURN, k, 1);
    e.turn = detents * 1024; e.shift = (unsigned)shift;
    return e;
}
static Op1fFrame frame(int ours) {
    Op1fFrame f = {};
    f.bytes = 40; f.ms = mock_now_ms; f.mode = 3; f.page = ours ? &op1f_card_fx_train : 0; f.canvas = ours ? (void*)1 : 0;
    return f;
}

int main() {
    for (int t = 0; t < 11; ++t) for (int i = 0; i < 8; ++i) { mock_rows[24 * t + 3 * i] = 0; mock_rows[24 * t + 3 * i + 1] = 32767; }
    mock_rows[0] = 1000; mock_rows[1] = 30000;                // the delay's first value
    Op1fFrame f = frame(0);
    op1f_tape_frame(&f);                                      // the memory taken, the tape of the start read: none
    assert(live && ready && tracks == TRACKS && !any_live);
    for (int t = 0; t < TRACKS; ++t) assert(order_word[t] == ORDER_PLAIN && wagons[t][0].type == NONE);

    // The walk: none, delay, fazer, grid, mother, phone, punch; the ceiling for every track together.
    int full;
    assert(walk(0, 0, NONE, 1, &full) == 0 && !full && walk(0, 0, 0, 1, &full) == 10 && walk(0, 0, 2, 1, &full) == NO_PICK);
    assert(walk(0, 0, 0, -1, &full) == NONE);
    set_type(1, 0, 2); set_type(2, 0, 2);                     // two punches: 166,200 of 200,000
    assert(walk(0, 0, NONE, 1, &full) == 0);                  // the delay fits (22,400)
    assert(walk(0, 0, 0, 1, &full) == 10 && walk(0, 0, 10, 1, &full) == NO_PICK && full);   // fazer fits, the rest does not
    wagons[2][0].coupled = 0;                                 // uncoupled costs nothing
    assert(cost(-1, -1, NONE) == 83100u && walk(0, 0, 10, 1, &full) == 1);
    clear_all();

    // The tape's value: written, read back; a mother kept; a value of tape train 13's and snowtrain's form.
    set_type(0, 1, 5); wagons[0][1].params[0] = 1234u << 16; wagons[0][1].coupled = 0;
    set_type(5, 3, 0); move(5, 3, -1); move(5, 3, -1);
    char out[TEXT_BYTES];
    value_write(out);
    assert(!strcmp(out, "[1,[50462976,null,[\"mother\",0,1234,0,17000,17000],null,null],null,null,null,null,[33620736,null,null,null,[\"delay\",1,8000,8000,8000,8000]],null,null]"));
    clear_all();
    assert(value_read(out) && wagons[0][1].type == 5 && !wagons[0][1].coupled && (wagons[0][1].params[0] >> 16) == 1234);
    assert(wagons[5][3].type == 0 && knob_at(5, 1) == 3 && wagons[5][0].type == NONE);
    assert(value_read("[1,[50462976,[\"fazer\",1,1,2,3,40000],[\"spring\",1,0,0,0,0],null,null],null,null,null,null,null,null,null]"));
    assert(wagons[0][0].type == 10 && (wagons[0][0].params[3] >> 16) == 32767 && wagons[0][1].type == NONE);   // held to its row; spring not offered: empty
    assert(!value_read("[2,null]") && wagons[0][0].type == 10);   // another form: the trains as they were
    assert(!value_read("[1,[50462976,[\"delay\",1,1,2,3"));      // cut short
    clear_all();
    char t13[TEXT_BYTES];                                     // tape train 13 / snowtrain 22 wrote this form
    strcpy(t13, "[1,null,[50462976,[\"grid\",1,8000,8000,18000,18000],null,null,null],null,null,null,null,null,null]");
    assert(value_read(t13) && wagons[1][0].type == 1);
    clear_all();

    // On the mixer: shift + the 2nd knob's click opens track 2's train (with the mixer key held: track 6).
    assert(op1f_tape_input(&(Op1fInput&)(const Op1fInput&)key(OP1F_DOWN, KEY_CLICK0 + 1, 0)) == -1);   // a click: not ours
    Op1fInput e = key(OP1F_DOWN_SHIFT, KEY_CLICK0 + 1, 0);
    assert(op1f_tape_input(&e) == 1 && view == VIEW_TRAIN && track == 1 && mock_shown == &mock_doc);
    e = key(OP1F_DOWN, KEY_CLICK0, 0, 1);
    assert(op1f_tape_input(&e) == -1);                        // the synth's keys are fx train's
    f = frame(1); op1f_tape_frame(&f);
    Op1fChainView v;
    assert(op1f_tape_view(&v) && v.slot == 1 && v.mirror == -1 && v.cost_percent == 0 && v.type[0] == NONE);

    // A turn shows the pick at once and builds it when the knob rests.
    e = turn(2, 2);
    assert(op1f_tape_input(&e) == 1 && pend[2] == 10 && wagons[1][2].type == NONE);
    op1f_tape_view(&v); assert(v.type[2] == 10 && v.turn_knob == 2);
    mock_now_ms += 200; f = frame(1); f.ms = mock_now_ms; op1f_tape_frame(&f);
    assert(wagons[1][2].type == 10 && pend[2] == NO_PICK && changes > 0);
    op1f_tape_view(&v); assert(v.cost_percent == 8);          // 16,800 of 200,000

    // The sound: the train runs on its track's buffer, and what it changed goes into the tape's sums.
    assert(any_live == 1u << (1 * 4 + 2) && mock_built[10] == 1);
    op1f_tapetrain_block();
    assert(mock_runs == 1 && mock_tracks[128] == 11 && mock_sums[0][0] == 11 && mock_sums[1][0] == 0);
    op1f_tape_mixer(0, 0);                                    // our call at the tape mixer's place (8 tracks away)
    assert(mock_mixed == 1 && mock_runs == 2 && mock_sums[0][0] == 22);
    set_type(4, 0, TYPE_DELAY); f = frame(1); op1f_tape_frame(&f);   // track 5: a delay, with a region of its own
    assert(live[4][0].obj && live[4][0].kind == STATE_DELAY && live[4][0].region != 0 && tk.regions == 1);
    int share[4 * 128] = {};
    op1f_tapetrain_ext_block(share);                          // 8 tracks hands tracks 5 to 8's shares
    assert(share[0] == 1 && mock_sums[0][0] == 23 && mock_delay_entry[0] == 0);   // the delay's entry put back after its call
    set_type(4, 0, NONE); f = frame(1); op1f_tape_frame(&f);
    assert(!live[4][0].obj && !(any_live & 1u << 16));

    // Shift + turn moves the wagon; the knob carries it.
    e = turn(2, -1, 1); op1f_tape_input(&e);
    assert(knob_at(1, 1) == 2 && knob_at(1, 2) == 1);
    e = turn(2, -1, 0); op1f_tape_input(&e);                  // the same knob inside the carry: no pick
    assert(pend[1] == NO_PICK && pend[2] == NO_PICK);
    mock_now_ms += 700;

    // A click opens the values page; its knob turns a value; the mixer key back, then out.
    e = key(OP1F_DOWN, KEY_CLICK0 + 1, 1);
    assert(op1f_tape_input(&e) == 1 && view == VIEW_VALUES && values_knob == 2 && mock_shown == 0);
    f = frame(1); op1f_tape_frame(&f); assert(mock_paints == 1 && !train_up);
    Op1fValuesView vv; assert(values_view(&vv) && !strcmp(vv.title, "fazer") && vv.value[0] == per_cent(10, 0, 7802u << 16));
    e = turn(0, 3); op1f_tape_input(&e);
    assert((int)(wagons[1][2].params[0] >> 16) == 7802 + 3 * (32767 >> 6));
    e = key(OP1F_DOWN_SHIFT, KEY_CLICK0, 1); op1f_tape_input(&e);
    assert((wagons[1][2].params[1] >> 16) == 2010);           // random, the unit's own
    e = key(OP1F_DOWN, KEY_MIXER, 1);
    assert(op1f_tape_input(&e) == 1 && view == VIEW_TRAIN && mock_shown == &mock_doc);

    // A hold uncouples; a pressed knob turned arms none.
    e = key(OP1F_DOWN, KEY_PRESS0 + 1, 1); op1f_tape_input(&e);
    mock_now_ms += 450; f = frame(1); f.ms = mock_now_ms; op1f_tape_frame(&f);
    assert(!wagons[1][2].coupled);
    e = key(OP1F_UP, KEY_PRESS0 + 1, 1); op1f_tape_input(&e);
    e = key(OP1F_DOWN, KEY_CLICK0 + 1, 1); op1f_tape_input(&e);
    assert(view == VIEW_TRAIN);                               // the click after a hold is swallowed

    // T1 to T4: the half shown, the shown track's key its partner.
    assert(track_key(1, 1, 8) == 5 && track_key(5, 1, 8) == 1 && track_key(1, 3, 8) == 3 && track_key(5, 0, 8) == 4 && track_key(2, 2, 4) == 2);
    e = key(OP1F_DOWN, KEY_T1 + 1, 1);
    assert(op1f_tape_input(&e) == 1 && track == 5 && view == VIEW_TRAIN);

    // The tape's value set behind the changes, KEEP_MS after the last.
    mock_now_ms += 600; f = frame(1); f.ms = mock_now_ms; op1f_tape_frame(&f);
    assert(strstr(mock_value, "\"fazer\",0") != 0);

    // The mixer key closes; the base closing the page (a mode change) closes ours too.
    e = key(OP1F_DOWN, KEY_MIXER, 1);
    assert(op1f_tape_input(&e) == 1 && view == VIEW_CLOSED && mock_closes == 1);
    e = key(OP1F_DOWN_SHIFT, KEY_CLICK0 + 3, 0); op1f_tape_input(&e);
    assert(view == VIEW_TRAIN && track == 3);
    for (int i = 0; i < GONE_FRAMES; ++i) { f = frame(0); op1f_tape_frame(&f); }
    assert(view == VIEW_CLOSED && !train_up);

    // Reshow: opened with keys held, a mode change into the tape mode closes it before any key of it: shown again,
    // once; a key of the page, or another page, or the base's top page asked, and it is not.
    assert(reshow(1, 0, 0, MODE_TAPE, MODE_MIXER) && !reshow(0, 0, 0, MODE_TAPE, MODE_MIXER) && !reshow(1, 1, 0, MODE_TAPE, MODE_MIXER));
    assert(!reshow(1, 0, 1, MODE_TAPE, MODE_MIXER) && !reshow(1, 0, 0, 0, MODE_MIXER) && !reshow(1, 0, 0, MODE_MIXER, MODE_MIXER));
    e = key(OP1F_DOWN_SHIFT, KEY_CLICK0 + 2, 0); op1f_tape_input(&e);
    assert(view == VIEW_TRAIN && track == 2 && keep);
    int shows = mock_shows;
    for (int i = 0; i < GONE_FRAMES; ++i) { f = frame(0); f.mode = MODE_TAPE; op1f_tape_frame(&f); }
    assert(view == VIEW_TRAIN && mock_shows == shows + 1 && !keep && opened_mode == MODE_TAPE);
    for (int i = 0; i < GONE_FRAMES; ++i) { f = frame(0); f.mode = MODE_MIXER; op1f_tape_frame(&f); }
    assert(view == VIEW_CLOSED && mock_shows == shows + 1);   // once only
    e = key(OP1F_DOWN_SHIFT, KEY_CLICK0 + 2, 0); op1f_tape_input(&e);
    e = turn(0, 1); op1f_tape_input(&e);                      // a knob of the page touched
    for (int i = 0; i < GONE_FRAMES; ++i) { f = frame(0); f.mode = MODE_TAPE; op1f_tape_frame(&f); }
    assert(view == VIEW_CLOSED);
    puts("fx train tape trains host test: ok");
}
