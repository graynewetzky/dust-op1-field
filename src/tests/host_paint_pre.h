// Included ahead of module/build_r6b_paint.cpp (the base's painting helpers, compiled for the computer), as LOWLIFE's
// page test does: the card header refuses a computer's addresses, so its guard is set here. The helpers are renamed so
// the test's checking stand-ins, which carry the base's names, can call them.
#define OP1F_BUILD_R1_CARD_H
#define OP1F_NAMED(x)
#define op1f_paint_box base_paint_box
#define op1f_paint_block base_paint_block
#define op1f_paint_text base_paint_text
