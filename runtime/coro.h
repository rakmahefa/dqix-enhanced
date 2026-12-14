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
static inline void coro_destroy(Coro* c) { if (c->fiber) DeleteFiber(c->fiber); c->fiber = NULL; }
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
 *
 * The asm definitions live once, in runtime/coro_aarch64.c - this
 * header only declares them. Every rider includes this header
 * (threads.c and session.c both do), and asm at file scope here was
 * one definition per includer: the payload's link caught the duplicate
 * (coro_aarch64_switch and coro_aarch64_entry in two objects), a gap
 * only the Android branch ever emits - the desktop paths take fiber
 * or ucontext and define no asm at all.
 */
typedef struct {
    uint64_t x[12];              /* x19..x30, the callee-saved GPRs */
    uint64_t d[8];               /* d8..d15, the callee-saved FP */
    uint64_t sp;                 /* the stack pointer at the switch */
    uint64_t pc;                 /* the resume address */
    void* stack;
} Coro;

extern void coro_aarch64_switch(Coro* from, Coro* to);   /* runtime/coro_aarch64.c: the one definition */
extern void coro_aarch64_entry(void);                    /* runtime/coro_aarch64.c: the one definition */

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
static inline void coro_destroy(Coro* c) { free(c->stack); c->stack = NULL; }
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
static inline void coro_destroy(Coro* c) { free(c->stack); c->stack = NULL; }
#endif
