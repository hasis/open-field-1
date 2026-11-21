/* Made for OS 1.7.3. The pack `tape train`, the plate (module/build_t_tape.cpp says what it is): our two stubs at the
 * entries of the two functions every effect screen of the firmware takes its numbers from.
 *
 *   op1f_tt_values_entry   0x8d5156d0, the effect's eight values as numbers from 0 to 1. R0 is a sound slot.
 *   op1f_tt_levels_entry   0x8d5154e8, the effect's levels. R0 is how many are wanted.
 *
 * A jump stands at each entry; the instructions under it (eight bytes: the function makes its frame, saves its
 * registers and takes its stack) are copied by the loader from the running firmware into the stub's room, with a jump
 * back behind them. Each stub lets the firmware's function run whole and then hands its answer, the list, to the C
 * function, which fills the list again from the wagon whose plate is up and changes nothing otherwise.
 *
 * How the firmware's function comes back here: RETS is pointed at the stub's second half before the jump into the
 * room. The first instruction in the room is the function's own LINK, which saves that RETS; its UNLINK and RTS
 * return to the second half with the stack as the stub left it. The caller's RETS and the argument are pushed first,
 * and twelve bytes are taken under them: compiled code may write its arguments into the twelve bytes above its
 * caller's stack pointer (the values function does), and the C function is called with the same twelve.
 * Compiled code keeps R4 to R7, P3 to P5, FP and SP, which is all the callers (the effect screens' draw functions)
 * rely on. Display thread only; no loop of the firmware's is live at either entry (both are called as functions).
 */
.section .text
.align 2

.global op1f_tt_values_entry
.type op1f_tt_values_entry, STT_FUNC
op1f_tt_values_entry:
    [--SP] = RETS;
    [--SP] = R0;
    SP += -12;
    P1.H = .Lvalues_after;
    P1.L = .Lvalues_after;
    R2 = P1;
    RETS = R2;
    P2.H = op1f_tt_values_room;
    P2.L = op1f_tt_values_room;
    JUMP (P2);                              /* the firmware's function, whole; R0 as it came */
.Lvalues_after:
    CALL op1f_tt_plate_values;              /* FloatList* (FloatList* list): answers the list */
    SP += 16;
    RETS = [SP++];
    RTS;
.size op1f_tt_values_entry, .-op1f_tt_values_entry

.global op1f_tt_levels_entry
.type op1f_tt_levels_entry, STT_FUNC
op1f_tt_levels_entry:
    [--SP] = RETS;
    [--SP] = R0;
    SP += -12;
    P1.H = .Llevels_after;
    P1.L = .Llevels_after;
    R2 = P1;
    RETS = R2;
    P2.H = op1f_tt_levels_room;
    P2.L = op1f_tt_levels_room;
    JUMP (P2);
.Llevels_after:
    R1 = [SP + 12];                         /* how many were wanted */
    CALL op1f_tt_plate_levels;              /* FloatList* (FloatList* list, int count) */
    SP += 16;
    RETS = [SP++];
    RTS;
.size op1f_tt_levels_entry, .-op1f_tt_levels_entry

/* The trampolines' rooms, in the pack's zeroed data: the eight bytes each copies, and eight for the jump back. */
.section .bss
.balign 4
.global op1f_tt_values_room
.type op1f_tt_values_room, STT_OBJECT
op1f_tt_values_room:
    .space 16
.size op1f_tt_values_room, .-op1f_tt_values_room
.global op1f_tt_levels_room
.type op1f_tt_levels_room, STT_OBJECT
op1f_tt_levels_room:
    .space 16
.size op1f_tt_levels_room, .-op1f_tt_levels_room
