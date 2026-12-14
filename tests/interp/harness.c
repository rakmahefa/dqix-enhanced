/* The interpreter's time (runtime/interp.c, the port plan's M8): the
 * all-interpreted game — the Android launcher's payload, the template's
 * empty tables — must pass emulated time like the recompiled one does,
 * or it waits on its first VBlank forever: the interrupts never fire.
 *
 * The harness rides a fake bus over a flat RAM, a Core for each CPU, and
 * the two things the interpreter asks of the runtime outside itself:
 * the dispatch (no recompiled functions, exactly the launcher's shape)
 * and the budget hand-over (counted, and the counters read the way the
 * real arm9_sync / ARM7 yield would).
 *
 * What it proves:
 *   - a loop runs to its end (the interpreter itself still works);
 *   - its instructions cost their estimate — the exact totals pin the
 *     classifier: data-processing 1, a control transfer 3 (1 + the
 *     pipeline refill), and the cost of a conditional that fails is
 *     counted anyway, the way the generated code's runs do;
 *   - the budget reaches the runtime while the interpreted code runs
 *     (the timing fix's own point), on both CPUs' counters and both
 *     CPUs' horizons.
 */
#include <stdarg.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "nds.h"
#include "dispatch.h"

/* ---------------------------------------------------------------- fakes */

#define RAM_BASE 0x02000000u
#define RAM_SIZE (4u << 20)
static uint8_t ram[RAM_SIZE];

static uint8_t bus_r8(uint32_t a) { return (a >= RAM_BASE && a < RAM_BASE + RAM_SIZE) ? ram[a - RAM_BASE] : 0; }
static uint16_t bus_r16(uint32_t a) { return (uint16_t)(bus_r8(a) | bus_r8(a + 1) << 8); }
static uint32_t bus_r32(uint32_t a) { return (uint32_t)bus_r8(a) | (uint32_t)bus_r8(a + 1) << 8 | (uint32_t)bus_r8(a + 2) << 16 | (uint32_t)bus_r8(a + 3) << 24; }
static void bus_w8(uint32_t a, uint8_t v) { if (a >= RAM_BASE && a < RAM_BASE + RAM_SIZE) ram[a - RAM_BASE] = v; }
static void bus_w16(uint32_t a, uint16_t v) { bus_w8(a, (uint8_t)v); bus_w8(a + 1, (uint8_t)(v >> 8)); }
static void bus_w32(uint32_t a, uint32_t v) { bus_w8(a, (uint8_t)v); bus_w8(a + 1, (uint8_t)(v >> 8)); bus_w8(a + 2, (uint8_t)(v >> 16)); bus_w8(a + 3, (uint8_t)(v >> 24)); }
static void bus_call(Cpu* c, uint32_t target, uint32_t from) { (void)c; (void)target; (void)from; }

static const Bus g_bus9 = { bus_r8, bus_r16, bus_r32, bus_w8, bus_w16, bus_w32, bus_call };
static const Bus g_bus7 = { bus_r8, bus_r16, bus_r32, bus_w8, bus_w16, bus_w32, bus_call };

static Cpu g_cpu;
static Core g_core9 = { 0, "ARM9", &g_cpu, &g_bus9, 0, 0, 0, 0, {{0}}, {{0}}, NULL, NULL, 0, 0, 0 };
static Core g_core7 = { 1, "ARM7", &g_cpu, &g_bus7, 0, 0, 0, 0, {{0}}, {{0}}, NULL, NULL, 0, 0, 0 };

/* the counters dispatch.c owns, and the budget it receives */
uint32_t g_cyc, g_cyc7;
static int g_budget_fires;

void recomp_budget_expired(Cpu* c) {
    (void)c;
    g_budget_fires++;
    if (g_cyc >= 512u) g_cyc = 0;         /* what arm9_sync does with it */
    if (g_cyc7 >= 2048u) g_cyc7 = 0;     /* what the ARM7's yield does */
}

/* no recompiled functions: exactly the launcher's empty tables */
const RecompFunc* dispatch_find(Core* k, uint32_t addr) { (void)k; (void)addr; return NULL; }

void rt_log(int level, const char* fmt, ...) { (void)level; (void)fmt; }
void rt_fatal(const char* fmt, ...) {
    va_list ap;
    va_start(ap, fmt);
    vfprintf(stderr, fmt, ap);
    va_end(ap);
    exit(1);
}

/* the other runtime services the interpreter can name: none of them is
 * on the harness's own paths (no MCR, no SWI, no breakpoint in a
 * countdown loop) — they exist so the module links, and say so loudly
 * if one ever runs */
uint32_t cp15_read(Cpu* c, uint32_t op1, uint32_t crn, uint32_t crm, uint32_t op2) { (void)c; (void)op1; (void)crn; (void)crm; (void)op2; return 0; }
void cp15_write(Cpu* c, uint32_t op1, uint32_t crn, uint32_t crm, uint32_t op2, uint32_t v) { (void)c; (void)op1; (void)crn; (void)crm; (void)op2; (void)v; rt_fatal("cp15 in the interp harness\n"); }
void cpu_write_cpsr_ctl(Cpu* c, uint32_t value, uint32_t mask) { c->cpsr_ctl = (c->cpsr_ctl & ~mask) | (value & mask); }
uint32_t cpu_read_spsr(Cpu* c) { return c->spsr[0]; }
void cpu_write_spsr(Cpu* c, uint32_t value, uint32_t mask) { (void)c; (void)value; (void)mask; }
void cpu_exception_return(Cpu* c, uint32_t pc) { c->r[15] = pc; }
void cpu_breakpoint(Cpu* c, uint32_t addr, uint32_t imm) { (void)c; (void)addr; (void)imm; rt_fatal("breakpoint in the interp harness\n"); }
void bios_swi(Cpu* c, uint32_t number) { (void)c; (void)number; rt_fatal("bios_swi in the interp harness\n"); }
void bios7_swi(Cpu* c, uint32_t n) { (void)c; (void)n; rt_fatal("bios7_swi in the interp harness\n"); }

extern unsigned long long g_interp_steps;
void interp_call(Core* k, uint32_t target);

/* ---------------------------------------------------------------- check */

static int g_fail;
#define CHECK(cond) do { if (!(cond)) { printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond); g_fail++; } } while (0)

static void put(uint32_t at, const uint32_t* words, int n) {
    for (int i = 0; i < n; i++) bus_w32(at + 4u * i, words[i]);
}

static void reset_cpu(uint32_t pc, uint32_t lr) {
    memset(&g_cpu, 0, sizeof g_cpu);
    g_cpu.r[13] = 0x02080000;
    g_cpu.r[14] = lr;
    g_cpu.r[15] = pc;
    g_cyc = g_cyc7 = 0;
    g_budget_fires = 0;
}

int main(void) {
    /* an ARM loop: mov r0,#255; loop: subs r0,r0,#1; bne loop; bx lr.
     * Its cost, exactly: 1 + 255*(1 + 3) + 3 = 1024 — the budget hands
     * over once (at the 512 crossing, 513 in), leaving 511 behind. */
    const uint32_t arm_loop[] = {
        0xE3A000FFu,                                   /* mov r0, #255   */
        0xE2500001u,                                   /* subs r0, r0, #1 */
        0x1AFFFFFDu,                                   /* bne loop       */
        0xE12FFF1Eu,                                   /* bx lr          */
    };
    put(RAM_BASE + 0x100, arm_loop, 4);
    reset_cpu(RAM_BASE + 0x100, RAM_BASE + 0x200);
    interp_call(&g_core9, RAM_BASE + 0x100);
    CHECK(g_cpu.r[0] == 0);                            /* the loop ran to its end */
    CHECK(g_interp_steps > 0);
    CHECK(g_budget_fires == 1);                        /* the budget reached the runtime mid-run */
    CHECK(g_cyc == 511);                               /* and the time is the estimate's own arithmetic */

    /* a conditional that fails still costs its cycle: cmp sets z, addne
     * does not run, and its cost is counted anyway (the generated code's
     * runs cost their straight line, taken or not). 1 + 1 + 3 = 5. */
    const uint32_t arm_skip[] = {
        0xE3520000u,                                   /* cmp r2, #0     */
        0x12833001u,                                   /* addne r3, r3, #1 */
        0xE12FFF1Eu,                                   /* bx lr          */
    };
    put(RAM_BASE + 0x300, arm_skip, 3);
    reset_cpu(RAM_BASE + 0x300, RAM_BASE + 0x400);
    g_cpu.r[2] = 0;
    interp_call(&g_core9, RAM_BASE + 0x300);
    CHECK(g_cpu.r[3] == 0);                            /* addne really was skipped */
    CHECK(g_cyc == 5);
    CHECK(g_budget_fires == 0);                        /* under the horizon: no hand-over */

    /* the same loop on the ARM7: its own counter, its own horizon */
    const uint32_t arm7_loop[] = {
        0xE3A00B01u,                                   /* mov r0, #0x400 */
        0xE2500001u,                                   /* subs r0, r0, #1 */
        0x1AFFFFFDu,                                   /* bne loop       */
        0xE12FFF1Eu,                                   /* bx lr          */
    };
    put(RAM_BASE + 0x500, arm7_loop, 4);
    reset_cpu(RAM_BASE + 0x500, RAM_BASE + 0x600);
    g_cyc7 = 0;
    interp_call(&g_core7, RAM_BASE + 0x500);
    CHECK(g_cpu.r[0] == 0);
    CHECK(g_budget_fires >= 1);                        /* the ARM7's own horizon (2048) crossed */
    CHECK(g_cyc7 > 0);                                 /* on the ARM7's own counter */

    /* a Thumb loop: movs r0,#255; subs r0,#1; bne loop; bx lr — 0x20FF
     * is the MOV (0x28FF would be cmp, no register write, and the loop
     * below it would run 2^32 times: the encodings are pinned by the
     * exact totals). 1 + 255*(1 + 3) + 3 = 1024, the same arithmetic as
     * the ARM loop: one hand-over, 511 left. */
    const uint16_t thumb_loop[] = { 0x20FF, 0x3801, 0xD1FD, 0x4770 };
    for (int i = 0; i < 4; i++) bus_w16(RAM_BASE + 0x800 + 2u * i, thumb_loop[i]);
    reset_cpu(RAM_BASE + 0x800, RAM_BASE + 0x900);
    interp_call(&g_core9, (RAM_BASE + 0x800) | 1u);
    CHECK(g_cpu.r[0] == 0);
    CHECK(g_budget_fires == 1);
    CHECK(g_cyc == 511);

    if (g_fail) { printf("%d FAILURES\n", g_fail); return 1; }
    printf("interp timing: all OK\n");
    return 0;
}
