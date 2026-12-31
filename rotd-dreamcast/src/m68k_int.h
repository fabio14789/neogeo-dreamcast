/* SPDX-License-Identifier: GPL-3.0-only */
#ifndef M68K_INT_H
#define M68K_INT_H
#include "m68k.h"
#include <stddef.h>
#define CYC(n) (cpu.cyc -= (n))
#define PCADDR(p) ((u32)((const u8 *)(p) - cpu.base))
#define SLOW(x) __builtin_expect(!(x), 0)
typedef struct { u32 addr; u16 orig, code; m68k_fn fn; } m68k_native_t;
extern const m68k_native_t m68k_native[]; extern const unsigned m68k_native_n;
extern const m68k_fn m68k_handlers[]; extern const u16 m68k_rle[]; extern const unsigned m68k_rle_n;
extern const u8 m68k_pop[256];
#define POP16(v) (m68k_pop[(v) & 255] + m68k_pop[(v) >> 8 & 255])
#ifdef M68K_CHECK      /* host/check.c: confere cada bloco convertido com o interpretador */
void chk_note(u16 *w); extern int chk_io;
#define NOTE(p) chk_note((u16 *)((uintptr_t)(p) & ~(uintptr_t)1))
#else
#define NOTE(p)
#endif
static inline u32 R8(u32 a) { const u8 *p = m68k_rd[a >> 16 & 255]; if (SLOW(p)) return bus_r8(a & 0xffffff); return p[(a & 0xffffff) ^ 1]; }
static inline u32 R16(u32 a) { const u8 *p = m68k_rd[a >> 16 & 255]; if (SLOW(p)) return bus_r16(a & 0xfffffe); return *(const u16 *)(p + (a & 0xfffffe)); }
static inline u32 R32(u32 a) {
    const u8 *p = m68k_rd[a >> 16 & 255];
    if (SLOW(p) || (a & 0xfffe) == 0xfffe) { u32 h = R16(a); return h << 16 | R16(a + 2); }
    { const u16 *q = (const u16 *)(p + (a & 0xfffffe)); return (u32)q[0] << 16 | q[1]; }
}
static inline void W8(u32 a, u32 v) { u8 *p = m68k_wr[a >> 16 & 255]; if (SLOW(p)) { bus_w8(a & 0xffffff, v & 255); return; } NOTE(&p[a & 0xffffff]); p[(a & 0xffffff) ^ 1] = (u8)v; }
static inline void W16(u32 a, u32 v) { u8 *p = m68k_wr[a >> 16 & 255]; if (SLOW(p)) { bus_w16(a & 0xfffffe, v & 0xffff); return; } NOTE(p + (a & 0xfffffe)); *(u16 *)(p + (a & 0xfffffe)) = (u16)v; }
static inline void W32(u32 a, u32 v) {
    u8 *p = m68k_wr[a >> 16 & 255];
    if (SLOW(p) || (a & 0xfffe) == 0xfffe) { W16(a, v >> 16); W16(a + 2, v); return; }
    { u16 *q = (u16 *)(p + (a & 0xfffffe)); NOTE(q); NOTE(q + 1); q[0] = (u16)(v >> 16); q[1] = (u16)v; }
}
static inline u16 get_sr(void) {
    return (u16)(cpu.c | (cpu.v >> 31) << 1 | (cpu.z ? 0 : 4) | (cpu.n >> 31) << 3 | cpu.x << 4 | cpu.ipl << 8 | cpu.s << 13 | cpu.t << 15);
}
static inline void set_ccr(u32 v) { cpu.c = v & 1; cpu.v = v << 30 & 0x80000000u; cpu.z = !(v & 4); cpu.n = v << 28 & 0x80000000u; cpu.x = v >> 4 & 1; }
const u16 *m68k_jump(u32 a);
const u16 *m68k_set_sr(const u16 *pc, u32 v);
const u16 *m68k_exception(const u16 *pc, int vec);
const u16 *m68k_illegal(const u16 *pc, u32 op);
const u16 *m68k_idle(const u16 *pc);
const u16 *m68k_sum(const u16 *pc);
u32 m68k_abcd(u32 s, u32 d, u32 *x, u32 *c); u32 m68k_sbcd(u32 s, u32 d, u32 *x, u32 *c);
u32 m68k_divu(u32 d, u32 s); u32 m68k_divs(u32 d, u32 s);
/* deslocamentos: r = resultado (sem lixo acima do tamanho), v = valor, n = contagem, b = bits */
#define SHM(b) (0xffffffffu >> (32 - (b)))
#define SNZ(r, b) fn = fz = (u32)(r) << (32 - (b))
#define LSL(r, v, n, b) { u32 q = (n); if (!q) { r = v; fc = 0; } else if (q < (b)) { r = (v) << q & SHM(b); fc = fx = (v) >> ((b) - q) & 1; } else { r = 0; fc = fx = q == (b) ? (v) & 1 : 0; } fv = 0; SNZ(r, b); }
#define LSR(r, v, n, b) { u32 q = (n); if (!q) { r = v; fc = 0; } else if (q < (b)) { r = (v) >> q; fc = fx = (v) >> (q - 1) & 1; } else { r = 0; fc = fx = q == (b) ? (v) >> ((b) - 1) & 1 : 0; } fv = 0; SNZ(r, b); }
#define ASL(r, v, n, b) { u32 q = (n); if (!q) { r = v; fc = fv = 0; } else if (q < (b)) { u32 m = SHM(b) << ((b) - 1 - q) & SHM(b), y = (v) & m; r = (v) << q & SHM(b); fc = fx = (v) >> ((b) - q) & 1; fv = y && y != m ? 0x80000000u : 0; } else { r = 0; fc = fx = q == (b) ? (v) & 1 : 0; fv = (v) ? 0x80000000u : 0; } SNZ(r, b); }
#define ASR(r, v, n, b) { u32 q = (n); s32 w = (s32)((v) << (32 - (b))) >> (32 - (b)); if (!q) { r = v; fc = 0; } else if (q < (b)) { r = (u32)(w >> q) & SHM(b); fc = fx = (u32)(w >> (q - 1)) & 1; } else { r = w < 0 ? SHM(b) : 0; fc = fx = w < 0; } fv = 0; SNZ(r, b); }
#define ROL(r, v, n, b) { u32 q = (n), k = q & ((b) - 1); r = k ? ((v) << k | (v) >> ((b) - k)) & SHM(b) : (v); fc = q ? r & 1 : 0; fv = 0; SNZ(r, b); }
#define ROR(r, v, n, b) { u32 q = (n), k = q & ((b) - 1); r = k ? ((v) >> k | (v) << ((b) - k)) & SHM(b) : (v); fc = q ? r >> ((b) - 1) & 1 : 0; fv = 0; SNZ(r, b); }
#define ROXL(r, v, n, b) { u32 q = (n) % ((b) + 1); r = v; while (q--) { u32 o = r >> ((b) - 1) & 1; r = (r << 1 & SHM(b)) | fx; fx = o; } fc = fx; fv = 0; SNZ(r, b); }
#define ROXR(r, v, n, b) { u32 q = (n) % ((b) + 1); r = v; while (q--) { u32 o = r & 1; r = r >> 1 | fx << ((b) - 1); fx = o; } fc = fx; fv = 0; SNZ(r, b); }
#endif
