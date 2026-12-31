/* SPDX-License-Identifier: GPL-3.0-only */
#include "m68k_int.h"
#include <string.h>
m68k_t cpu __attribute__((aligned(32)));
const u8 *m68k_rd[256]; u8 *m68k_wr[256]; const u8 *m68k_ex[256]; u8 *m68k_prom;
static m68k_fn tab[0x10000];
u32 m68k_idled;
u8 const m68k_pop[256] = {
#define P2(n) n, n + 1, n + 1, n + 2
#define P4(n) P2(n), P2(n + 1), P2(n + 1), P2(n + 2)
#define P6(n) P4(n), P4(n + 1), P4(n + 1), P4(n + 2)
    P6(0), P6(1), P6(1), P6(2)};
void m68k_init(void) {
    unsigned i, k = 0, n;
    for (i = 0; i < m68k_rle_n; i++) for (n = m68k_rle[2 * i + 1]; n; n--) tab[k++] = m68k_handlers[m68k_rle[2 * i]];
    for (i = 0; i < m68k_native_n; i++) tab[m68k_native[i].code] = m68k_native[i].fn;
}
int m68k_patch_native(void) {
    unsigned i; int ok = 0;
    for (i = 0; i < m68k_native_n; i++) {
        u16 *p = (u16 *)(m68k_prom + m68k_native[i].addr);
        if (*p == m68k_native[i].orig) { *p = m68k_native[i].code; ok++; }
    }
    return ok;
}
const u16 *m68k_jump(u32 a) {
    a &= 0xffffff;
    cpu.base = m68k_ex[a >> 16];
    if (!cpu.base || (a & 1)) { m68k_crash("PC", a); cpu.base = m68k_prom; a = 0x200; }
    return (const u16 *)(cpu.base + a);
}
static void push16(u32 v) { cpu.a[7] -= 2; W16(cpu.a[7], v); }
static void push32(u32 v) { cpu.a[7] -= 4; W32(cpu.a[7], v); }
static void swap_sr(u32 v) {
    u8 s = v >> 13 & 1;
    set_ccr(v); cpu.ipl = v >> 8 & 7; cpu.t = v >> 15 & 1;
    if (s != cpu.s) { u32 t = cpu.a[7]; cpu.a[7] = cpu.osp; cpu.osp = t; cpu.s = s; }
}
const u16 *m68k_exception(const u16 *pc, int vec) {
    u32 ret = PCADDR(pc), sr = get_sr();
    swap_sr((sr & 0x5fff) | 0x2000);
    push32(ret); push16(sr);
    return m68k_jump(R32(vec * 4));
}
static const u16 *take_irq(const u16 *pc) {
    if (cpu.irq > cpu.ipl || cpu.irq == 7) {
        int l = cpu.irq;
        cpu.stopped = 0;
        pc = m68k_exception(pc, 24 + l); cpu.ipl = l; CYC(44);
    }
    return pc;
}
const u16 *m68k_set_sr(const u16 *pc, u32 v) { swap_sr(v & 0xa71f); return cpu.irq ? take_irq(pc) : pc; }
const u16 *m68k_illegal(const u16 *pc, u32 op) {
    int v = op >> 12 == 10 ? 10 : op >> 12 == 15 ? 11 : 4;
    CYC(34);
    return m68k_exception(pc - 1, v);
}
/* laco de espera do quadro neste jogo (0023FA: tst.b d16(a5) ; bne de volta): a marca so muda nas interrupcoes,
 * entao gasta de uma vez o tempo que falta ate o proximo evento */
const u16 *m68k_idle(const u16 *pc) {
    u32 v = R8(cpu.a[5] + (s16)pc[0]);
    cpu.c = cpu.v = 0; cpu.n = cpu.z = v << 24;
    if (v) { m68k_idled += cpu.cyc > 0 ? cpu.cyc : 0; if (cpu.cyc > 0) cpu.cyc = 0; return pc - 1; }
    CYC(20);
    return pc + 2;
}
/* conferencia do programa na partida (06E5EE: soma as palavras de a0 ate a1 em d0, 56 ciclos cada): soma o que esta no cartucho,
 * e nao os codigos que marcam os blocos convertidos */
const u16 *m68k_sum(const u16 *pc) {
    while (cpu.cyc > 0) {
        u32 a = cpu.a[0], v, i;
        if (a >= cpu.a[1]) { CYC(18); return pc + 7; }
        v = R16(a);
        if (v >= 0xa000) for (i = 0; i < m68k_native_n; i++) if (m68k_native[i].code == v && m68k_native[i].addr == a) { v = m68k_native[i].orig; break; }
        cpu.d[0] = (cpu.d[0] & 0xffff0000u) | ((cpu.d[0] + v) & 0xffff); cpu.a[0] = a + 2; CYC(56);
    }
    return pc - 1;
}
u32 m68k_abcd(u32 s, u32 d, u32 *x, u32 *c) {
    u32 lo = (s & 15) + (d & 15) + *x, r = s + d + *x;
    if (lo > 9) r += 6;
    *c = *x = r > 0x99;
    if (*c) r += 0x60;
    return r & 255;
}
u32 m68k_sbcd(u32 s, u32 d, u32 *x, u32 *c) {
    s32 lo = (s32)(d & 15) - (s32)(s & 15) - (s32)*x, r = (s32)d - (s32)s - (s32)*x;
    if (lo < 0) r -= 6;
    *c = *x = r < 0;
    if (*c) r -= 0x60;
    return (u32)r & 255;
}
u32 m68k_divu(u32 d, u32 s) {
    u32 q = d / s; cpu.c = 0;
    if (q > 0xffff) { cpu.v = cpu.n = 0x80000000u; cpu.z = 1; return d; }
    cpu.v = 0; cpu.n = cpu.z = q << 16;
    return q | (d - q * s) << 16;
}
u32 m68k_divs(u32 d, u32 s16_) {
    s32 s = (s16)s16_, n = (s32)d, q, r; cpu.c = 0;
    if (s == -1) { if (d == 0x80000000u) goto over; q = -n; r = 0; }
    else { q = n / s; r = n % s; }
    if (q != (s16)q) { over: cpu.v = cpu.n = 0x80000000u; cpu.z = 1; return d; }
    cpu.v = 0; cpu.n = cpu.z = (u32)q << 16;
    return ((u32)q & 0xffff) | (u32)r << 16;
}
void m68k_reset(void) {
    memset(&cpu, 0, sizeof cpu);
    cpu.s = 1; cpu.ipl = 7; cpu.z = 1;
    cpu.a[7] = R32(0); cpu.pc = m68k_jump(R32(4));
}
void m68k_irq(int level) { if (cpu.irq != level) { cpu.irq = (u8)level; if (level > cpu.ipl) cpu.cyc = 0; } }
void m68k_run(s32 cycles) {
    const u16 *pc = cpu.pc;
    cpu.cyc = cycles;
    if (cpu.irq) pc = take_irq(pc);
    if (cpu.stopped) { cpu.cyc = 0; cpu.pc = pc; return; }
#ifdef M68K_PROF
    { static const u16 *lin; extern u32 prof_n[], prof_j[];
      while (cpu.cyc > 0) { u32 a = PCADDR(pc), op = *pc++; const u16 *p0 = pc - 1; if (a < 0x100000) { prof_n[a >> 1]++; if (p0 < lin || p0 > lin + 4) prof_j[a >> 1]++; } pc = tab[op](pc, op); lin = p0; if (pc <= p0 || pc > p0 + 5) lin = (const u16 *)-1 - 8; } }
#else
    while (cpu.cyc > 0) { u32 op = *pc++; pc = tab[op](pc, op); }
#endif
    cpu.pc = pc;
}
u32 m68k_pcaddr(void) { return PCADDR(cpu.pc); }
u16 m68k_getsr(void) { return get_sr(); }
void m68k_setsr(u16 v) { swap_sr(v); }
