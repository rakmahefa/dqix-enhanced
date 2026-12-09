/* Generated dispatch remains authoritative over native HLE. A size-zero
 * entry deliberately selects interpretation. */
#include <stdint.h>
#include <stdio.h>
#include "nds.h"
#include "dispatch.h"
#include "threads_hle.h"

static uint8_t rom_header[16];
uint8_t* g_rom = rom_header;
size_t g_rom_size = sizeof rom_header;
uint8_t g_main_ram[MAIN_RAM_SIZE];
uint32_t g_overlay_gen;
static Cpu arm9, arm7;
Core g_c9 = { .id = 0, .name = "ARM9", .cpu = &arm9, .bus = NULL };
Core g_c7 = { .id = 1, .name = "ARM7", .cpu = &arm7, .bus = NULL };
static unsigned hle_hits, generated_hits, interp_hits;

static void generated(Cpu* c) { (void)c; generated_hits++; }
const RecompFunc g_recomp_funcs[] = {
    { -1, 0x020C7D34u, 0, generated, "explicitly interpreted" },
    { -1, 0x020C7D80u, 4, generated, "generated wrapper" },
};
const unsigned g_recomp_func_count = 2;
const RecompFunc g_recomp7_funcs[1] = {{ -1, 0, 0, NULL, "empty ARM7 table" }};
const unsigned g_recomp7_func_count = 0;

void hle_OS_SaveContext(Cpu* c) { (void)c; hle_hits++; }
void hle_OS_LoadContext(Cpu* c) { (void)c; hle_hits++; }
void hle_OS_IrqHandler_ThreadSwitch(Cpu* c) { (void)c; }
void fn_a7w_037fca58(Cpu* c) { (void)c; }
void fn_a7w_037fca8c(Cpu* c) { (void)c; }
void fn_a7w_037fb528(Cpu* c) { (void)c; }
void interp_call(Core* k, uint32_t target) { (void)k; (void)target; interp_hits++; }
void rt_log(int level, const char* fmt, ...) { (void)level; (void)fmt; }

int main(void) {
    dispatch_init();
    if (!threads_hle_find(&g_c9, 0x020C7D34u) ||
        !threads_hle_find(&g_c9, 0x020C7D80u)) return 1;
    if (dispatch_find(&g_c9, 0x020C7D34u) != NULL) return 2;
    dispatch_call(&arm9, 0x020C7D34u, 0x02001000u);
    if (hle_hits || interp_hits != 1 || generated_hits) return 3;

    const RecompFunc* f = dispatch_find(&g_c9, 0x020C7D80u);
    if (!f || f->fn != generated || f->size != 4) return 4;
    dispatch_call(&arm9, 0x020C7D80u, 0x02001000u);
    if (generated_hits != 1 || hle_hits || interp_hits != 1) return 5;

    puts("thread HLE generated-table precedence and explicit-interpreter override: passed");
    return 0;
}
