/* The aarch64 coroutine switch's one definition (the port plan's M7).
 *
 * runtime/coro.h declares and documents the switch; this file is where
 * the asm lives, once, because every rider of the switch includes the
 * header (threads.c and session.c both do) and asm at file scope there
 * would be one definition per includer - the payload's Android link
 * caught exactly that duplicate. Emitted only on Android arm64, the
 * one branch whose libc has no makecontext: the desktop paths take the
 * fiber or ucontext switch and need none of this, so on them this file
 * compiles to nothing.
 */
#include "coro.h"

#if defined(__ANDROID__) && defined(__aarch64__)

/* The switcher: callee-saved x19-x30 and d8-d15, the stack pointer, and
 * a resume address - ucontext's own saved set for this architecture. A
 * naked function, no frame of its own: the stack it saves is the
 * caller's, and the resume returns through it with no drift. The
 * target's context pointer rides x10 across the branch, so the resume
 * path needs no register the compiler allocated. */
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

/* The trampoline a new coroutine first lands on: x10 = its context (set
 * by the switcher), x19 = its function (planted by coro_create). */
__asm__(
    ".text\n"
    ".globl coro_aarch64_entry\n"
    "coro_aarch64_entry:\n"
    "    ldr x19, [x10, #0]\n"           /* the new thread's function, from its context (x10, set by the switcher) */
    "    br x19\n");

#endif /* __ANDROID__ && __aarch64__ */
