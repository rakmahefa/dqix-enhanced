/* Prove the production dispatcher's HLE fallback with the Android template's
 * empty generated ARM9/ARM7 tables. */
#include <stdarg.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include "nds.h"
#include "dispatch.h"

const RecompFunc* dispatch_find(Core* k, uint32_t addr);

static uint8_t rom_header[16];
uint8_t* g_rom = rom_header;
size_t g_rom_size = sizeof rom_header;
uint8_t g_main_ram[MAIN_RAM_SIZE];
uint32_t g_overlay_gen;
static Cpu arm9, arm7;
Core g_c9 = { .id = 0, .name = "ARM9", .cpu = &arm9, .bus = NULL };
Core g_c7 = { .id = 1, .name = "ARM7", .cpu = &arm7, .bus = NULL };

const RecompFunc g_recomp_funcs[1] = {{ -1, 0, 0, NULL, "empty ARM9 table" }};
const unsigned g_recomp_func_count = 0;
const RecompFunc g_recomp7_funcs[1] = {{ -1, 0, 0, NULL, "empty ARM7 table" }};
const unsigned g_recomp7_func_count = 0;

static unsigned hits[6], interpreted;
static uint32_t last_interpreted;
static void hit(unsigned i, Cpu* c) { hits[i]++; c->r[0] = 0xA9000000u | i; }
void hle_OS_SaveContext(Cpu* c) { hit(0, c); }
void hle_OS_LoadContext(Cpu* c) { hit(1, c); }
void hle_OS_IrqHandler_ThreadSwitch(Cpu* c) { hit(2, c); }
void fn_a7w_037fca58(Cpu* c) { hit(3, c); }
void fn_a7w_037fca8c(Cpu* c) { hit(4, c); }
void fn_a7w_037fb528(Cpu* c) { hit(5, c); }
void interp_call(Core* k, uint32_t target) {
    (void)k; interpreted++; last_interpreted = target;
}
void rt_log(int level, const char* fmt, ...) { (void)level; (void)fmt; }

static int failures;
#define CHECK(x) do { if (!(x)) { \
    fprintf(stderr, "FAIL %s:%d: %s\n", __FILE__, __LINE__, #x); failures++; \
} } while (0)

static void call_hle(int arm7_cpu, uint32_t addr, unsigned slot) {
    Cpu* c = arm7_cpu ? &arm7 : &arm9;
    memset(c, 0, sizeof *c);
    hits[slot] = 0; interpreted = 0;
    if (arm7_cpu) dispatch7_call(c, addr, 0x02001000u);
    else dispatch_call(c, addr, 0x02001000u);
    CHECK(hits[slot] == 1);
    CHECK(c->r[0] == (0xA9000000u | slot));
    CHECK(interpreted == 0);
}

int main(void) {
    dispatch_init();
    memset(rom_header, 0, sizeof rom_header);
    CHECK(!rom_is_eur());

    call_hle(0, 0x020C7D34u, 0);
    call_hle(0, 0x020C7D35u, 0); /* Thumb marker is ignored for lookup */
    call_hle(0, 0x020C7D80u, 1);
    call_hle(0, 0x01FF8068u, 2);
    call_hle(1, 0x037FCA58u, 3);
    call_hle(1, 0x037FCA8Cu, 4);
    call_hle(1, 0x037FB528u, 5);

    /* The ARM9 HLEs must not leak into ARM7's table, or vice versa. */
    CHECK(dispatch_find(&g_c7, 0x020C7D34u) == NULL);
    CHECK(dispatch_find(&g_c9, 0x037FCA58u) == NULL);

    /* European main-module insertion shifts only the two ARM9 main HLEs. */
    rom_header[12] = 'Y'; rom_header[13] = 'D';
    rom_header[14] = 'Q'; rom_header[15] = 'P';
    CHECK(rom_is_eur());
    CHECK(dispatch_find(&g_c9, 0x020C7D34u) == NULL);
    CHECK(dispatch_find(&g_c9, 0x020C7D80u) == NULL);
    call_hle(0, 0x020C7D44u, 0);
    call_hle(0, 0x020C7D90u, 1);
    call_hle(0, 0x01FF8068u, 2);
    call_hle(1, 0x037FCA58u, 3);
    call_hle(1, 0x037FCA8Cu, 4);
    call_hle(1, 0x037FB528u, 5);

    /* Unregistered code still takes the interpreter fallback. */
    interpreted = 0;
    dispatch_call(&arm9, 0x02001234u, 0x02001000u);
    CHECK(interpreted == 1 && last_interpreted == 0x02001234u);

    if (failures) return 1;
    puts("thread HLE dispatch: all USA/EU, ARM9/ARM7 and fallback checks passed");
    return 0;
}
