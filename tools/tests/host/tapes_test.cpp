// Host test of the base's per-tape folders (module/build_m3_folders.cpp, base 21): TE's tape clone and delete carried
// into the folders whose word `shown` has OP1F_FOLDER_PER_TAPE.
// The card header holds the sizes of four-byte addresses, so it is built for a 32-bit target: emscripten and node,
//   em++ -std=c++11 -DOP1F_HOST -sNODERAWFS=1 -I module -I tools/tests/host tools/tests/host/tapes_test.cpp -o /tmp/tapes_test.js && node /tmp/tapes_test.js
// or, where the PC's compiler has -m32, c++ -std=c++11 -m32 with the same -D and -I. VERBOSE=1 prints the base's lines.
#include <cassert>
#include "../../../module/build_m3_folders.cpp"

static const Op1fFolder A_FOLDERS[] = { { "markers", "markers", OP1F_FOLDER_SHOWN | OP1F_FOLDER_PER_TAPE } };
static const Op1fFolder B_FOLDERS[] = { { "songs", "songs", OP1F_FOLDER_SHOWN }, { "trains", "trains", OP1F_FOLDER_PER_TAPE } };
static const Op1fCard A = { OP1F_CARD_MARK, OP1F_CARD_LEVEL_3_BYTES, 3, 1, "a", 0, 0, 0, 0, A_FOLDERS, 1 };
static const Op1fCard B = { OP1F_CARD_MARK, OP1F_CARD_LEVEL_3_BYTES, 3, 1, "b", 0, 0, 0, 0, B_FOLDERS, 2 };
Op1fCards op1f_cards = { 2, 0, { { &A, 0, 0 }, { &B, 0, 0 } } };
u32 op1f_cards_used() { return 3; }
int op1f_cards_slot(const Op1fCard* card) { return card == &A ? 0 : card == &B ? 1 : -1; }
u32 op1f_cards_calling() { return 0; }

int main() {
    op1f_folders_settle();
    assert(folders[0].shown && folders[0].per_tape);
    assert(folders[1].shown && !folders[1].per_tape);
    assert(!folders[2].shown && folders[2].per_tape);                             // bit 1 alone: per tape, not shown
    std::string big(10000, 'x'); big[9999] = 'e';                                   // more than one chunk
    mock_disk["user/pf/markers/tape1.txt"] = "op1f markers 1\n";
    mock_disk["user/pf/markers/tape1.mtk"] = std::string("MTK1\0\0bin", 9);
    mock_disk["user/pf/markers/tape10.txt"] = "ten";
    mock_disk["user/pf/markers/song.mid"] = "m";
    mock_disk["user/pf/markers/tape3.txt"] = "stale";
    mock_disk["user/pf/markers/tape3.old"] = "stale";
    mock_make_folders("user/pf/markers/tape1.dir/");                               // a folder inside: left alone
    mock_disk["user/pf/trains/tape1.txt"] = big;
    mock_disk["user/pf/songs/tape1.txt"] = "not per tape";
    assert(op1f_folders_tapes() == 0);

    note_tape(TAPE_CLONE, 0, 2);                                                    // tape 1 -> tape 3
    assert(op1f_folders_tapes() == 1);
    assert(mock_disk["user/pf/markers/tape3.txt"] == "op1f markers 1\n");
    assert(mock_disk["user/pf/markers/tape3.mtk"].size() == 9 && mock_disk["user/pf/markers/tape3.mtk"] == mock_disk["user/pf/markers/tape1.mtk"]);
    assert(!mock_disk.count("user/pf/markers/tape3.old"));                        // no source: removed
    assert(mock_disk["user/pf/markers/tape10.txt"] == "ten" && !mock_disk.count("user/pf/markers/tape30.txt"));
    assert(mock_disk["user/pf/trains/tape3.txt"] == big);
    assert(!mock_disk.count("user/pf/songs/tape3.txt"));                          // a folder that does not ask
    assert(!mock_disk.count("tmp/op1f_tape.part") && !mock_is_folder("user/pf/markers/tape3.dir"));
    assert(op1f_folders_tapes() == 1);                                              // nothing new

    mock_disk_open = 1; note_tape(TAPE_DELETE, 0, 0);                               // a delete from the computer: waits
    assert(op1f_folders_tapes() == 1 && mock_disk.count("user/pf/markers/tape1.txt"));
    mock_disk_open = 0;
    assert(op1f_folders_tapes() == 2);
    assert(!mock_disk.count("user/pf/markers/tape1.txt") && !mock_disk.count("user/pf/markers/tape1.mtk") && !mock_disk.count("user/pf/trains/tape1.txt"));
    assert(mock_disk["user/pf/markers/tape10.txt"] == "ten" && mock_disk.count("user/pf/markers/tape3.txt") && mock_disk.count("user/pf/songs/tape1.txt"));

    note_tape(TAPE_CLONE, 9, 1);                                                    // out of range: not noted
    assert(op1f_folders_tapes() == 2);
    for (int i = 0; i < 20; ++i) note_tape(TAPE_DELETE, 4, 4);                      // more than the ring: 4 passed over
    assert(op1f_folders_tapes() == 22);
    puts("tapes host test: ok");
}
