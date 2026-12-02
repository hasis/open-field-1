// The sequencer unit (module/build_r6_seq.cpp, with tools/tests/host/mock_seq_r5.h) driven on the PC as the firmware
// drives it: the packs' sequencers put in the list, one chosen for an instrument and switched on, the clock's pulses,
// the keys, the stop. Included after the unit, in its own file of the test; what it offers is plain C names, so that
// packs built in other files of the test (each its own, as on the unit) meet the unit only through the base's names.
//   sim_seq_add(card, ask)      the card in the next slot, its ask `ask` (a sequencer) registered as the next number
//   sim_seq_choose(host, n)     the unit on `host` (0 synth, 1 drum), the registration n chosen there and switched on
//   sim_seq_instrument(host)    the unit on `host`, nothing chosen
//   sim_seq_pulse()             one pulse of the clock to the chosen sequencer of the instrument the unit is on
//   sim_seq_key(key, vel, down) a key of the keyboard (0 to 23; the octave as mock_octave), answers whether it was taken
//   sim_seq_stop()              the chosen sequencer of the instrument the unit is on stopped (run STOP, its notes ended)
//   sim_seq_played()            what reached the instrument since the last call, "+60/100 -60 ..."
static u32 sim_pulse;

extern "C" int sim_seq_add(const Op1fCard* card, unsigned ask) {
    u32 slot = op1f_cards_2.count++;
    op1f_cards_2.slots[slot].card = card;
    u32 n = op1f_seq_registered;
    reg[n].slot = slot; reg[n].ask = ask; reg[n].table = (const Op1fSequencer*)card->asks[ask].what;
    for (u32 i = 0; i < (u32)NAME_ROOM; ++i) reg[n].name[i] = reg[n].table->head.name[i];
    op1f_seq_registered = n + 1;
    if (W32(TEMPO) == 0) { float f = 120.0f; u32 b; memcpy(&b, &f, 4); W32(TEMPO) = b; W32(PERIOD) = 60211200u; }
    return (int)n;
}
extern "C" void sim_seq_instrument(unsigned host) { W32(INSTRUMENT) = host; }
extern "C" void sim_seq_choose(unsigned host, int n) {
    W32(INSTRUMENT) = host;
    op1f_seq_switch((u32)(TYPE_FIRST + n));
    W8(host == 0 ? ON_SYNTH : ON_DRUM) = 1;
    ctl_on(0, 1);
    sim_pulse = 0;
}
extern "C" void sim_seq_pulse() {
    seq_tick(&players[host_now()], sim_pulse);
    sim_pulse = sim_pulse + 1u == (u32)PULSE_WRAP ? 0u : sim_pulse + 1u;
}
extern "C" int sim_seq_key(int key, unsigned velocity, int down) {
    Player* p = &players[host_now()];
    return down ? seq_key_down(p, key, 0, 1, velocity) : seq_key_up(p, key, 1);
}
extern "C" void sim_seq_stop() { seq_stop(&players[host_now()]); }
extern "C" const char* sim_seq_played() {
    static std::string out;
    out.clear();
    for (size_t i = 0; i < mock_played.size(); ++i) { if (i) out += ' '; out += mock_played[i]; }
    mock_played.clear();
    return out.c_str();
}

// 0.33h2, a sequencer per synth slot: the unit's own pick as the firmware makes it. mock_seq_on: the instrument's
// sequencer on (a pack's controller told) or off (its player stopped). mock_seq_choose: off, then the switch as the
// stub at the firmware's switch takes it: counted, a pack's type to op1f_seq_switch, a type of the firmware's with
// the player before stopped and none of ours in the word.
static void mock_seq_on(void*, int on) {
    u32 host = host_now();
    W8(host == 0 ? ON_SYNTH : ON_DRUM) = (u8)on;
    if (on) { if (registered_of(type_of_host(host)) >= 0) ctl_on(0, 1); return; }
    Player* now = (Player*)mock_current_player();
    if (now) seq_stop(now);
}
static void mock_seq_choose(void* manager, u32 type) {
    mock_seq_on(manager, 0);
    op1f_seq_switches = op1f_seq_switches + 1u;
    if (registered_of(type) >= 0) { op1f_seq_switch(type); return; }
    Player* now = (Player*)mock_current_player();
    if (now) seq_stop(now);
    mock_player_word = 0;
    W32(TYPE_WORDS + 4u * host_now()) = type;
}
//   sim_seq_stock(names, n)     the firmware's own sequencers in its catalog: n names, their types 0 to n - 1
//   sim_seq_pick(type)          the owner's pick of a type for the instrument the unit is on, switched on (the list's)
//   sim_seq_slot(slot)          the owner on synth slot `slot`
//   sim_seq_frames(n)           n frames of the display thread, 20 ms each
extern "C" void sim_seq_stock(const char* const* names, unsigned n) {
    for (u32 i = 0; i < n; ++i) { W32(CATALOG + 8u * i) = (u32)names[i]; W32(CATALOG + 8u * i + 4u) = i; }
}
extern "C" void sim_seq_pick(unsigned type) { mock_seq_choose(0, type); mock_seq_on(0, 1); }
extern "C" void sim_seq_slot(unsigned slot) { W32(GUI_SLOT) = slot; }
extern "C" void sim_seq_frames(int n) { for (int i = 0; i < n; ++i) { mock_now_ms += 20; op1f_seq_frame(); } }
