/* ARMv5TE interpreter (ARM + Thumb) for code that isn't recompiled: code the
 * game decrypts or writes at run time (DQIX's anti-piracy in overlay 29 is
 * encrypted in the ROM and decrypted in place before it runs) — and, on
 * Android (the port plan's M8), the whole game: the launcher's payload
 * carries the runtime with the template's empty tables, so every address
 * falls here.
 *
 * interp_call() runs from `target` until control comes back to the return
 * address that was in lr on entry. Whenever interpreted code reaches the
 * entry of a recompiled function it calls the native version instead.
 *
 * The decode cache (the interpreter's own speed wave): every fetched word is
 * decoded once and kept (below); a hit runs the decoded form straight off, a
 * miss rebuilds it. The raw word rides in the entry, so code that writes
 * under itself corrects the cache without any invalidation hook. */
#include <string.h>
#include "nds.h"
#include "dispatch.h"

/* from dispatch.c */
const RecompFunc* dispatch_find(Core* k, uint32_t addr);
extern uint32_t g_cyc7;

/* The interpreter's time (M8): generated code adds each instruction's
 * estimated cycles (RECOMP_CYC, cpu.h) and hands the built-up budget to
 * the runtime at function entries and loop heads (RECOMP_ENTER/LOOP),
 * and interpreted code used to do neither — a few anti-piracy functions
 * could ride that, an all-interpreted game cannot: it would wait on its
 * first VBlank forever, the interrupts never having a chance to fire.
 * So the interpreter feeds the same estimate into the same counters —
 * the classes are recomp/build.py's insn_cycles (data-processing 1;
 * loads 2; load/store multiple 1 + 1 per register; multiplies 3; a
 * taken control transfer refills the pipeline: +2), simplified where
 * the encoding makes the exact mnemonic expensive — and checks the
 * budget once per instruction, between instructions being at least as
 * fine as the generated code's entries and loop heads. The ARM7 runs
 * on its own counter and its own horizon (g_cyc7; arm7.py redefines
 * CYC_SYNC to 2048 before cpu.h, and this rides the same numbers). */
#define INTERP_CYC_SYNC7 2048u

/* ---------------------------------------------------------------- the decode cache
 *
 * The interpreter used to decode every instruction on every execution: the
 * cascade of shape tests, the operand-2 rotation, the cost classifier — the
 * same work the recompiler does once at build time. On Android (the port
 * plan's M8) the whole game runs here, so that decode was the biggest line
 * item after the bus itself. The cache keeps one decoded entry per fetched
 * word: a hit runs the decoded form straight off, a miss (the first run, or
 * the code changed under itself — DQIX decrypts overlay 29 in place)
 * rebuilds the entry from the fetched word. The raw word rides in the entry
 * and every hit re-compares it against the fresh fetch, so self-modifying
 * code corrects the cache by itself — no invalidation hook anywhere, and a
 * stale entry costs one re-decode, never a wrong run.
 *
 * Direct-mapped, per CPU; a collision (two hot addresses one window apart)
 * just re-decodes, the way the interpreter always did. A decode is a pure
 * function of the fetched word, so two Cores sharing a slot can only evict
 * each other, never lie to each other. */
enum {
    DEC_NOP, DEC_BLX_IMM, DEC_MULSWAP, DEC_HALF, DEC_MISC, DEC_DP, DEC_LDST,
    DEC_LDMSTM, DEC_B, DEC_SWI, DEC_CP15, DEC_UNDEF,
};
enum {
    T_SHIFT, T_ADDSUB, T_IMM8, T_DPREG, T_HI, T_PCLDR, T_LDSTREG, T_LDSTIMM,
    T_LDSTH, T_SP, T_ADR, T_STACK, T_PUSHPOP, T_BKPT, T_LDMSTIA, T_SWI,
    T_BCOND, T_B, T_BL, T_UNDEF,
};
#define DEC_BITS 14
#define DEC_SIZE (1u << DEC_BITS)
#define DEC_VALID 0x80000000u
typedef struct {
    uint32_t tag;    /* DEC_VALID | (pc & ~1u) | the Thumb bit */
    uint32_t raw;    /* the fetched word it came from (Thumb BL: both halves) */
    uint32_t arg;    /* the category's wide field: the rotated immediate, the offset, the register list */
    uint32_t cost;   /* the instruction's cycle estimate, classified once */
    uint16_t fl;     /* the category's packed small fields */
    uint8_t cat;     /* the operation, the switches in the two steps */
    uint8_t cond;    /* ARM: the condition field; Thumb: the conditional branch's */
    uint8_t rd, rn, rs, rm;
    uint8_t f2;      /* a shift amount, or the immediate rotate's carry */
} Dec;
static Dec g_dec9[DEC_SIZE], g_dec7[DEC_SIZE];
static Dec* dec_ent(Core* k, uint32_t a) { return (k->id ? g_dec7 : g_dec9) + ((a >> 1) & (DEC_SIZE - 1)); }

static uint32_t popcount16(uint32_t v) {
    v = (v & 0x5555u) + ((v >> 1) & 0x5555u);
    v = (v & 0x3333u) + ((v >> 2) & 0x3333u);
    v = (v & 0x0F0Fu) + ((v >> 4) & 0x0F0Fu);
    return (v + (v >> 8)) & 0xFF;
}

static uint32_t interp_cost_arm(uint32_t w) {
    uint32_t op = (w >> 25) & 7, c;
    if (op == 4)                                          /* ldm/stm */
        c = 1 + popcount16(w & 0xFFFFu);
    else if (op == 0 && (w & 0x0FFFFFF0u) == 0x00000090u)  /* mul/mla (and friends) */
        c = 3;
    else if (op == 2 || op == 3)                           /* single load/store */
        c = ((w >> 20) & 1) ? 2 : 1;                       /* ldr 2, str 1 */
    else if (op == 5)                                      /* b/bl */
        c = 3;
    else if ((w & 0x0FFFFFF0u) == 0x012FFF10u)             /* bx/blx reg */
        c = 3;
    else
        c = 1;
    if (op == 4 && (w & 0x8000u)) c += 2;                  /* ldm {pc}: a return */
    return c;
}

static uint32_t interp_cost_thumb(uint32_t w) {
    uint32_t c;
    if ((w >> 12) >= 0xD || (w >> 8) == 0x47)              /* b, swi, bl halves; bx/blx reg */
        c = 3;
    else if ((w & 0xF600u) == 0xB400u)                      /* push/pop (bit 11 either) */
        c = 1 + popcount16(w & 0xFFu) + ((w >> 8) & 1);
    else if ((w >> 12) == 6 || (w >> 11) == 0x0B || (w >> 11) == 0x0E) /* ldr imm/reg; ldrh/ldrsh */
        c = 2;
    else
        c = 1;
    return c;
}

static uint32_t* interp_cyc(Core* k) { return k->id == 0 ? &g_cyc : &g_cyc7; }
static uint32_t interp_sync_at(Core* k) { return k->id == 0 ? CYC_SYNC : INTERP_CYC_SYNC7; }

typedef struct { Core* k; Cpu* c; const Bus* b; uint32_t pc; int thumb; uint32_t cur; } St;

static uint32_t sx(uint32_t v, int bits) { uint32_t m = 1u << (bits - 1); return (v ^ m) - m; }
static uint32_t R(St* s, int r, int extra) { return r == 15 ? s->cur + (s->thumb ? 4 : 8) + extra : s->c->r[r]; }  /* cur = this instruction */

static int cond_ok(Cpu* c, uint32_t cond) {
    switch (cond) {
    case 0: return c->z; case 1: return !c->z; case 2: return c->cf; case 3: return !c->cf;
    case 4: return c->n; case 5: return !c->n; case 6: return c->v; case 7: return !c->v;
    case 8: return c->cf && !c->z; case 9: return !c->cf || c->z;
    case 10: return c->n == c->v; case 11: return c->n != c->v;
    case 12: return !c->z && c->n == c->v; case 13: return c->z || c->n != c->v;
    default: return 1;
    }
}

/* Control transfer. Returns 1 when the interpreted function has returned. */
static int jump(St* s, uint32_t target, uint32_t exit_lr);

static void do_call(St* s, uint32_t target, uint32_t ret) {
    /* bl/blx: lr = return address; native callee runs to completion */
    s->c->r[14] = ret;
    const RecompFunc* f = dispatch_find(s->k, target & ~1u);
    if (f) {
        f->fn(s->c);
        s->pc = ret & ~1u; s->thumb = ret & 1;
        return;
    }
    s->pc = target & ~1u; s->thumb = target & 1;
}

static int jump(St* s, uint32_t target, uint32_t exit_lr) {
    for (;;) {
        if ((target & ~1u) == exit_lr) return 1;
        const RecompFunc* f = dispatch_find(s->k, target & ~1u);
        if (!f) { s->pc = target & ~1u; s->thumb = target & 1; return 0; }
        /* tail call into recompiled code: it returns to the current lr */
        uint32_t tl = s->c->r[14];
        f->fn(s->c);
        /* the SDK routines the runtime stands in for that the real code ends
         * with pop {pc}: they have dropped that word from the stack, and it
         * is where the game goes on (the lr in a register is only the
         * address the interrupt handler returned to them by) */
        if (f->ovl_id == HLE_POPS_PC) tl = s->b->r32(s->c->r[13] - 4);
        target = tl;
    }
}

/* The shift, by its already-decoded fields (the cache's form of shift_imm). */
static uint32_t shift_imm_r(St* s, uint32_t rm, uint32_t st, uint32_t amt, uint32_t* carry) {
    uint32_t v = R(s, rm, 0);
    Cpu* c = s->c;
    switch (st) {
    case 0: if (!amt) { *carry = c->cf; return v; } *carry = (v >> (32 - amt)) & 1; return v << amt;
    case 1: if (!amt) { *carry = v >> 31; return 0; } *carry = (v >> (amt - 1)) & 1; return v >> amt;
    case 2: if (!amt) { *carry = v >> 31; return (uint32_t)((int32_t)v >> 31); } *carry = (v >> (amt - 1)) & 1; return (uint32_t)((int32_t)v >> amt);
    default: if (!amt) { *carry = v & 1; return (c->cf << 31) | (v >> 1); } *carry = (v >> (amt - 1)) & 1; return ror32(v, amt);
    }
}

static uint32_t load(St* s, uint32_t a, int kind) {
    const Bus* b = s->b;
    switch (kind) {
    case 0: return ror32(b->r32(a & ~3u), (a & 3) * 8);       /* word */
    case 1: return b->r8(a);
    case 2: return b->r16(a);
    case 3: return sx(b->r8(a), 8);
    default: return sx(b->r16(a), 16);
    }
}

/* Write to pc from a data-processing / load instruction. */
static int write_pc(St* s, uint32_t v, uint32_t exit_lr, int interwork) {
    if (!interwork) v = (v & ~1u) | (s->thumb ? 1 : 0);
    return jump(s, v, exit_lr);
}

/* ---------------------------------------------------------------- the decode
 *
 * Everything here is a function of the fetched word alone, never of the
 * machine, so a hit can trust an entry's fields. The shapes and their order
 * are the steps' own cascade, one for one. */

static void dec_dp(uint32_t w, Dec* d) {
    d->fl = ((w >> 21) & 15) | (((w >> 20) & 1) << 4);
    if ((w >> 25) & 1) {                               /* the immediate rotate: its value and carry are the word's own */
        uint32_t rot = ((w >> 8) & 15) * 2, v = ror32(w & 0xFF, rot);
        d->fl |= (1 << 5) | (rot ? (1 << 7) : 0);      /* a rot of 0 leaves the carry to the flags at run time */
        d->arg = v;
        d->f2 = v >> 31;
        return;
    }
    if (!((w >> 4) & 1)) {                             /* a register, by an immediate amount */
        d->fl |= ((w >> 5) & 3) << 8;
        d->f2 = (w >> 7) & 31;
        return;
    }
    d->fl |= (2 << 5) | (((w >> 5) & 3) << 8);         /* by a register (rs) */
}

static void dec_ldst(uint32_t w, Dec* d) {
    d->fl = ((w >> 24) & 1) | (((w >> 23) & 1) << 1) | (((w >> 22) & 1) << 2) | (((w >> 21) & 1) << 3) | (((w >> 20) & 1) << 4);
    if (((w >> 25) & 7) == 2) {                        /* the immediate offset; op 3 shifts a register by an amount */
        d->fl |= 1 << 5;
        d->arg = w & 0xFFF;
        return;
    }
    d->fl |= ((w >> 5) & 3) << 6;
    d->f2 = (w >> 7) & 31;
}

static void dec_arm(uint32_t a, uint32_t w, Dec* d) {
    d->tag = DEC_VALID | (a & ~1u);
    d->raw = w;
    d->cond = w >> 28;
    d->cost = interp_cost_arm(w);
    d->rd = (w >> 12) & 15; d->rn = (w >> 16) & 15; d->rs = (w >> 8) & 15; d->rm = w & 15;
    uint32_t op = (w >> 25) & 7;
    if (d->cond == 0xF) {
        d->cat = op == 5 ? DEC_BLX_IMM : DEC_NOP;      /* blx imm; pld and the rest of the NV space do nothing */
        return;
    }
    if (op == 0 && (w & 0x90) == 0x90 && ((w >> 5) & 3) == 0) { d->cat = DEC_MULSWAP; return; }
    if (op == 0 && (w & 0x90) == 0x90) { d->cat = DEC_HALF; return; }
    if ((op == 0 || op == 1) && ((w >> 23) & 3) == 2 && !((w >> 20) & 1)) { d->cat = DEC_MISC; return; }
    if (op == 0 || op == 1) { d->cat = DEC_DP; dec_dp(w, d); return; }
    if (op == 2 || op == 3) { d->cat = DEC_LDST; dec_ldst(w, d); return; }
    if (op == 4) { d->cat = DEC_LDMSTM; return; }
    if (op == 5) { d->cat = DEC_B; return; }
    if (op == 7 && ((w >> 24) & 1)) { d->cat = DEC_SWI; return; }
    if (op == 7 && (w & 0x10) && ((w >> 8) & 15) == 15) { d->cat = DEC_CP15; return; }
    d->cat = DEC_UNDEF;
}

static void dec_thumb(const Bus* b, uint32_t a, uint32_t w, Dec* d) {
    d->tag = DEC_VALID | (a & ~1u) | 1u;
    d->raw = w;
    d->cost = interp_cost_thumb(w);
    uint32_t top5 = w >> 11;
    if (top5 < 3) { d->cat = T_SHIFT; d->fl = top5; d->f2 = (w >> 6) & 31; d->rd = w & 7; d->rm = (w >> 3) & 7; return; }
    if (top5 == 3) { d->cat = T_ADDSUB; d->fl = ((w >> 10) & 1) | (((w >> 9) & 1) << 1); d->arg = (w >> 6) & 7; d->rs = (w >> 6) & 7; d->rm = (w >> 3) & 7; d->rd = w & 7; return; }
    if (top5 < 8) { d->cat = T_IMM8; d->fl = (w >> 11) & 3; d->arg = w & 0xFF; d->rd = (w >> 8) & 7; return; }
    if ((w >> 10) == 0x10) { d->cat = T_DPREG; d->fl = (w >> 6) & 15; d->rd = w & 7; d->rs = (w >> 3) & 7; return; }
    if ((w >> 10) == 0x11) { d->cat = T_HI; return; }
    if ((w >> 11) == 9) { d->cat = T_PCLDR; d->rd = (w >> 8) & 7; d->arg = w & 0xFF; return; }
    if ((w >> 12) == 5) { d->cat = T_LDSTREG; d->fl = (w >> 9) & 7; d->rd = w & 7; d->rm = (w >> 3) & 7; d->rs = (w >> 6) & 7; return; }
    if ((w >> 13) == 3) { d->cat = T_LDSTIMM; d->fl = ((w >> 12) & 1) | (((w >> 11) & 1) << 1); d->f2 = (w >> 6) & 31; d->rd = w & 7; d->rm = (w >> 3) & 7; return; }
    if ((w >> 12) == 8) { d->cat = T_LDSTH; return; }
    if ((w >> 12) == 9) { d->cat = T_SP; return; }
    if ((w >> 12) == 0xA) { d->cat = T_ADR; return; }
    if ((w >> 8) == 0xB0) { d->cat = T_STACK; return; }
    if ((w >> 12) == 0xB && ((w >> 9) & 3) == 2) { d->cat = T_PUSHPOP; d->fl = ((w >> 11) & 1) | (((w >> 8) & 1) << 1); d->arg = w & 0xFF; return; }
    if ((w >> 8) == 0xBE) { d->cat = T_BKPT; return; }
    if ((w >> 12) == 0xC) { d->cat = T_LDMSTIA; return; }
    if ((w >> 12) == 0xD) {
        if (((w >> 8) & 15) == 15) { d->cat = T_SWI; d->arg = w & 0xFF; return; }
        d->cat = T_BCOND; d->cond = (w >> 8) & 15; d->arg = w & 0xFF; return;
    }
    if (top5 == 0x1C) { d->cat = T_B; d->arg = sx(w & 0x7FF, 11) << 1; return; }
    if (top5 == 0x1E) { d->cat = T_BL; d->raw = w | b->r16(a + 2) << 16; return; }
    d->cat = T_UNDEF;
}

/* ---------------------------------------------------------------- ARM */
static int step_arm(St* s, uint32_t exit_lr) {
    Cpu* c = s->c; const Bus* b = s->b;
    uint32_t a = s->pc, w = b->r32(a);
    Dec* d = dec_ent(s->k, a);
    s->cur = a;
    s->pc = a + 4;
    if (d->tag != (DEC_VALID | a) || d->raw != w) dec_arm(a, w, d);
    *interp_cyc(s->k) += d->cost;                           /* the instruction's time, even when its condition fails */
    if (d->cond == 0xF) {                                   /* the NV-only shapes: blx imm, and the NOPs (pld etc.) */
        if (d->cat == DEC_BLX_IMM) {
            uint32_t t = a + 8 + (sx(w & 0xFFFFFF, 24) << 2) + (((w >> 24) & 1) << 1);
            do_call(s, t | 1, a + 4);
        }
        return 0;
    }
    if (!cond_ok(c, d->cond)) return 0;
    switch (d->cat) {
    case DEC_DP: {                                          /* data processing, the fields already pulled out */
        uint32_t opc = d->fl & 15, S = (d->fl >> 4) & 1, carry, o2, n, r = 0, cin = c->cf;
        int regshift = ((d->fl >> 5) & 3) == 2;
        switch ((d->fl >> 5) & 3) {
        case 1:                                             /* the immediate rotate, decoded once */
            o2 = d->arg;
            carry = (d->fl >> 7) & 1 ? d->f2 : c->cf;
            break;
        case 2: {                                           /* shifted by a register, the flags in */
            uint32_t v = R(s, d->rm, 4), sh = R(s, d->rs, 4);
            switch ((d->fl >> 8) & 3) {
            case 0: o2 = lsl_rc(v, sh, c->cf, &carry); break;
            case 1: o2 = lsr_rc(v, sh, c->cf, &carry); break;
            case 2: o2 = asr_rc(v, sh, c->cf, &carry); break;
            default: o2 = ror_rc(v, sh, c->cf, &carry); break;
            }
            break;
        }
        default:                                            /* a register, by an immediate amount */
            o2 = shift_imm_r(s, d->rm, (d->fl >> 8) & 3, d->f2, &carry);
            break;
        }
        n = R(s, d->rn, regshift ? 4 : 0);
        int logical = opc <= 1 || opc == 8 || opc == 9 || opc >= 12;
        switch (opc) {
        case 0: case 8: r = n & o2; break;
        case 1: case 9: r = n ^ o2; break;
        case 2: case 10: r = S ? sub_s(c, n, o2) : n - o2; break;
        case 3: r = S ? sub_s(c, o2, n) : o2 - n; break;
        case 4: case 11: r = S ? add_s(c, n, o2) : n + o2; break;
        case 5: r = S ? adc_s(c, n, o2, cin) : n + o2 + cin; break;
        case 6: r = S ? sbc_s(c, n, o2, cin) : n - o2 - !cin; break;
        case 7: r = S ? sbc_s(c, o2, n, cin) : o2 - n - !cin; break;
        case 12: r = n | o2; break;
        case 13: r = o2; break;
        case 14: r = n & ~o2; break;
        default: r = ~o2; break;
        }
        if (S && logical) { nz(c, r); c->cf = carry; }
        if (opc >= 8 && opc <= 11) return 0;
        if (d->rd == 15) {
            if (S) { cpu_exception_return(c, r); return jump(s, r, exit_lr); }
            return write_pc(s, r, exit_lr, 0);
        }
        c->r[d->rd] = r;
        return 0;
    }
    case DEC_LDST: {                                        /* ldr / str, the fields already pulled out */
        uint32_t P = d->fl & 1, U = (d->fl >> 1) & 1, B = (d->fl >> 2) & 1, W = (d->fl >> 3) & 1, L = (d->fl >> 4) & 1, carry;
        uint32_t off = (d->fl >> 5) & 1 ? d->arg : shift_imm_r(s, d->rm, (d->fl >> 6) & 3, d->f2, &carry);
        uint32_t base = R(s, d->rn, 0);
        uint32_t ea = P ? (U ? base + off : base - off) : base;
        uint32_t nb = U ? base + off : base - off;
        int wb = (!P || W) && d->rn != 15;
        if (L) {
            uint32_t v = load(s, ea, B ? 1 : 0);
            if (wb) c->r[d->rn] = nb;
            if (d->rd == 15) return write_pc(s, v, exit_lr, 1);
            c->r[d->rd] = v;
        } else {
            uint32_t v = R(s, d->rd, 4);
            if (B) b->w8(ea, (uint8_t)v); else b->w32(ea & ~3u, v);
            if (wb) c->r[d->rn] = nb;
        }
        return 0;
    }
    default: break;
    }
    /* the rare shapes: the cascade as it was (the tests are disjoint shapes, so
       the order they are re-checked in is free); the hot two never get here */
    uint32_t op = (w >> 25) & 7;
    uint32_t rn = (w >> 16) & 15, rd = (w >> 12) & 15, rs = (w >> 8) & 15, rm = w & 15;

    if (op == 0 && (w & 0x90) == 0x90 && ((w >> 5) & 3) == 0) {       /* multiply / swap */
        if ((w >> 24) & 1) {                                          /* swp */
            uint32_t addr = c->r[rn];
            if ((w >> 22) & 1) { uint32_t t = b->r8(addr); b->w8(addr, (uint8_t)c->r[rm]); c->r[rd] = t; }
            else { uint32_t t = load(s, addr, 0); b->w32(addr & ~3u, c->r[rm]); c->r[rd] = t; }
            return 0;
        }
        uint32_t mop = (w >> 21) & 7, S = (w >> 20) & 1;
        uint32_t m = c->r[rm], sv = c->r[rs];
        if (mop <= 1) {                                               /* mul / mla: Rd = bits 16-19, Rn = bits 12-15 */
            uint32_t r = m * sv + (mop ? c->r[rd] : 0);
            c->r[rn] = r;
            if (S) nz(c, r);
            return 0;
        }
        uint32_t hi = rn, lo = rd;
        uint64_t p = mop >= 6 ? (uint64_t)((int64_t)(int32_t)m * (int32_t)sv) : (uint64_t)m * sv;
        if (mop == 5 || mop == 7) p += ((uint64_t)c->r[hi] << 32) | c->r[lo];
        c->r[lo] = (uint32_t)p; c->r[hi] = (uint32_t)(p >> 32);
        if (S) { c->n = (uint32_t)(p >> 63); c->z = p == 0; }
        return 0;
    }
    if (op == 0 && (w & 0x90) == 0x90) {                              /* halfword / signed / doubleword */
        uint32_t P = (w >> 24) & 1, U = (w >> 23) & 1, I = (w >> 22) & 1, W = (w >> 21) & 1, L = (w >> 20) & 1;
        uint32_t sh = (w >> 5) & 3;
        uint32_t off = I ? (((w >> 4) & 0xF0) | (w & 15)) : R(s, rm, 0);
        uint32_t base = R(s, rn, 0);
        uint32_t ea = P ? (U ? base + off : base - off) : base;
        uint32_t nb = U ? base + off : base - off;
        int wb = (!P || W) && rn != 15;
        if (sh == 1 || L) {
            if (L) {
                uint32_t v = load(s, ea, sh == 1 ? 2 : sh == 2 ? 3 : 4);
                if (wb) c->r[rn] = nb;
                if (rd == 15) return write_pc(s, v, exit_lr, 1);
                c->r[rd] = v;
            } else {
                b->w16(ea, (uint16_t)R(s, rd, 4));
                if (wb) c->r[rn] = nb;
            }
            return 0;
        }
        if (sh == 2) { uint32_t v0 = b->r32(ea), v1 = b->r32(ea + 4); if (wb) c->r[rn] = nb; c->r[rd] = v0; c->r[rd + 1] = v1; }
        else { b->w32(ea, c->r[rd]); b->w32(ea + 4, c->r[rd + 1]); if (wb) c->r[rn] = nb; }
        return 0;
    }
    if ((op == 0 || op == 1) && ((w >> 23) & 3) == 2 && !((w >> 20) & 1)) {   /* misc */
        uint32_t lo4 = (w >> 4) & 15, mop = (w >> 21) & 3;
        if (op == 1 || lo4 == 0) {
            if (op == 0 && !(mop & 1)) { c->r[rd] = (w >> 22) & 1 ? cpu_read_spsr(c) : CPSR_GET(c); return 0; }  /* mrs */
            uint32_t v = op == 1 ? ror32(w & 0xFF, ((w >> 8) & 15) * 2) : c->r[rm];  /* msr */
            uint32_t mask = 0;
            for (int f = 0; f < 4; f++) if ((w >> (16 + f)) & 1) mask |= 0xFFu << (8 * f);
            if ((w >> 22) & 1) { cpu_write_spsr(c, v, mask); return 0; }
            if (mask & 0xF8000000) { c->n = v >> 31; c->z = (v >> 30) & 1; c->cf = (v >> 29) & 1; c->v = (v >> 28) & 1; c->q = (v >> 27) & 1; }
            if (mask & 0x07FFFFFF) cpu_write_cpsr_ctl(c, v, mask & 0x07FFFFFF);
            return 0;
        }
        if (lo4 == 1 && mop == 1) return jump(s, R(s, rm, 0), exit_lr);                 /* bx */
        if (lo4 == 1 && mop == 3) { c->r[rd] = clz32(c->r[rm]); return 0; }             /* clz */
        if (lo4 == 3 && mop == 1) { do_call(s, R(s, rm, 0), a + 4); return 0; }         /* blx reg */
        if (lo4 == 5) {
            uint32_t m = c->r[rm], n = c->r[rn];
            c->r[rd] = mop == 0 ? sat_add(c, m, n) : mop == 1 ? sat_sub(c, m, n)
                     : mop == 2 ? sat_add(c, m, sat_add(c, n, n)) : sat_sub(c, m, sat_add(c, n, n));
            return 0;
        }
        if (lo4 == 7) { cpu_breakpoint(c, a, 0); return 0; }
        if ((lo4 & 9) == 8) {                                         /* DSP multiplies */
            int x = (w >> 5) & 1, y = (w >> 6) & 1;
            int32_t mh = half(c->r[rm], x), sh = half(c->r[rs], y);
            switch (mop) {
            case 0: c->r[rn] = add_q(c, (uint32_t)(mh * sh), c->r[rd]); break;
            case 1: {
                uint32_t p = (uint32_t)(((int64_t)(int32_t)c->r[rm] * sh) >> 16);
                c->r[rn] = x ? p : add_q(c, p, c->r[rd]);
                break;
            }
            case 2: {
                uint64_t acc = ((uint64_t)c->r[rn] << 32) | c->r[rd];
                acc += (uint64_t)(int64_t)(mh * sh);
                c->r[rd] = (uint32_t)acc; c->r[rn] = (uint32_t)(acc >> 32);
                break;
            }
            default: c->r[rn] = (uint32_t)(mh * sh);
            }
            return 0;
        }
        rt_fatal("interp: unknown misc instruction %08x at %08x\n", w, a);
    }
    if (op == 4) {                                                    /* ldm / stm */
        uint32_t P = (w >> 24) & 1, U = (w >> 23) & 1, S = (w >> 22) & 1, W = (w >> 21) & 1, L = (w >> 20) & 1;
        uint32_t list = w & 0xFFFF, n = (uint32_t)__builtin_popcount(list);
        uint32_t base = c->r[rn];
        uint32_t addr = U ? base + (P ? 4 : 0) : base - 4 * n + (P ? 0 : 4);
        uint32_t nb = U ? base + 4 * n : base - 4 * n;
        if (L) {
            uint32_t vals[16]; uint32_t k = 0;
            for (int r = 0; r < 16; r++) if (list >> r & 1) vals[r] = b->r32(addr + 4 * k++);
            if (W && !(list >> rn & 1)) c->r[rn] = nb;
            for (int r = 0; r < 15; r++) if (list >> r & 1) c->r[r] = vals[r];
            if (list >> 15 & 1) {
                if (S) cpu_exception_return(c, vals[15]);
                return write_pc(s, vals[15], exit_lr, 1);
            }
        } else {
            uint32_t k = 0;
            for (int r = 0; r < 16; r++) if (list >> r & 1) {
                uint32_t v = r == 15 ? a + 12 : c->r[r];
                if (r == (int)rn && k != 0 && W) v = nb;
                b->w32(addr + 4 * k++, v);
            }
            if (W) c->r[rn] = nb;
        }
        return 0;
    }
    if (op == 5) {                                                    /* b / bl */
        uint32_t t = a + 8 + (sx(w & 0xFFFFFF, 24) << 2);
        if ((w >> 24) & 1) { do_call(s, t, a + 4); return 0; }
        return jump(s, t, exit_lr);
    }
    if (op == 7 && (w >> 24) & 1) { c->at = a; (s->k->id ? bios7_swi : bios_swi)(c, (w >> 16) & 0xFF); return 0; }
    if (op == 7 && (w & 0x10) && ((w >> 8) & 15) == 15) {             /* mrc / mcr p15 */
        uint32_t op1 = (w >> 21) & 7, crn = (w >> 16) & 15, op2 = (w >> 5) & 7, crm = w & 15;
        if ((w >> 20) & 1) c->r[rd] = cp15_read(c, op1, crn, crm, op2);
        else { c->at = a; cp15_write(c, op1, crn, crm, op2, R(s, rd, 4)); }
        return 0;
    }
    rt_fatal("interp: unknown instruction %08x at %08x\n", w, a);
}

/* ---------------------------------------------------------------- Thumb */
static int step_thumb(St* s, uint32_t exit_lr) {
    Cpu* c = s->c; const Bus* b = s->b;
    uint32_t a = s->pc, w = b->r16(a), pc = a + 4;
    Dec* d = dec_ent(s->k, a);
    s->cur = a;
    s->pc = a + 2;
    int hit = d->tag == (DEC_VALID | a | 1u);
    if (hit) {
        if (d->cat == T_BL) hit = d->raw == (w | b->r16(a + 2) << 16);   /* both halves must still be what the decode saw */
        else hit = d->raw == w;
    }
    if (!hit) dec_thumb(b, a, w, d);
    *interp_cyc(s->k) += d->cost;
    switch (d->cat) {
    case T_SHIFT: {
        uint32_t amt = d->f2, rsv = c->r[d->rm], cc;
        if (d->fl == 0) { if (!amt) { c->r[d->rd] = nz(c, rsv); return 0; } cc = (rsv >> (32 - amt)) & 1; c->r[d->rd] = nz(c, rsv << amt); }
        else if (d->fl == 1) { uint32_t n = amt ? amt : 32; cc = (rsv >> (n - 1)) & 1; c->r[d->rd] = nz(c, n == 32 ? 0 : rsv >> n); }
        else { uint32_t n = amt ? amt : 32; cc = (rsv >> (n - 1)) & 1; c->r[d->rd] = nz(c, (uint32_t)((int32_t)rsv >> (n > 31 ? 31 : n))); }
        c->cf = cc;
        return 0;
    }
    case T_ADDSUB: {
        uint32_t o = d->fl & 1 ? d->arg : c->r[d->rs], sv = c->r[d->rm];
        c->r[d->rd] = (d->fl >> 1) & 1 ? sub_s(c, sv, o) : add_s(c, sv, o);
        return 0;
    }
    case T_IMM8: {
        switch (d->fl) {
        case 0: c->r[d->rd] = nz(c, d->arg); break;
        case 1: (void)sub_s(c, c->r[d->rd], d->arg); break;
        case 2: c->r[d->rd] = add_s(c, c->r[d->rd], d->arg); break;
        default: c->r[d->rd] = sub_s(c, c->r[d->rd], d->arg); break;
        }
        return 0;
    }
    case T_DPREG: {
        uint32_t op = d->fl, dv = c->r[d->rd], sv = c->r[d->rs], cc;
        switch (op) {
        case 0: c->r[d->rd] = nz(c, dv & sv); break;
        case 1: c->r[d->rd] = nz(c, dv ^ sv); break;
        case 2: c->r[d->rd] = nz(c, lsl_rc(dv, sv, c->cf, &cc)); c->cf = cc; break;
        case 3: c->r[d->rd] = nz(c, lsr_rc(dv, sv, c->cf, &cc)); c->cf = cc; break;
        case 4: c->r[d->rd] = nz(c, asr_rc(dv, sv, c->cf, &cc)); c->cf = cc; break;
        case 5: c->r[d->rd] = adc_s(c, dv, sv, c->cf); break;
        case 6: c->r[d->rd] = sbc_s(c, dv, sv, c->cf); break;
        case 7: c->r[d->rd] = nz(c, ror_rc(dv, sv, c->cf, &cc)); c->cf = cc; break;
        case 8: (void)nz(c, dv & sv); break;
        case 9: c->r[d->rd] = sub_s(c, 0, sv); break;
        case 10: (void)sub_s(c, dv, sv); break;
        case 11: (void)add_s(c, dv, sv); break;
        case 12: c->r[d->rd] = nz(c, dv | sv); break;
        case 13: c->r[d->rd] = nz(c, dv * sv); break;
        case 14: c->r[d->rd] = nz(c, dv & ~sv); break;
        default: c->r[d->rd] = nz(c, ~sv); break;
        }
        return 0;
    }
    case T_PCLDR: c->r[d->rd] = b->r32((pc & ~3u) + d->arg * 4); return 0;
    case T_LDSTREG: {
        uint32_t ea = c->r[d->rm] + c->r[d->rs];
        switch (d->fl) {
        case 0: b->w32(ea & ~3u, c->r[d->rd]); break;
        case 1: b->w16(ea, (uint16_t)c->r[d->rd]); break;
        case 2: b->w8(ea, (uint8_t)c->r[d->rd]); break;
        case 3: c->r[d->rd] = load(s, ea, 3); break;
        case 4: c->r[d->rd] = load(s, ea, 0); break;
        case 5: c->r[d->rd] = load(s, ea, 2); break;
        case 6: c->r[d->rd] = load(s, ea, 1); break;
        default: c->r[d->rd] = load(s, ea, 4); break;
        }
        return 0;
    }
    case T_LDSTIMM: {
        uint32_t B = d->fl & 1, L = (d->fl >> 1) & 1, off = d->f2;
        uint32_t ea = c->r[d->rm] + (B ? off : off * 4);
        if (L) c->r[d->rd] = load(s, ea, B ? 1 : 0);
        else if (B) b->w8(ea, (uint8_t)c->r[d->rd]); else b->w32(ea & ~3u, c->r[d->rd]);
        return 0;
    }
    case T_PUSHPOP: {
        uint32_t list = d->arg;
        if (d->fl & 1) {                                                /* pop */
            uint32_t sp = c->r[13];
            for (int r = 0; r < 8; r++) if (list >> r & 1) { c->r[r] = b->r32(sp); sp += 4; }
            if ((d->fl >> 1) & 1) { uint32_t v = b->r32(sp); sp += 4; c->r[13] = sp; return jump(s, v, exit_lr); }
            c->r[13] = sp;
        } else {                                                        /* push */
            uint32_t n = (uint32_t)__builtin_popcount(list) + ((d->fl >> 1) & 1);
            uint32_t sp = c->r[13] - 4 * n, p = sp;
            for (int r = 0; r < 8; r++) if (list >> r & 1) { b->w32(p, c->r[r]); p += 4; }
            if ((d->fl >> 1) & 1) b->w32(p, c->r[14]);
            c->r[13] = sp;
        }
        return 0;
    }
    case T_SWI: { c->at = a | 1; (s->k->id ? bios7_swi : bios_swi)(c, d->arg); return 0; }
    case T_BCOND: if (cond_ok(c, d->cond)) return jump(s, (pc + (sx(d->arg, 8) << 1)) | 1, exit_lr); return 0;
    case T_B: return jump(s, (pc + d->arg) | 1, exit_lr);
    case T_BL: {
        uint32_t nxt = b->r16(a + 2);
        uint32_t off = (sx(w & 0x7FF, 11) << 12) + ((nxt & 0x7FF) << 1);
        s->pc = a + 4;
        if ((nxt >> 11) == 0x1F) do_call(s, (pc + off) | 1, (a + 4) | 1);
        else do_call(s, (pc + off) & ~3u, (a + 4) | 1);
        return 0;
    }
    default: break;
    }
    /* the rare shapes: the cascade as it was (the tests are disjoint shapes, so
       the order they are re-checked in is free); the decoded ones never get here */
    if ((w >> 10) == 0x11) {
        uint32_t op = (w >> 8) & 3, rsn = (w >> 3) & 15, rd = (w & 7) | ((w >> 4) & 8);
        uint32_t sv = rsn == 15 ? pc : c->r[rsn];
        if (op == 3) {
            if ((w >> 7) & 1) { do_call(s, sv, (a + 2) | 1); return 0; }
            return jump(s, sv, exit_lr);
        }
        uint32_t d = rd == 15 ? pc : c->r[rd];
        if (op == 1) { (void)sub_s(c, d, sv); return 0; }
        uint32_t r = op == 0 ? d + sv : sv;
        if (rd == 15) return jump(s, r | 1, exit_lr);
        c->r[rd] = r;
        return 0;
    }
    if ((w >> 12) == 8) {
        uint32_t ea = c->r[(w >> 3) & 7] + ((w >> 6) & 31) * 2, rd = w & 7;
        if ((w >> 11) & 1) c->r[rd] = b->r16(ea); else b->w16(ea, (uint16_t)c->r[rd]);
        return 0;
    }
    if ((w >> 12) == 9) {
        uint32_t ea = c->r[13] + (w & 0xFF) * 4, rd = (w >> 8) & 7;
        if ((w >> 11) & 1) c->r[rd] = load(s, ea, 0); else b->w32(ea & ~3u, c->r[rd]);
        return 0;
    }
    if ((w >> 12) == 10) { c->r[(w >> 8) & 7] = ((w >> 11) & 1 ? c->r[13] : (pc & ~3u)) + (w & 0xFF) * 4; return 0; }
    if ((w >> 8) == 0xB0) { uint32_t imm = (w & 0x7F) * 4; c->r[13] += (w & 0x80) ? -imm : imm; return 0; }
    if ((w >> 8) == 0xBE) { cpu_breakpoint(c, a, w & 0xFF); return 0; }
    if ((w >> 12) == 0xC) {
        uint32_t rb = (w >> 8) & 7, list = w & 0xFF, p = c->r[rb];
        if ((w >> 11) & 1) {
            for (int r = 0; r < 8; r++) if (list >> r & 1) { c->r[r] = b->r32(p); p += 4; }
            if (!(list >> rb & 1)) c->r[rb] = p;
        } else {
            for (int r = 0; r < 8; r++) if (list >> r & 1) { b->w32(p, c->r[r]); p += 4; }
            c->r[rb] = p;
        }
        return 0;
    }
    rt_fatal("interp: unknown Thumb instruction %04x at %08x\n", w, a);
}

unsigned long long g_interp_steps;

void interp_call(Core* k, uint32_t target) {
    St s = { k, k->cpu, k->bus, target & ~1u, (int)(target & 1), 0 };
    uint32_t exit_lr = k->cpu->r[14] & ~1u;
    LOG_DEBUG("%s interp: enter %08x (returns to %08x)\n", k->name, target, exit_lr);
    for (;;) {
        g_interp_steps++;
        if (s.thumb ? step_thumb(&s, exit_lr) : step_arm(&s, exit_lr)) return;
        if (s.pc == exit_lr) return;
        if (*interp_cyc(k) >= interp_sync_at(k))            /* the budget the generated code checks at its entries and loop heads */
            recomp_budget_expired(s.c);
    }
}

/* Runs from `target` on and never ends: a CPU that goes on from where a snapshot was taken (threads.c) has no caller to return to. */
void interp_resume(Core* k, uint32_t target) {
    St s = { k, k->cpu, k->bus, target & ~1u, (int)(target & 1), 0 };
    const uint32_t never = 0xFFFFFFE0u;
    LOG_INFO("%s interp: continues at %08x\n", k->name, target);
    for (;;) {
        g_interp_steps++;
        if (s.thumb ? step_thumb(&s, never) : step_arm(&s, never)) rt_fatal("%s interp: ran into the end of a resumed thread\n", k->name);
    }
}
