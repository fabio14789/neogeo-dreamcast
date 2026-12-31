/* SPDX-License-Identifier: GPL-3.0-only */
/* 68000 do port: interpretador gerado (tools/gen68k.py) mais codigo convertido, que entra por opcodes livres (Fxxx/Axxx)
 * gravados na copia do programa em RAM. A memoria fica em palavras little-endian (byte = endereco ^ 1). */
#ifndef M68K_H
#define M68K_H
#include <stdint.h>
typedef uint8_t u8; typedef uint16_t u16; typedef uint32_t u32; typedef int8_t s8; typedef int16_t s16; typedef int32_t s32;
typedef const u16 *(*m68k_fn)(const u16 *pc, u32 op);
typedef struct {
    union { struct { u32 d[8], a[8]; }; u32 r[16]; };
    u32 n, z, v, c, x;          /* N = bit 31 de n; Z = (z == 0); V = bit 31 de v; C, X = 0/1 */
    volatile s32 cyc;           /* ciclos que faltam ate o proximo evento */
    const u8 *base;             /* ponteiro do host do endereco 0 da regiao do PC */
    const u16 *pc;
    u32 osp; u8 s, t, ipl, stopped, irq;
} m68k_t;
extern m68k_t cpu;
extern const u8 *m68k_rd[256];  /* paginas de 64 KB, ja descontado o endereco; NULL = dispositivo */
extern u8 *m68k_wr[256];
extern const u8 *m68k_ex[256];  /* idem, para executar */
extern u8 *m68k_prom;
void m68k_init(void);
void m68k_reset(void);
void m68k_run(s32 cycles);      /* roda ate gastar (cpu.cyc <= 0) */
void m68k_irq(int level);       /* nivel nas linhas (0 = nenhum) */
int  m68k_patch_native(void);   /* poe as entradas do codigo convertido no programa; devolve quantas */
extern u32 m68k_idled;        /* ciclos pulados na espera */
u32  m68k_pcaddr(void);
u16  m68k_getsr(void);
void m68k_setsr(u16 v);
/* do sistema (neo.c) */
u32 bus_r8(u32 a); u32 bus_r16(u32 a); void bus_w8(u32 a, u32 v); void bus_w16(u32 a, u32 v);
void m68k_crash(const char *why, u32 a);
#endif
