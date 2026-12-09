#pragma once
#include "cpu.h"

/* One entry per recompiled function. ovl_id is -1 for code that is always
 * resident (main ARM9 binary, ITCM, DTCM). addr has bit 0 set for Thumb. */
typedef struct RecompFunc {
    int ovl_id;
    uint32_t addr;
    uint32_t size;
    void (*fn)(Cpu* c);
    const char* name;
} RecompFunc;

/* ovl_id of the runtime's own stand-ins for SDK routines that the real code
 * leaves with a `pop {pc}` (OS_IrqHandler_ThreadSwitch, dispatch.c's
 * hle_fallback): the interpreter continues at the word they popped. */
#define HLE_POPS_PC (-2)

extern const RecompFunc g_recomp_funcs[];
extern const unsigned g_recomp_func_count;
