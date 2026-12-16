#include <cstring>
#include <string>
// Host test of a sequencer per synth slot (module/build_r6_seq.cpp, release 0.33h2): a pick while the owner is on a
// synth slot is that slot's; coming back to the slot switches the synth to it, the sequencer before told STOP with its
// notes ended, the new one told ON when the sequencer was on; a slot with no memory, or with a name nobody has, leaves
// the sequencer and the memory alone; the drum's pick is no slot's; the file user/pf/.seqslots, written once the pick
// stands still, read at the next start, a broken one not used. Built and run as seqhost_test.cpp is
// (tools/tests/test_seqslots.py).
#include <cassert>
#include <string>
#include "../../../module/build_r6_seq.cpp"
volatile u32 op1f_usage_seq[128];                      // base 76: the usage unit's per-card tick total (a stand-in)
#include "seq_sim_r5.h"

static Op1fCard A, B;
static Op1fAsk A_ASKS[1], B_ASKS[1];
static Op1fSequencer A_SEQ, B_SEQ;
static std::string runs;                                // "a+" ON, "a-" STOP, in order
static int a_key(const Op1fKey* e) {
    if (e->what == (u32)OP1F_DOWN) op1f_note_on(&A, e->note, 100, 0);   // holds the note: never ends it itself
    return 1;
}
static void a_run(unsigned, unsigned how) { runs += how == 2u /* OP1F_RUN_SLOT */ ? "a@" + std::to_string(op1f_seq_slot()) + " " : how == (u32)OP1F_RUN_ON ? "a+ " : "a- "; }
static void b_tick(const Op1fTick*) {}
static void b_run(unsigned, unsigned how) { runs += how == (u32)OP1F_RUN_ON ? "b+ " : "b- "; }
static void card(Op1fCard* c, const char* name, Op1fAsk* asks, Op1fSequencer* q, void (*tick)(const Op1fTick*), int (*key)(const Op1fKey*),
                 void (*run)(unsigned, unsigned)) {
    memset(q, 0, sizeof *q); q->head.bytes = sizeof *q; strncpy(q->head.name, name, 15); q->tick = tick; q->key = key; q->run = run;
    memset(c, 0, sizeof *c); c->mark = OP1F_CARD_MARK; c->bytes = OP1F_CARD_LEVEL_5_BYTES; c->level = 5;
    strncpy(c->name, name, sizeof c->name - 1); c->asks = asks; c->ask_count = 1;
    asks[0].kind = OP1F_ASK_SEQUENCER; asks[0].bytes = sizeof *q; asks[0].what = q;
}
static std::string took() { std::string r = runs; runs.clear(); return r; }
static std::string synth() { return name_of(type_of_host(0)); }
static const char* const STOCK[7] = { "endless", "pattern", "tombola", "finger", "sketch", "arpeggio", "hold" };
static const char FILE_PATH[] = "user/pf/.seqslots";

// 0.33h4: the owner's way to a slot: the firmware writes the slot inside the key's down, the base switches at its up
// (the key thread), the frames after say the line.
static void go(u32 slot) {
    static const u32 KEYS[8] = {45, 46, 47, 16, 17, 18, 19, 20};
    sim_seq_slot(slot);
    op1f_seq_key_up(KEYS[slot]);
    sim_seq_frames(2);
}

int main() {
    mock_players_live = true;
    sim_seq_stock(STOCK, 7);
    card(&A, "cherd", A_ASKS, &A_SEQ, 0, a_key, a_run);
    card(&B, "maqam", B_ASKS, &B_SEQ, b_tick, 0, b_run);
    int a = sim_seq_add(&A, 0), b = sim_seq_add(&B, 0);
    u32 ta = (u32)(TYPE_FIRST + a), tb = (u32)(TYPE_FIRST + b);

    // A file from before: slot 3 names a sequencer nobody has, slot 4 one of the firmware's.
    mock_files[FILE_PATH] = ".\n.\nghost\npattern\n.\n.\n.\n.\n";
    sim_seq_instrument(0);
    sim_seq_slot(0);
    sim_seq_frames(3);                                  // the start: slot 1 has no memory, endless (type 0) stays
    assert(synth() == "endless" && took() == "");
    op1f_seq_key_up(2); sim_seq_frames(1);              // 0.33h7: the first key after the start: the slot looked at, a stock sequencer left off
    assert(synth() == "endless" && took() == "" && slot_seen == 0);

    // Slot 1: cherd picked and on. The memory is written once the pick stands still, not before.
    sim_seq_pick(ta);
    assert(took() == "a+ ");
    sim_seq_frames(2);
    assert(mock_files[FILE_PATH] == ".\n.\nghost\npattern\n.\n.\n.\n.\n");
    sim_seq_frames(70);
    assert(mock_files[FILE_PATH] == "cherd\n.\nghost\npattern\n.\n.\n.\n.\n");

    // Slot 2 has no memory: cherd stays, and is not slot 2's until it is picked there. maqam picked there is.
    go(1);
    assert(synth() == "cherd" && took() == "" && slot_names[1][0] == 0);
    sim_seq_pick(tb);
    assert(took() == "a- a- b+ ");                      // off, then the switch's own stop, as the unit's pick does
    sim_seq_frames(2);
    assert(std::string(slot_names[1]) == "maqam" && std::string(slot_names[0]) == "cherd");

    // Back and forth: the sequencer follows, the one before stopped first, the new one on.
    for (int i = 0; i < 3; ++i) {
        go(0);
        assert(synth() == "cherd" && took() == "b- b- a+ ");
        go(1);
        assert(synth() == "maqam" && took() == "a- a- b+ ");
    }

    // A key held on cherd when the owner goes to slot 2: its note is ended by the base at the stop.
    go(0); took(); sim_seq_played();
    assert(sim_seq_key(7, 100, 1) == 1 && std::string(sim_seq_played()) == "+60/100");
    go(1);
    assert(synth() == "maqam" && std::string(sim_seq_played()) == "-60");
    sim_seq_key(7, 0, 0);
    assert(std::string(sim_seq_played()) == "");

    // The sequencer switched off: the slot's sequencer comes back, and stays off (no ON told).
    took();
    mock_seq_on(0, 0);
    assert(took() == "b- ");
    go(0);
    assert(synth() == "cherd" && took() == "b- b- " && W8(ON_SYNTH) == 0);

    // A name nobody has (slot 3): the sequencer and the memory left alone. One of the firmware's (slot 4): switched to.
    go(2);
    assert(synth() == "cherd" && std::string(slot_names[2]) == "ghost");
    go(3);
    assert(synth() == "pattern");
    go(0);
    assert(synth() == "cherd");

    // The drum's pick is no slot's, and the synth's slot is not looked at while the unit is on the drum.
    sim_seq_instrument(1);
    sim_seq_pick(tb);
    sim_seq_slot(1);
    sim_seq_frames(3);
    assert(std::string(slot_names[0]) == "cherd" && synth() == "cherd");
    sim_seq_instrument(0); sim_seq_frames(2);
    assert(synth() == "cherd");                         // 0.33h4: back on the synth, nothing switched by a frame
    go(0); go(1);
    assert(synth() == "maqam");                         // slot 2's at its key

    // 0.33h7: a slot changed with no slot key's up (a sound loaded by MIDI): nothing by a frame nor a note key's up, the
    // next key's up the key thread hands in (the synth key) switches.
    took(); sim_seq_slot(0); sim_seq_frames(3); op1f_seq_key_up(31);
    assert(synth() == "maqam" && took() == "");
    op1f_seq_key_up(2); sim_seq_frames(2);
    assert(synth() == "cherd" && took() == "b- b- ");    // switched off since above: stays off

    // The disk mode open: the file waits. A pick on slot 3 takes the place of the name nobody has.
    go(2);
    mock_disk_open = true;
    sim_seq_pick(1);                                    // pattern
    sim_seq_frames(80);
    assert(mock_files[FILE_PATH] == "cherd\n.\nghost\npattern\n.\n.\n.\n.\n");
    mock_disk_open = false;
    sim_seq_frames(1);
    assert(mock_files[FILE_PATH] == "cherd\nmaqam\npattern\npattern\n.\n.\n.\n.\n");

    // The next start reads it; a file that is not eight lines of a name each is not used.
    assert(slots_parse("a\nb\n", 4) == 0 && slots_parse("cherd\n.\n.\n.\n.\n.\n.\n..\n", 21) == 0);
    assert(slots_parse("x y\n.\n.\n.\n.\n.\n.\n.\n", 18) == 0 && slots_parse(".\n.\n.\n.\n.\n.\n.\n.\nmore\n", 21) == 0);
    slots_read();
    assert(std::string(slot_names[0]) == "cherd" && std::string(slot_names[1]) == "maqam" && slot_names[7][0] == 0);
    mock_files[FILE_PATH] = "cherd\n";
    slots_read();
    assert(slot_names[0][0] == 0 && slot_names[1][0] == 0);
    // 0.33h7: the start with a pack's sequencer off (the firmware starts them off): switched on at the first key.
    sim_seq_pick(ta);
    mock_seq_on(0, 0); took();
    started_on_done = 0;
    op1f_seq_key_up(2); sim_seq_frames(1);
    assert(synth() == "cherd" && took() == "a+ " && W8(ON_SYNTH) == 1);
    op1f_seq_key_up(2);                                 // once a start
    assert(took() == "");
    // 0.33h8: the slot for a pack's settings per slot. Before the call no OP1F_RUN_SLOT; after it, a slot change tells
    // the synth's sequencer, also when both slots remember it (no switch) and when the new slot remembers none.
    strcpy(slot_names[4], "cherd"); strcpy(slot_names[5], "cherd"); slot_names[6][0] = 0; strcpy(slot_names[1], "maqam");
    go(4); took();
    go(5);
    assert(took() == "" && op1f_seq_slot() == 6);
    assert(op1f_seq_slot_changes(&A) == 1 && op1f_seq_slot_changes(0) == OP1F_BAD_NAME);
    go(4);
    assert(synth() == "cherd" && took() == "a@5 " && op1f_seq_slot() == 5);
    go(6);
    assert(synth() == "cherd" && took() == "a@7 ");
    go(1);                                              // maqam's slot: maqam did not ask, nothing told
    assert(synth() == "maqam" && took() == "a- a- b+ ");
    go(4);
    assert(synth() == "cherd" && took() == "b- b- a+ a@5 ");
    sim_seq_instrument(1); op1f_seq_key_up(46);         // on the drum: nothing
    assert(took() == "" && op1f_seq_slot() == 5);
    sim_seq_instrument(0);
    printf("seqslots host test: ok\n");
    return 0;
}
