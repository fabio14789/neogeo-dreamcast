/* SPDX-License-Identifier: GPL-3.0-only */
/* corpo das instrucoes do Z80 sem prefixo; incluido com HL, com IX e com IY. Usa HLW, HH, LL e EA() */
#define SRC(M, b) case b: M(B) case b + 1: M(C) case b + 2: M(D) case b + 3: M(E) case b + 4: M(HH) case b + 5: M(LL) case b + 6: { u32 m = RD(EA()); M(m) } case b + 7: M(A)
#define SRCR(d, b, D6) case b: d = B; break; case b + 1: d = C; break; case b + 2: d = D; break; case b + 3: d = E; break; case b + 4: d = HH; break; case b + 5: d = LL; break; case b + 6: D6 = (u8)RD(EA()); break; case b + 7: d = A; break;
switch (op) {
    SRCR(B, 0x40, B) SRCR(C, 0x48, C) SRCR(D, 0x50, D) SRCR(E, 0x58, E) SRCR(HH, 0x60, H) SRCR(LL, 0x68, L) SRCR(A, 0x78, A)
#define WM(v) { u32 a = EA(); WR(a, v); } break;
    case 0x70: WM(B) case 0x71: WM(C) case 0x72: WM(D) case 0x73: WM(E) case 0x74: WM(H) case 0x75: WM(L) case 0x77: WM(A)
    case 0x76: z.halt = 1; break;
#define M_(v) add8(v, 0); break;
    SRC(M_, 0x80)
#undef M_
#define M_(v) add8(v, F & 1); break;
    SRC(M_, 0x88)
#undef M_
#define M_(v) A = (u8)sub8(v, 0); break;
    SRC(M_, 0x90)
#undef M_
#define M_(v) A = (u8)sub8(v, F & 1); break;
    SRC(M_, 0x98)
#undef M_
#define M_(v) A &= v; F = szp[A] | 0x10; break;
    SRC(M_, 0xa0)
#undef M_
#define M_(v) A ^= v; F = szp[A]; break;
    SRC(M_, 0xa8)
#undef M_
#define M_(v) A |= v; F = szp[A]; break;
    SRC(M_, 0xb0)
#undef M_
#define M_(v) sub8(v, 0); break;
    SRC(M_, 0xb8)
#undef M_
    case 0x00: break;
    case 0x01: BC = FETCH16(); break; case 0x11: DE = FETCH16(); break; case 0x21: HLW = FETCH16(); break; case 0x31: z.sp = FETCH16(); break;
    case 0x02: WR(BC, A); break; case 0x12: WR(DE, A); break; case 0x0a: A = (u8)RD(BC); break; case 0x1a: A = (u8)RD(DE); break;
    case 0x22: { u32 a = FETCH16(); WR(a, LL); WR(a + 1 & 0xffff, HH); } break;
    case 0x2a: { u32 a = FETCH16(); LL = (u8)RD(a); HH = (u8)RD(a + 1 & 0xffff); } break;
    case 0x32: { u32 a = FETCH16(); WR(a, A); } break; case 0x3a: { u32 a = FETCH16(); A = (u8)RD(a); } break;
    case 0x03: BC++; break; case 0x13: DE++; break; case 0x23: HLW++; break; case 0x33: z.sp++; break;
    case 0x0b: BC--; break; case 0x1b: DE--; break; case 0x2b: HLW--; break; case 0x3b: z.sp--; break;
    case 0x04: B = inc8(B); break; case 0x0c: C = inc8(C); break; case 0x14: D = inc8(D); break; case 0x1c: E = inc8(E); break; case 0x24: HH = inc8(HH); break; case 0x2c: LL = inc8(LL); break; case 0x3c: A = inc8(A); break;
    case 0x34: { u32 a = EA(); WR(a, inc8(RD(a))); } break;
    case 0x05: B = dec8(B); break; case 0x0d: C = dec8(C); break; case 0x15: D = dec8(D); break; case 0x1d: E = dec8(E); break; case 0x25: HH = dec8(HH); break; case 0x2d: LL = dec8(LL); break; case 0x3d: A = dec8(A); break;
    case 0x35: { u32 a = EA(); WR(a, dec8(RD(a))); } break;
    case 0x06: B = FETCH(); break; case 0x0e: C = FETCH(); break; case 0x16: D = FETCH(); break; case 0x1e: E = FETCH(); break; case 0x26: HH = FETCH(); break; case 0x2e: LL = FETCH(); break; case 0x3e: A = FETCH(); break;
    case 0x36: { u32 a = EA(), v = FETCH(); WR(a, v); } break;
    case 0x07: A = (u8)(A << 1 | A >> 7); F = (F & 0xc4) | (A & 1); break;
    case 0x0f: F = (F & 0xc4) | (A & 1); A = (u8)(A >> 1 | A << 7); break;
    case 0x17: { u32 c = A >> 7; A = (u8)(A << 1 | (F & 1)); F = (F & 0xc4) | c; } break;
    case 0x1f: { u32 c = A & 1; A = (u8)(A >> 1 | F << 7); F = (F & 0xc4) | c; } break;
    case 0x08: { u16 t = z.af.w; z.af.w = z.af2; z.af2 = t; } break;
    case 0x09: HLW = add16(HLW, BC); break; case 0x19: HLW = add16(HLW, DE); break; case 0x29: HLW = add16(HLW, HLW); break; case 0x39: HLW = add16(HLW, z.sp); break;
    case 0x10: { s32 d = (s8)FETCH(); if (--B) { pc = pc + d & 0xffff; cyc += 5; } } break;
    case 0x18: { s32 d = (s8)FETCH(); pc = pc + d & 0xffff; } break;
#define JR(c) { s32 d = (s8)FETCH(); if (c) { pc = pc + d & 0xffff; cyc += 5; } } break;
    case 0x20: JR(!(F & 0x40)) case 0x28: { s32 d = (s8)FETCH(); if (F & 0x40) { pc = pc + d & 0xffff; cyc += 5; if (pc == idle1 || pc == idle2 || pc == idle4) cyc = idle(pc, cyc, until); } } break; case 0x30: JR(!(F & 1)) case 0x38: JR(F & 1)
    case 0x27: daa(); break;
    case 0x2f: A = ~A; F |= 0x12; break; case 0x37: F = (F & 0xc4) | 1; break; case 0x3f: F = ((F & 0xc4) | (F & 1) << 4 | (F & 1)) ^ 1; break;
#define RET(c) if (c) { pc = POP(); cyc += 6; } break;
    case 0xc0: RET(!(F & 0x40)) case 0xc8: RET(F & 0x40) case 0xd0: RET(!(F & 1)) case 0xd8: RET(F & 1) case 0xe0: RET(!(F & 4)) case 0xe8: RET(F & 4) case 0xf0: RET(!(F & 0x80)) case 0xf8: RET(F & 0x80)
    case 0xc9: pc = POP(); break;
#define JP(c) { u32 a = FETCH16(); if (c) pc = a; } break;
    case 0xc3: JP(1) case 0xc2: JP(!(F & 0x40)) case 0xca: { u32 a = FETCH16(); if (F & 0x40) { pc = a; if (a == idle3 && !*(z.pg[31] + z.hl.w) && (s32)(until - cyc) >= 21) cyc += (until - cyc) / 21 * 21; } } break; case 0xd2: JP(!(F & 1)) case 0xda: JP(F & 1) case 0xe2: JP(!(F & 4)) case 0xea: JP(F & 4) case 0xf2: JP(!(F & 0x80)) case 0xfa: JP(F & 0x80)
#define CALL(c) { u32 a = FETCH16(); if (c) { PUSH(pc); pc = a; cyc += 7; } } break;
    case 0xcd: { u32 a = FETCH16(); PUSH(pc); pc = a; } break;
    case 0xc4: CALL(!(F & 0x40)) case 0xcc: CALL(F & 0x40) case 0xd4: CALL(!(F & 1)) case 0xdc: CALL(F & 1) case 0xe4: CALL(!(F & 4)) case 0xec: CALL(F & 4) case 0xf4: CALL(!(F & 0x80)) case 0xfc: CALL(F & 0x80)
    case 0xc1: BC = POP(); break; case 0xd1: DE = POP(); break; case 0xe1: HLW = POP(); break; case 0xf1: z.af.w = POP(); break;
    case 0xc5: PUSH(BC); break; case 0xd5: PUSH(DE); break; case 0xe5: PUSH(HLW); break; case 0xf5: PUSH(z.af.w); break;
    case 0xc6: add8(FETCH(), 0); break; case 0xce: add8(FETCH(), F & 1); break; case 0xd6: A = (u8)sub8(FETCH(), 0); break; case 0xde: A = (u8)sub8(FETCH(), F & 1); break;
    case 0xe6: A &= FETCH(); F = szp[A] | 0x10; break; case 0xee: A ^= FETCH(); F = szp[A]; break; case 0xf6: A |= FETCH(); F = szp[A]; break; case 0xfe: sub8(FETCH(), 0); break;
    case 0xc7: case 0xcf: case 0xd7: case 0xdf: case 0xe7: case 0xef: case 0xf7: case 0xff: PUSH(pc); pc = op & 0x38; break;
    case 0xd9: { u16 t = BC; BC = z.bc2; z.bc2 = t; t = DE; DE = z.de2; z.de2 = t; t = z.hl.w; z.hl.w = z.hl2; z.hl2 = t; } break;
    case 0xeb: { u16 t = DE; DE = z.hl.w; z.hl.w = t; } break;
    case 0xe3: { u32 v = RD(z.sp) | RD(z.sp + 1 & 0xffff) << 8; WR(z.sp, LL); WR(z.sp + 1 & 0xffff, HH); HLW = (u16)v; } break;
    case 0xe9: pc = HLW; break; case 0xf9: z.sp = HLW; break;
    case 0xf3: z.iff = 0; break; case 0xfb: z.iff = 3; z.ei = 1; break;
    case 0xd3: { u32 p = FETCH(); z.cyc = cyc; io_out(p, A); goto io; }
    case 0xdb: { u32 p = FETCH(); z.cyc = cyc; A = (u8)io_in(p | A << 8); goto io; }
    default: break;
}
#undef SRC
#undef SRCR
#undef WM
#undef JR
#undef RET
#undef JP
#undef CALL
