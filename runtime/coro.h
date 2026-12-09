/* Minimal coroutines: one native stack per game thread.
 * Windows uses Fibers; aarch64 (where Android's bionic has no
 * makecontext/swapcontext - the NDK ships only aborting stubs) carries
 * its own switch; everything else uses ucontext. */
#pragma once
#include <stdlib.h>
#include <string.h>

#ifdef _WIN32
#include <windows.h>
typedef struct { LPVOID fiber; } Coro;
static inline void coro_init_main(Coro* c) { c->fiber = ConvertThreadToFiber(NULL); if (!c->fiber) c->fiber = GetCurrentFiber(); }
static inline void coro_create(Coro* c, void (*fn)(void), size_t stack) {
    c->fiber = CreateFiber(stack, (LPFIBER_START_ROUTINE)(void*)fn, NULL);
}
static inline void coro_switch(Coro* from, Coro* to) { (void)from; SwitchToFiber(to->fiber); }
#elif defined(__ANDROID__) && defined(__aarch64__)
/*
 * The aarch64 switch for Android, where bionic's ucontext stubs abort.
 * (macOS and Linux arm64 keep the working ucontext path above; this one
 * opts in only where it is needed, until it is proven on metal.) The saved set is exactly
 * ucontext's own for this architecture: the callee-saved x19-x30 and
 * d8-d15, the stack pointer, and a resume address. The switcher is a
 * naked function - no frame of its own - so the stack it saves is the
 * caller's own, and the resume returns through it with no drift: a
 * switch is one store-pair pass, one load-pair pass and two branches.
 *
 * coro_create plants the thread's function in the context's x19 slot
 * and the trampoline below as the resume address; the first switch into
 * a new coroutine jumps to the trampoline, which loads x19 from the
 * context (x10, set by the switcher) and branches to it with the fresh
 * stack already in place. The switcher passes the target's context
 * pointer in x10 across the branch, so the resume path needs no
 * register the compiler allocated; the smoke test (tests/coro) drives
 * both a new coroutine and the ping-pong under qemu-aarch64 in CI, for
 * the same struct the game's threads run on.
 */
typedef struct {
    uint64_t x[12];              /* x19..x30, the callee-saved GPRs */
    uint64_t d[8];               /* d8..d15, the callee-saved FP */
    uint64_t sp;                 /* the stack pointer at the switch */
    uint64_t pc;                 /* the resume address */
    void* stack;
} Coro;

extern void coro_aarch64_switch(Coro* from, Coro* to);
__asm__(
    ".text\n"
    ".globl coro_aarch64_switch\n"
    "coro_aarch64_switch:\n"
    "    stp x19, x20, [x0, #0]\n"
    "    stp x21, x22, [x0, #16]\n"
    "    stp x23, x24, [x0, #32]\n"
    "    stp x25, x26, [x0, #48]\n"
    "    stp x27, x28, [x0, #64]\n"
    "    stp x29, x30, [x0, #80]\n"
    "    stp d8,  d9,  [x0, #96]\n"
    "    stp d10, d11, [x0, #112]\n"
    "    stp d12, d13, [x0, #128]\n"
    "    stp d14, d15, [x0, #144]\n"
    "    mov x9, sp\n"
    "    str x9, [x0, #160]\n"
    "    adr x9, 1f\n"
    "    str x9, [x0, #168]\n"
    "    ldr x9, [x1, #160]\n"          /* into the target */
    "    mov sp, x9\n"
    "    ldr x9, [x1, #168]\n"
    "    mov x10, x1\n"                 /* the resume path's context pointer */
    "    br x9\n"
    "1:\n"                              /* a resume lands here: x10 = this context */
    "    ldp d14, d15, [x10, #144]\n"
    "    ldp d12, d13, [x10, #128]\n"
    "    ldp d10, d11, [x10, #112]\n"
    "    ldp d8,  d9,  [x10, #96]\n"
    "    ldp x29, x30, [x10, #80]\n"
    "    ldp x27, x28, [x10, #64]\n"
    "    ldp x25, x26, [x10, #48]\n"
    "    ldp x23, x24, [x10, #32]\n"
    "    ldp x21, x22, [x10, #16]\n"
    "    ldp x19, x20, [x10, #0]\n"
    "    ret\n");

extern void coro_aarch64_entry(void);
__asm__(
    ".text\n"
    ".globl coro_aarch64_entry\n"
    "coro_aarch64_entry:\n"
    "    ldr x19, [x10, #0]\n"           /* the new thread's function, from its context (x10, set by the switcher) */
    "    br x19\n");

static inline void coro_init_main(Coro* c) { memset(c, 0, sizeof *c); c->stack = NULL; }
static inline void coro_create(Coro* c, void (*fn)(void), size_t stack) {
    memset(c, 0, sizeof *c);
    c->stack = malloc(stack);
    if (!c->stack) abort();
    c->x[0] = (uint64_t)(size_t)fn;     /* x19: the entry */
    c->pc = (uint64_t)(size_t)coro_aarch64_entry;
    c->sp = ((uint64_t)(size_t)c->stack + stack) & ~(uint64_t)15;
}
static inline void coro_switch(Coro* from, Coro* to) { coro_aarch64_switch(from, to); }
#else
#include <ucontext.h>
typedef struct { ucontext_t ctx; void* stack; } Coro;
static inline void coro_init_main(Coro* c) { c->stack = NULL; }
static inline void coro_create(Coro* c, void (*fn)(void), size_t stack) {
    getcontext(&c->ctx);
    c->stack = malloc(stack);
    c->ctx.uc_stack.ss_sp = c->stack;
    c->ctx.uc_stack.ss_size = stack;
    c->ctx.uc_link = NULL;
    makecontext(&c->ctx, fn, 0);
}
static inline void coro_switch(Coro* from, Coro* to) { swapcontext(&from->ctx, &to->ctx); }
#endif
