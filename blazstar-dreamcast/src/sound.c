/* SPDX-License-Identifier: GPL-3.0-only */
/* Z80 a 4 MHz e YM2610 a 8 MHz. O tempo anda em blocos de SND_BLOCK amostras: o Z80 roda o bloco, depois o chip faz o som dele. */
#include "sound.h"
#include <string.h>
#define CPS 108                         /* ciclos do Z80 por amostra */
typedef union { u16 w; struct { u8 l, h; } b; } rp;
static struct {
    rp af, bc, de, hl, ix, iy; u16 af2, bc2, de2, hl2, sp; u32 pc;
    u8 iff, halt, ei, nmi, irq, i; u32 cyc;
    const u8 *pg[32]; u8 ram[2048];
} z;
static const u8 *rom;
static u8 sz[256], szp[256];
static struct { u8 cmd, pending, gate, up, wait; u8 q[64]; u32 in, out; } lt;
#ifndef W03
#define W03 18
#define W1 5
#endif
static u32 io_in(u32 p); static void io_out(u32 p, u32 v);
u32 snd_waits;

/* ---- Z80 ---- */
#define A z.af.b.h
#define F z.af.b.l
#define B z.bc.b.h
#define C z.bc.b.l
#define D z.de.b.h
#define E z.de.b.l
#define H z.hl.b.h
#define L z.hl.b.l
#define BC z.bc.w
#define DE z.de.w
#define RD(a) rd8(a)
#define WR(a, v) wr8(a, v)
#define FETCH() (pc = pc + 1 & 0xffff, rd8(pc - 1 & 0xffff))
static inline u32 rd8(u32 a) { return z.pg[a >> 11][a]; }
static inline void wr8(u32 a, u32 v) { if (a >= 0xf800) z.ram[a & 0x7ff] = (u8)v; }
static inline u32 f16(u32 *pc) { u32 a = *pc; *pc = a + 2 & 0xffff; return rd8(a) | rd8(a + 1 & 0xffff) << 8; }
#define FETCH16() f16(&pc)
static inline u32 pop16(void) { u32 a = z.sp; z.sp += 2; return rd8(a) | rd8(a + 1 & 0xffff) << 8; }
static inline void push16(u32 v) { z.sp--; wr8(z.sp, v >> 8 & 255); z.sp--; wr8(z.sp, v & 255); }
#define POP() pop16()
#define PUSH(v) push16(v)
static inline void add8(u32 v, u32 c) { u32 a = A, r = a + v + c; F = (u8)(sz[r & 255] | r >> 8 | ((a ^ v ^ r) & 0x10) | (~(a ^ v) & (a ^ r) & 0x80) >> 5); A = (u8)r; }
static inline u32 sub8(u32 v, u32 c) { u32 a = A, r = a - v - c; F = (u8)(sz[r & 255] | (r >> 8 & 1) | 2 | ((a ^ v ^ r) & 0x10) | ((a ^ v) & (a ^ r) & 0x80) >> 5); return r; }
static inline u8 inc8(u32 v) { v = v + 1 & 255; F = (u8)((F & 1) | sz[v] | (v & 15 ? 0 : 0x10) | (v == 0x80 ? 4 : 0)); return (u8)v; }
static inline u8 dec8(u32 v) { v = v - 1 & 255; F = (u8)((F & 1) | 2 | sz[v] | ((v & 15) == 15 ? 0x10 : 0) | (v == 0x7f ? 4 : 0)); return (u8)v; }
static inline u16 add16(u32 a, u32 v) { u32 r = a + v; F = (u8)((F & 0xc4) | ((a ^ v ^ r) >> 8 & 0x10) | r >> 16); return (u16)r; }
static void daa(void) {
    u32 a = A, c = F & 1, d = 0, n = F & 2, h;
    if ((F & 0x10) || (a & 15) > 9) d = 6;
    if (c || a > 0x99) { d |= 0x60; c = 1; }
    h = n ? (F & 0x10) && (a & 15) < 6 : (a & 15) > 9;
    A = (u8)(n ? a - d : a + d); F = (u8)(szp[A] | c | n | h << 4);
}
/* o programa espera dando voltas em dois lacos (um deles conta as voltas) ate a interrupcao mexer na fila: pula as voltas inteiras.
 * Os lacos sao os mesmos em cada versao do programa, com outros enderecos de memoria: idle_find le os enderecos do proprio laco */
static u32 idle3;   /* programa da Nazca: ld a,(hl); and a; jp z,volta, com hl = F801 */
static u32 idle4;   /* Blazing Star: o mesmo laco do idle2 com um EI na frente (50 ciclos a volta) */
static u32 idle1, idle2, idc, idx1, idx2, idq1, idq2;
static u32 idle(u32 pc, u32 cyc, u32 until) {
    const u8 *m = z.pg[31]; u32 n, t = pc == idle1 ? 117 : pc == idle4 ? 50 : 46;
    if ((s32)(until - cyc) < (s32)t || (pc == idle4 && (!(z.iff & 1) || z.irq || z.nmi)) || m[idq2] != m[idq1] || (pc == idle1 && m[idx2] != m[idx1])) return cyc;
    n = (until - cyc) / t; if (pc == idle1) z.ram[idc - 0xf800] = (u8)(z.ram[idc - 0xf800] + n);
    return cyc + n * t;                     /* os registradores ja estao como no fim de uma volta */
}
static u32 idle_ad(u32 a) { return rom[a] | rom[a + 1] << 8; }
static int idle_is(u32 a, const char *p) { for (; *p; p++, a++) if (*p != '?' && rom[a] != (u8)*p) return 0; return 1; }
static void idle_find(void) {
    u32 a; idle1 = idle2 = idle3 = idle4 = 0x10000;
    for (a = 0x100; a < 0x300; a++) if (idle_is(a, "\xfb\x3a??\x47\x3a??\xb8\x28\xf5") && idle_ad(a + 2) >= 0xf800 && idle_ad(a + 6) >= 0xf800) { idle4 = a; idq2 = idle_ad(a + 2); idq1 = idle_ad(a + 6); return; }
    for (a = 0x100; a < 0x3000; a++) if (rom[a] == 0x21 && idle_ad(a + 1) == 0xf801 && rom[a + 3] == 0x7e && rom[a + 4] == 0xa7 && rom[a + 5] == 0xca && idle_ad(a + 6) == a + 3) { idle3 = a + 3; return; }
    for (a = 0x100; a < 0x300 && idle2 == 0x10000; a++) if (idle_is(a, "\x3a??\x47\x3a??\xb8\x28\xf6")) { idle2 = a; idq2 = idle_ad(a + 1); idq1 = idle_ad(a + 5); }
    if (idle2 == 0x10000 || idq1 < 0xf800 || idq2 < 0xf800) { idle2 = 0x10000; return; }
    for (a = 0x100; a < 0x300; a++) if (idle_is(a, "\x3a??\x3c\x32??\x3a??\x47\x3a??\xb8\x20\x19\x3a??\x47\x3a??\xb8\x28\xe5") && idle_ad(a + 1) == idle_ad(a + 5) && idle_ad(a + 18) == idq2 && idle_ad(a + 22) == idq1) {
        idc = idle_ad(a + 1); idx2 = idle_ad(a + 8); idx1 = idle_ad(a + 12); if (idc >= 0xf800 && idx1 >= 0xf800 && idx2 >= 0xf800) idle1 = a; return; }
}
static u32 rot(u32 k, u32 v) {
    u32 c, r;
    switch (k) {
    case 0: c = v >> 7; r = v << 1 | c; break;           case 1: c = v & 1; r = v >> 1 | c << 7; break;
    case 2: c = v >> 7; r = v << 1 | (F & 1); break;     case 3: c = v & 1; r = v >> 1 | (F & 1) << 7; break;
    case 4: c = v >> 7; r = v << 1; break;               case 5: c = v & 1; r = v >> 1 | (v & 0x80); break;
    case 6: c = v >> 7; r = v << 1 | 1; break;           default: c = v & 1; r = v >> 1; break;
    }
    r &= 255; F = (u8)(szp[r] | c); return r;
}
static u8 *const reg8[8] = { &B, &C, &D, &E, &H, &L, 0, &A };
static u32 cbval(u32 op, u32 v) {           /* devolve o valor novo, ou 256 se so testa */
    u32 y = op >> 3 & 7;
    switch (op >> 6) {
    case 0: return rot(y, v);
    case 1: v &= 1u << y; F = (u8)((F & 1) | 0x10 | (v ? v & 0x80 : 0x44)); return 256;
    case 2: return v & ~(1u << y);
    }
    return v | 1u << y;
}
static const u8 cc[256] = {
    4,10,7,6,4,4,7,4,4,11,7,6,4,4,7,4, 8,10,7,6,4,4,7,4,12,11,7,6,4,4,7,4, 7,10,16,6,4,4,7,4,7,11,16,6,4,4,7,4, 7,10,13,6,11,11,10,4,7,11,13,6,4,4,7,4,
    4,4,4,4,4,4,7,4,4,4,4,4,4,4,7,4, 4,4,4,4,4,4,7,4,4,4,4,4,4,4,7,4, 4,4,4,4,4,4,7,4,4,4,4,4,4,4,7,4, 7,7,7,7,7,7,4,7,4,4,4,4,4,4,7,4,
    4,4,4,4,4,4,7,4,4,4,4,4,4,4,7,4, 4,4,4,4,4,4,7,4,4,4,4,4,4,4,7,4, 4,4,4,4,4,4,7,4,4,4,4,4,4,4,7,4, 4,4,4,4,4,4,7,4,4,4,4,4,4,4,7,4,
    5,10,10,10,10,11,7,11,5,10,10,0,10,17,7,11, 5,10,10,11,10,11,7,11,5,4,10,11,10,0,7,11, 5,10,10,19,10,11,7,11,5,4,10,4,10,0,7,11, 5,10,10,4,10,11,7,11,5,6,10,4,10,0,7,11 };
static u32 z_ed(u32 pc, u32 *cy) {
    u32 op = rd8(pc), y = op >> 3 & 7, k = 8; pc = pc + 1 & 0xffff;
    u16 *const pair[4] = { &BC, &DE, &z.hl.w, &z.sp };
    if (op >= 0x40 && op < 0x80) switch (op & 7) {
    case 0: { u32 v; k = 12; z.cyc = *cy + k; v = io_in(BC); if (y != 6) *reg8[y] = (u8)v; F = (u8)((F & 1) | szp[v]); } break;
    case 1: k = 12; z.cyc = *cy + k; io_out(BC, y == 6 ? 0 : *reg8[y]); break;
    case 2: { u32 a = z.hl.w, v = *pair[y >> 1], c = F & 1, r; k = 15;
        if (y & 1) { r = a + v + c; F = (u8)((r >> 8 & 0x80) | (r & 0xffff ? 0 : 0x40) | ((a ^ v ^ r) >> 8 & 0x10) | (~(a ^ v) & (a ^ r) & 0x8000) >> 13 | r >> 16); }
        else { r = a - v - c; F = (u8)((r >> 8 & 0x80) | (r & 0xffff ? 0 : 0x40) | ((a ^ v ^ r) >> 8 & 0x10) | ((a ^ v) & (a ^ r) & 0x8000) >> 13 | 2 | (r >> 16 & 1)); }
        z.hl.w = (u16)r; } break;
    case 3: { u32 a = f16(&pc); u16 *q = pair[y >> 1]; k = 20; if (y & 1) *q = (u16)(rd8(a) | rd8(a + 1 & 0xffff) << 8); else { wr8(a, *q & 255); wr8(a + 1 & 0xffff, *q >> 8); } } break;
    case 4: { u32 v = A; A = 0; A = (u8)sub8(v, 0); } break;
    case 5: k = 14; pc = pop16(); z.iff = z.iff & 2 ? 3 : 0; break;      /* RETN/RETI devolvem o estado das interrupcoes de antes da NMI */
    case 6: break;
    case 7: switch (y) {
        case 0: k = 9; z.i = A; break; case 1: k = 9; break;
        case 2: case 3: k = 9; A = y == 2 ? z.i : (u8)(z.cyc >> 2 & 127); F = (u8)((F & 1) | sz[A] | (z.iff & 2 ? 4 : 0)); break;
        case 4: { u32 m = rd8(z.hl.w); k = 18; wr8(z.hl.w, (A << 4 | m >> 4) & 255); A = (u8)((A & 0xf0) | (m & 15)); F = (u8)((F & 1) | szp[A]); } break;
        case 5: { u32 m = rd8(z.hl.w); k = 18; wr8(z.hl.w, (m << 4 | (A & 15)) & 255); A = (u8)((A & 0xf0) | m >> 4); F = (u8)((F & 1) | szp[A]); } break;
        } break;
    }
    else if (op >= 0xa0 && op < 0xc0 && (op & 7) < 4) {
        s32 s = y & 1 ? -1 : 1; int rep = y & 2; k = 16;
        switch (op & 7) {
        case 0: wr8(DE, rd8(z.hl.w)); z.hl.w = (u16)(z.hl.w + s); DE = (u16)(DE + s); BC--; F = (u8)((F & 0xc1) | (BC ? 4 : 0)); if (rep && BC) { pc = pc - 2 & 0xffff; k = 21; } break;
        case 1: { u32 v = rd8(z.hl.w), a = A, r = a - v & 255; z.hl.w = (u16)(z.hl.w + s); BC--; F = (u8)((F & 1) | 2 | sz[r] | ((a ^ v ^ r) & 0x10) | (BC ? 4 : 0)); if (rep && BC && r) { pc = pc - 2 & 0xffff; k = 21; } } break;
        case 2: z.cyc = *cy + k; { u32 v = io_in(BC); wr8(z.hl.w, v); z.hl.w = (u16)(z.hl.w + s); B--; F = (u8)(sz[B] | 2 | (F & 1)); if (rep && B) { pc = pc - 2 & 0xffff; k = 21; } } break;
        case 3: z.cyc = *cy + k; { u32 v = rd8(z.hl.w); B--; io_out(BC, v); z.hl.w = (u16)(z.hl.w + s); F = (u8)(sz[B] | 2 | (F & 1)); if (rep && B) { pc = pc - 2 & 0xffff; k = 21; } } break;
        }
    }
    *cy += k; return pc;
}
static void __attribute__((optimize("no-gcse"))) z80_run(u32 until) {
    u32 pc = z.pc, cyc = z.cyc, op;
    for (;;) {
        if (z.nmi) { z.nmi = 0; if (z.halt) { z.halt = 0; } z.iff &= ~1; push16(pc); pc = 0x66; cyc += 11; }
        else if (z.irq && (z.iff & 1) && !z.ei) { z.halt = 0; z.iff = 0; push16(pc); pc = 0x38; cyc += 13; }
        else if (z.halt) { if ((s32)(until - cyc) > 0) cyc = until; break; }
        z.ei = 0;
        /* so EI, IN/OUT e as voltas de interrupcao mudam o que se pergunta acima: o resto roda direto */
        while ((s32)(until - cyc) > 0) {
            op = FETCH();
            cyc += cc[op];
#define HLW z.hl.w
#define HH H
#define LL L
#define EA() z.hl.w
            if (op == 0xcb) {
                u32 o = FETCH(), k = o & 7, v; if (k == 6) { v = cbval(o, rd8(z.hl.w)); if (v < 256) wr8(z.hl.w, v); cyc += (o >> 6) == 1 ? 12 : 15; } else { v = cbval(o, *reg8[k]); if (v < 256) *reg8[k] = (u8)v; cyc += 8; }
                continue;
            }
            if (op == 0xed) { z.cyc = cyc; pc = z_ed(pc, &cyc); break; }
            if ((op & 0xdf) == 0xdd) {
                rp *ix = op == 0xdd ? &z.ix : &z.iy;
                cyc += 4; op = FETCH();
                if ((op & 0xdf) == 0xdd) { pc = pc - 1 & 0xffff; continue; }
                if (op == 0xed) { pc = z_ed(pc, &cyc); break; }
                if (op == 0xcb) { u32 a = ix->w + (s8)FETCH() & 0xffff, o = FETCH(), v = cbval(o, rd8(a)); if (v < 256) { wr8(a, v); if ((o & 7) != 6) *reg8[o & 7] = (u8)v; cyc += 19; } else cyc += 16; continue; }
                cyc += cc[op]; if ((op >= 0x40 && op < 0xc0 && ((op & 7) == 6 || (op >> 3) == 14) && op != 0x76) || op == 0x34 || op == 0x35) cyc += 8; else if (op == 0x36) cyc += 5;
#undef HLW
#undef HH
#undef LL
#undef EA
#define HLW ix->w
#define HH ix->b.h
#define LL ix->b.l
#define EA() (ix->w + (s8)FETCH() & 0xffff)
#include "z80ops.h"
                if (z.halt || z.ei) break;
                continue;
            }
#undef HLW
#undef HH
#undef LL
#undef EA
#define HLW z.hl.w
#define HH H
#define LL L
#define EA() z.hl.w
#include "z80ops.h"
            if (z.halt || z.ei) break;
        }
        if ((s32)(until - cyc) <= 0) break;
        continue;
    io:
        if ((s32)(until - cyc) <= 0) break;
    }
    z.pc = pc; z.cyc = cyc;
}
#undef A
#undef F
#undef B
#undef C
#undef D
#undef E
#undef H
#undef L
#undef BC
#undef DE

/* ---- YM2610 ---- */
#include "ymtab.h"
enum { ATT, DEC, SUS, REL };
typedef struct {
    u32 ph, step; s32 env; u32 vol;     /* fase 10.11, atenuacao 0-3ff, atenuacao pronta em 4.8 */
    u8 st, key, mask_ok; u8 rate[4]; u16 sl, tl; u32 emask, esh, einc;
} op_t;
typedef struct { op_t o[4]; s32 fb0, fb1; u8 dirty; } fm_t;        /* o[]: na ordem S1 S2 S3 S4 da ligacao */
static fm_t fm[4]; static const u8 fmno[4] = { 1, 2, 5, 6 };
typedef struct { u32 at, end; const u8 *p; s32 acc, out; u8 on, nib, byte, step; } pa_t;
static pa_t pa[6]; static s16 pa_delta[49 * 16]; static u8 pa_next[49 * 16];
static struct { u32 at, pos; const u8 *p; s32 acc, prev, step; u8 on, nib, byte; } pb;
static struct { s32 left[3]; u8 lv[3]; s32 nleft; u32 lfsr, ecount, estate; } sg;
static u8 yr[0x200]; static u32 ya; static u8 y_status, eos, eosmask;
static u32 egc; static u32 tm_at[2]; static u8 tm_on[2];
static s32 mixl[SND_BLOCK], mixr[SND_BLOCK];
static u16 sint[1024];

static void eg_rate(op_t *o) {              /* prepara o relogio da envoltoria para o estado atual */
    u32 r = o->rate[o->st], s = r >> 2;
    o->einc = inc_table[r]; o->esh = s <= 11 ? 11 - s : 0; o->emask = s < 11 ? (1u << (11 - s)) - 1 : 0;
}
static inline void op_vol(op_t *o) { u32 v = (u32)o->env + o->tl; o->vol = o->env > 0x380 ? 0x1000 : (v > 0x3ff ? 0x3ff : v) << 2; }
static inline void eg_pend(op_t *o) { if ((o->st == ATT && !o->env) || (o->st == DEC && o->env >= o->sl)) o->emask = 0; }
static void key(op_t *o, int on) {
    if (on == o->key) return;
    o->key = (u8)on;
    if (on) { if (o->st != ATT) { o->st = ATT; o->ph = 0; if (o->rate[ATT] >= 62) o->env = 0; } }
    else o->st = REL;
    eg_rate(o); op_vol(o); eg_pend(o);
}
static u32 eff(u32 raw, u32 ks) { return raw ? (raw + ks > 63 ? 63 : raw + ks) : 0; }
static void prepare(int c) {                /* registradores -> operadores */
    fm_t *f = &fm[c]; u32 n = fmno[c], hi = n >= 4 ? 0x100 : 0, ch = n & 3, k; const u8 *r = yr + hi;
    u32 bf = r[0xa0 + ch] | (r[0xa4 + ch] & 0x3f) << 8, kc = (bf >> 10 & 15) << 1 | (0xfe80 >> (bf >> 7 & 15) & 1);
    static const u8 slot[4] = { 0, 8, 4, 12 };       /* S1 S2 S3 S4 -> registrador */
    f->dirty = 0;
    for (k = 0; k < 4; k++) {
        op_t *o = &f->o[k]; u32 a = slot[k] + ch, dm = r[0x30 + a], m = (dm & 15) * 2, st, ks = kc >> ((r[0x50 + a] >> 6) ^ 3), sl; s32 dt = detune[kc][dm >> 4 & 3];
        if (!m) m = 1;
        if (dm & 0x40) dt = -dt;
        st = ((((bf & 0x7ff) << 1) << (bf >> 11 & 7)) >> 2) + (u32)dt; st &= 0x1ffff; st = st * m >> 1;
        o->step = st * 3; o->tl = (u16)((r[0x40 + a] & 0x7f) << 3);
        o->rate[ATT] = (u8)eff((r[0x50 + a] & 31) * 2, ks); o->rate[DEC] = (u8)eff((r[0x60 + a] & 31) * 2, ks); o->rate[SUS] = (u8)eff((r[0x70 + a] & 31) * 2, ks);
        o->rate[REL] = (u8)eff((r[0x80 + a] & 15) * 4 + 2, ks);
        sl = r[0x80 + a] >> 4; sl |= (sl + 1) & 16; o->sl = (u16)(sl << 5);
        eg_rate(o); op_vol(o); eg_pend(o);
    }
}
/* um toque da envoltoria; so e chamado quando (t & emask) == 0 */
static void eg_tick(op_t *o, u32 t) {
    u32 i;
    if (o->st == ATT && !o->env) { o->st = DEC; eg_rate(o); }
    if (o->st == DEC && o->env >= o->sl) { o->st = SUS; eg_rate(o); }
    if (!(t & o->emask) && (i = o->einc >> ((t >> o->esh & 7) * 4) & 15)) {
        if (o->st == ATT) { if (o->rate[ATT] < 62) o->env += (~o->env * (s32)i) >> 4; }
        else { o->env += i; if (o->env > 0x3ff) o->env = 0x3ff; }
        op_vol(o);
    }
    eg_pend(o);     /* muda de estado no proximo toque */
}
/* um operador no bloco todo: trechos com a envoltoria parada, para o laco de dentro ficar curto */
#define WAVE(m) ph += step; v = sint[(ph >> 11) + (u32)(m) & 0x3ff]; e = (v & 0x7fff) + vol; e = pow_table[e & 255] >> (e >> 8)
static void op_run(op_t *o, const s32 *mod, s32 *out) {
    u32 t = egc, ph = o->ph, step = o->step, v, e, vol; int i = 0, n;
    while (i < SND_BLOCK) {
        t++; if (!(t & o->emask)) eg_tick(o, t);
        n = (int)((t | o->emask) + 1 - t) * 2; if (n > SND_BLOCK - i) n = SND_BLOCK - i;
        t += (n >> 1) - 1; i += n; vol = o->vol;
        if (vol >= 0x1000) { ph += step * n; if (mod) mod += n; do { *out++ = 0; } while (--n); }
        else if (mod) do { WAVE(*mod++ >> 1); *out++ = v & 0x8000 ? -(s32)e : (s32)e; } while (--n);
        else do { WAVE(0); *out++ = v & 0x8000 ? -(s32)e : (s32)e; } while (--n);
    }
    o->ph = ph;
}
static void op_first(op_t *o, u32 fb, fm_t *f, s32 *out) {       /* S1, com a realimentacao */
    u32 t = egc, ph = o->ph, step = o->step, v, e, vol; int i = 0, n; s32 a = f->fb0, b = f->fb1;
    fb = 10 - fb;
    while (i < SND_BLOCK) {
        t++; if (!(t & o->emask)) eg_tick(o, t);
        n = (int)((t | o->emask) + 1 - t) * 2; if (n > SND_BLOCK - i) n = SND_BLOCK - i;
        t += (n >> 1) - 1; i += n; vol = o->vol;
        if (vol >= 0x1000) { ph += step * n; do { *out++ = 0; } while (--n); a = b = 0; }
        else do { WAVE((a + b) >> fb); a = b; b = v & 0x8000 ? -(s32)e : (s32)e; *out++ = b; } while (--n);
    }
    o->ph = ph; f->fb0 = a; f->fb1 = b;
}
static void sum(s32 *a, const s32 *b) { int i; for (i = 0; i < SND_BLOCK; i++) a[i] += b[i]; }
static void fm_make(int c) {
    static s32 w[4][SND_BLOCK]; s32 *a = w[0], *b = w[1], *d = w[2], *e = w[3];
    fm_t *f = &fm[c]; op_t *o = f->o; u32 n = fmno[c]; const u8 *r = yr + (n >= 4 ? 0x100 : 0); u32 al = r[0xb0 + (n & 3)] & 7, fb = r[0xb0 + (n & 3)] >> 3 & 7, pan = r[0xb4 + (n & 3)]; int i;
    if (f->dirty) prepare(c);
    for (i = 0; i < 4 && o[i].st == REL && o[i].env >= 0x380; i++);
    if (i == 4) { f->fb0 = f->fb1 = 0; for (i = 0; i < 4; i++) { o[i].env = 0x3ff; o[i].vol = 0x1000; o[i].ph += o[i].step * SND_BLOCK; } return; }
    if (fb) op_first(o, fb, f, a); else op_run(o, 0, a);
    switch (al) {
    case 0: op_run(o + 1, a, b); op_run(o + 2, b, d); op_run(o + 3, d, e); break;
    case 1: op_run(o + 1, 0, b); sum(b, a); op_run(o + 2, b, d); op_run(o + 3, d, e); break;
    case 2: op_run(o + 1, 0, b); op_run(o + 2, b, d); sum(d, a); op_run(o + 3, d, e); break;
    case 3: op_run(o + 1, a, b); op_run(o + 2, 0, d); sum(d, b); op_run(o + 3, d, e); break;
    case 4: op_run(o + 1, a, b); op_run(o + 2, 0, d); op_run(o + 3, d, e); sum(e, b); break;
    case 5: op_run(o + 1, a, b); op_run(o + 2, a, d); op_run(o + 3, a, e); sum(e, b); sum(e, d); break;
    case 6: op_run(o + 1, a, b); op_run(o + 2, 0, d); op_run(o + 3, 0, e); sum(e, b); sum(e, d); break;
    default: op_run(o + 1, 0, b); op_run(o + 2, 0, d); op_run(o + 3, 0, e); sum(e, b); sum(e, d); sum(e, a); break;
    }
    if (pan & 0x80) for (i = 0; i < SND_BLOCK; i++) mixl[i] += e[i] >> 1;
    if (pan & 0x40) for (i = 0; i < SND_BLOCK; i++) mixr[i] += e[i] >> 1;
}
static const u8 *vbyte(u32 at) { const u8 *p = snd_page(at >> SND_PAGE); if (!p) { snd_waits++; return 0; } return p + (at & ((1 << SND_PAGE) - 1)); }
static void pa_key(int c) {
    pa_t *q = &pa[c]; u32 k;
    q->at = (u32)(yr[0x110 + c] | yr[0x118 + c] << 8) << 8; q->end = (u32)((yr[0x120 + c] | yr[0x128 + c] << 8) + 1) << 8;
    q->on = 1; q->nib = 0; q->acc = q->out = 0; q->step = 0; q->p = 0;
    for (k = 0; k < 2; k++) snd_page((q->at >> SND_PAGE) + k & (0xffffff >> SND_PAGE));
}
static void pa_make(int c) {
    pa_t *q = &pa[c]; u32 lv = yr[0x108 + c], tl = yr[0x101], vol = ((lv & 31) ^ 31) + ((tl & 63) ^ 63), mul = 15 - (vol & 7), sh = 5 + (vol >> 3); int i;
    s32 *l = mixl, *r = mixr;
    if (!q->on) return;
    for (i = 0; i < SND_BLOCK; i += 2) {
        u32 d, k; s32 o, h;
        if (!q->nib) {
            if (((q->at ^ q->end) & 0xfffff) == 0) { q->on = 0; eos |= 1 << c; return; }
            if (!q->p || !(q->at & ((1 << SND_PAGE) - 1))) { q->p = vbyte(q->at); if (!q->p) return; snd_page((q->at >> SND_PAGE) + 1 & (0xffffff >> SND_PAGE)); }
            q->byte = *q->p++; q->at++; d = q->byte >> 4; q->nib = 1;
        } else { d = q->byte & 15; q->nib = 0; }
        k = q->step * 16 + d; q->acc = (q->acc + pa_delta[k]) & 0xfff; q->step = pa_next[k];
        o = vol >= 63 ? 0 : (((s32)(s16)(q->acc << 4) * (s32)mul) >> sh) & ~3; o -= o >> 5; h = (q->out + o) >> 1; q->out = o;
        if (lv & 0x80) { l[i] += h; l[i + 1] += o; }
        if (lv & 0x40) { r[i] += h; r[i + 1] += o; }
    }
}
static void pb_start(void) { pb.at = (u32)(yr[0x12] | yr[0x13] << 8) << 8; pb.on = 1; pb.nib = 0; pb.pos = 0; pb.acc = pb.prev = 0; pb.step = 127; pb.p = 0; snd_page(pb.at >> SND_PAGE & (0xffffff >> SND_PAGE)); }
static void pb_make(void) {
    static const u8 sc[8] = { 57, 57, 57, 57, 77, 102, 128, 153 };
    u32 dn = (yr[0x19] | yr[0x1a] << 8) * 3 >> 1, end = ((u32)(yr[0x14] | yr[0x15] << 8) + 1) * 256 - 1; int i, lv = yr[0x1b], pan = yr[0x11];
    if (!pb.on) return;
    for (i = 0; i < SND_BLOCK; i++) {
        s32 o;
        pb.pos += dn;
        while (pb.pos >= 0x10000) {
            u32 d; s32 e;
            if (!pb.nib) {
                if (!pb.p || !(pb.at & ((1 << SND_PAGE) - 1))) { pb.p = vbyte(pb.at); if (!pb.p) { pb.pos &= 0xffff; return; } snd_page((pb.at >> SND_PAGE) + 1 & (0xffffff >> SND_PAGE)); }
                pb.byte = *pb.p; d = pb.byte >> 4; pb.nib = 1;
            } else {
                d = pb.byte & 15; pb.nib = 0;
                if (pb.at == end) { if (yr[0x10] & 0x10) { u32 pos = pb.pos - 0x10000; pb_start(); pb.pos = pos; continue; } pb.on = 0; eos |= 0x80; return; }
                pb.at = pb.at + 1 & 0xffffff; pb.p++;
            }
            pb.pos -= 0x10000; pb.prev = pb.acc;
            e = (s32)(2 * (d & 7) + 1) * pb.step >> 3; if (d & 8) e = -e;
            pb.acc += e; if (pb.acc > 32767) pb.acc = 32767; if (pb.acc < -32768) pb.acc = -32768;
            pb.step = pb.step * sc[d & 7] >> 6; if (pb.step < 127) pb.step = 127; if (pb.step > 24576) pb.step = 24576;
        }
        o = pb.prev + ((pb.acc - pb.prev) * (s32)(pb.pos >> 2) >> 14); o = o * lv >> 9;
        if (pan & 0x80) mixl[i] += o;
        if (pan & 0x40) mixr[i] += o;
    }
}
static void ssg_make(void) {                /* relogio de 250 kHz: 6,75 por amostra; conta em quartos */
    static const u8 amp[32] = { 0, 7, 8, 10, 11, 12, 14, 15, 17, 20, 22, 25, 28, 31, 35, 40, 45, 50, 56, 63, 71, 80, 90, 101, 113, 127, 143, 160, 180, 202, 227, 255 };
    int c, i; u32 np = (yr[6] & 31) ? (yr[6] & 31) * 8 : 8, ev = 0; static u8 nz[SND_BLOCK]; int noise = 0;
    for (c = 0; c < 3; c++) { if ((yr[8 + c] & 31) && !(yr[7] >> (3 + c) & 1)) noise = 1; }
    if (noise) for (i = 0; i < SND_BLOCK; i++) { sg.nleft -= 27; while (sg.nleft <= 0) { sg.nleft += np; sg.lfsr = (sg.lfsr ^ ((sg.lfsr ^ sg.lfsr >> 3) & 1) << 17) >> 1; } nz[i] = sg.lfsr & 1; }
    { u32 ep = yr[11] | yr[12] << 8, sh = yr[13]; if (!ep) ep = 1; sg.ecount += SND_BLOCK * 27 / 4; sg.estate += sg.ecount / ep; sg.ecount %= ep;
      if (((sh & 1) || !(sh & 8)) && sg.estate >= 32) { sg.estate = 32; ev = ((sh >> 2 ^ sh >> 1) & sh >> 3 & 1) ? 31 : 0; }
      else { u32 at = sh >> 2 & 1; if (sh & 2) at ^= sg.estate >> 5 & 1; ev = (sg.estate & 31) ^ (at ? 0 : 31); } }
    for (c = 0; c < 3; c++) {
        u32 v = yr[8 + c], p = (yr[c * 2] | (yr[c * 2 + 1] & 15) << 8) * 4, ton = !(yr[7] >> c & 1), non = !(yr[7] >> (3 + c) & 1); s32 a, t;
        v = v & 16 ? ev : (v & 15) * 2 | (v >> 3 & 1); a = amp[v] * 32;
        if (!a) continue;
        if (!p) p = 4;
        t = sg.left[c];
        for (i = 0; i < SND_BLOCK; i++) {
            s32 o = a;
            if (ton) {
                s32 span = 27, hi = 0;
                while (t <= span) { if (sg.lv[c]) hi += t; span -= t; t = (s32)p; sg.lv[c] ^= 1; }
                t -= span; if (sg.lv[c]) hi += span;
                o = a * hi * 1214 >> 15;
            }
            if (non && !nz[i]) o = 0;
            mixl[i] += o; mixr[i] += o;
        }
        sg.left[c] = t;
    }
}
static void irq_line(void) { z.irq = (y_status & 3) != 0; }
static u32 tm_len(int n) { return n ? 1152 * (256 - yr[0x26]) : 72 * (1024 - (yr[0x24] << 2 | (yr[0x25] & 3))); }
static void timers(void) {
    int n;
    for (n = 0; n < 2; n++) while (tm_on[n] && (s32)(z.cyc - tm_at[n]) >= 0) { if (yr[0x27] >> (2 + n) & 1) y_status |= 1 << n; tm_at[n] += tm_len(n); }
    irq_line();
}
static void y_write(u32 v) {
    u32 a = ya, n;
    if (a < 0x10) { yr[a] = (u8)v; if (a == 13) sg.estate = 0; return; }
    if (a < 0x1c) { yr[a] = (u8)v; if (a == 0x10) { if (v & 0x80) pb_start(); else { eos &= ~0x80; pb.on = 0; } if (v & 1) { pb.on = 0; } } return; }
    if (a == 0x1c) { eosmask = ~v & 0xbf; eos &= ~v; return; }
    if (a >= 0x100 && a < 0x130) {
        yr[a] = (u8)v;
        if (a == 0x100) for (n = 0; n < 6; n++) if (v >> n & 1) { if (v & 0x80) pa[n].on = 0; else pa_key((int)n); }
        return;
    }
    switch (a) {
    case 0x27:
        yr[a] = (u8)v; y_status &= ~(v >> 4 & 3);
        for (n = 0; n < 2; n++) { if (v >> n & 1) { if (!tm_on[n]) { tm_on[n] = 1; tm_at[n] = z.cyc + tm_len((int)n); } } else tm_on[n] = 0; }
        irq_line(); return;
    case 0x28:
        for (n = 0; n < 4; n++) if (fmno[n] == (v & 7) + ((v & 4) ? 0 : 0)) {
            fm_t *f = &fm[n]; if (f->dirty) prepare((int)n);
            key(&f->o[0], v >> 4 & 1); key(&f->o[1], v >> 5 & 1); key(&f->o[2], v >> 6 & 1); key(&f->o[3], v >> 7 & 1);
        }
        return;
    }
    if ((a & 0xf0) == 0xa0) { if ((a & 3) == 3) return; if (a & 4) { yr[0xb8 | (a >> 3 & 1)] = (u8)(v & 63); return; } yr[a] = (u8)v; yr[a | 4] = yr[0xb8 | (a >> 3 & 1)]; }
    else if ((a & 0xf8) == 0xb8) return;
    else yr[a] = (u8)v;
    if ((a & 0xff) >= 0x30) for (n = 0; n < 4; n++) if ((fmno[n] & 3) == (a & 3) && (fmno[n] >= 4) == (a >> 8)) fm[n].dirty = 1;
}

/* ---- portas ---- */
static void nmi_line(void) { int up = lt.pending && lt.gate; if (up && !lt.up) z.nmi = 1; lt.up = (u8)up; }
static void bank(int n, u32 v) {
    static const u8 first[4] = { 30, 28, 24, 16 }, len[4] = { 1, 2, 4, 8 }; u32 i, at = (v * len[n] * 2048) & 0x7ffff;
    for (i = 0; i < len[n]; i++) z.pg[first[n] + i] = rom + ((at + i * 2048) & 0x7ffff) - ((first[n] + i) << 11);
}
static u32 io_in(u32 p) {
    u32 a = p & 255;
    if (a >= 8 && a <= 11) { bank((int)a - 8, p >> 8); return 0; }
    switch (a & 15) {
    case 0: lt.pending = 0; nmi_line(); return lt.cmd;
    case 4: timers(); return y_status;
    case 5: return ya < 14 ? yr[ya] : ya == 0xff;
    case 6: return eos & eosmask;
    }
    return 0;
}
static void io_out(u32 p, u32 v) {
    switch (p & 15) {
    case 0: lt.cmd = 0; break;
    case 4: ya = v; break;
    case 5: if (ya < 0x100) y_write(v); break;
    case 6: ya = v | 0x100; break;
    case 7: if (ya >= 0x100) y_write(v); break;
    case 8: lt.gate = !(p & 16); nmi_line(); break;
    }
}
void snd_command(u8 v) { if (lt.in - lt.out < 64) { lt.q[lt.in & 63] = v; lt.in++; } }
void snd_reset(const u8 *m1) {
    u32 i, k; int n;
    rom = m1; memset(&z, 0, sizeof z); memset(&lt, 0, sizeof lt); memset(yr, 0, sizeof yr); memset(fm, 0, sizeof fm); memset(pa, 0, sizeof pa); memset(&pb, 0, sizeof pb); memset(&sg, 0, sizeof sg);
    for (i = 0; i < 256; i++) { u32 p = i ^ i >> 4; p ^= p >> 2; p ^= p >> 1; sz[i] = (u8)((i & 0x80) | (i ? 0 : 0x40)); szp[i] = (u8)(sz[i] | (p & 1 ? 0 : 4)); }
    for (i = 0; i < 16; i++) z.pg[i] = rom;
    z.pg[31] = (const u8 *)((uintptr_t)z.ram - 0xf800); bank(0, 0x1e); bank(1, 0x0e); bank(2, 0x06); bank(3, 0x02);
    z.sp = 0xffff; z.af.w = 0xffff;
    idle_find();
    for (i = 0; i < 1024; i++) sint[i] = (u16)(sin_table[i & 256 ? ~i & 255 : i & 255] | (i & 512) << 6);
    for (i = 0; i < 49; i++) for (k = 0; k < 16; k++) { static const s8 si[8] = { -1, -1, -1, -1, 2, 5, 7, 9 }; s32 d = (s32)(2 * (k & 7) + 1) * steps_a[i] / 8, q = (s32)i + si[k & 7]; pa_delta[i * 16 + k] = (s16)(k & 8 ? -d : d); pa_next[i * 16 + k] = (u8)(q < 0 ? 0 : q > 48 ? 48 : q); }
    for (n = 0; n < 4; n++) { for (k = 0; k < 4; k++) { fm[n].o[k].env = 0x3ff; fm[n].o[k].st = REL; } prepare(n); }
    for (n = 0; n < 6; n++) yr[0x108 + n] = 0xdf;
    sg.lfsr = 1; eosmask = 0xbf; eos = y_status = 0; egc = 0; tm_on[0] = tm_on[1] = 0;
}
static u32 blk_end;
void snd_z80(void) {                        /* o Z80 em um bloco */
    u32 end = blk_end += SND_BLOCK * CPS;
    /* o jogo manda um comando por quadro. Quando o console atrasa eles se juntam na fila: aqui saem espacados. Depois de 01 e 03
     * o programa do som recomeca e perde o que chegar nesse tempo (o 07, que abre o volume): espera um quadro inteiro (19 blocos) */
    if (lt.wait) lt.wait--;
    else if (!lt.pending && lt.in != lt.out) { lt.cmd = lt.q[lt.out & 63]; lt.out++; lt.pending = 1; lt.wait = lt.cmd == 1 || lt.cmd == 3 ? W03 : W1; nmi_line(); }
    while ((s32)(end - z.cyc) > 0) {
        u32 t = end; int n;
        for (n = 0; n < 2; n++) if (tm_on[n] && (s32)(t - tm_at[n]) > 0) t = tm_at[n];
        if ((s32)(t - z.cyc) > 0) z80_run(t);
        timers();
    }
}
void snd_chip(s16 *l, s16 *r) {
    int i;
    memset(mixl, 0, sizeof mixl); memset(mixr, 0, sizeof mixr);
    for (i = 0; i < 4; i++) fm_make(i);
    egc += SND_BLOCK / 2;
    for (i = 0; i < 6; i++) pa_make(i);
    pb_make(); ssg_make();
    for (i = 0; i < SND_BLOCK; i++) { s32 a = mixl[i], b = mixr[i]; l[i] = (s16)(a > 32767 ? 32767 : a < -32768 ? -32768 : a); r[i] = (s16)(b > 32767 ? 32767 : b < -32768 ? -32768 : b); }
}
void snd_make(s16 *l, s16 *r) { snd_z80(); snd_chip(l, r); }
