/* SPDX-License-Identifier: GPL-3.0-only */
#include "neo.h"
#include <string.h>
neo_t neo __attribute__((aligned(32)));
u8 neo_ram[0x10000] __attribute__((aligned(32))), neo_backup[0x10000] __attribute__((aligned(32)));
void (*neo_vblank)(void);
void (*neo_sound)(u8 cmd);
static u8 *prom;
static u32 vecs[2][0x40];               /* 0: BIOS, 1: cartucho */
static u32 seg_end, now_base;           /* tempo (ciclos do quadro) em que o trecho atual termina */
static s32 cut;                         /* ciclos tirados de um trecho encurtado */
static u8 irqs;                         /* bit 0 vblank, 1 timer, 2 partida */
static u16 v_addr, v_mod;
static u8 a_speed, a_count, a_off, t_ctrl;
static u32 t_reload; static s32 t_at; static u8 t_on;
static u8 snd_reply, dog;               /* dog: quadros sem o programa avisar o cao de guarda (300001) */
static struct { u8 ram[0x2000]; u16 gb, sr, packed; u32 bank; } pvc;
static struct { u8 clk, stb, shift, mode; uint64_t reg; u32 half; } rtc;

static u32 now(void) { return seg_end - (u32)cut - (u32)cpu.cyc; }      /* ciclos desde o comeco do quadro */
static uint64_t clock_now(void) { return (uint64_t)neo.frame * NEO_FRAME + now(); }
static void irq_update(void) { m68k_irq(irqs & 4 ? 3 : irqs & 2 ? 2 : irqs & 1); }
static void cut_run(void) { if (cpu.cyc > 0) { cut += cpu.cyc; cpu.cyc = 0; } }

/* ---- calendario uPD4990A: so o que a BIOS confere ---- */
static void rtc_write(u32 v) {
    int din = v & 1, clk = v >> 1 & 1, stb = v >> 2 & 1;
    if (clk && !rtc.clk) {
        rtc.shift = (u8)(rtc.shift >> 1 | din << 3);
        if (rtc.mode == 1) rtc.reg = rtc.reg >> 1 | (uint64_t)din << 47;
    }
    if (stb && !rtc.stb) {
        static const u16 hz[4] = {64, 256, 2048, 4096}; static const u8 sec[4] = {1, 10, 30, 60};
        rtc.mode = rtc.shift & 15;
        if (rtc.mode == 3) rtc.reg = 0x261125000000ull | (uint64_t)5 << 32;    /* uma data fixa */
        else if (rtc.mode >= 4 && rtc.mode < 8) rtc.half = 6000000 / hz[rtc.mode - 4];
        else if (rtc.mode >= 8 && rtc.mode < 12) rtc.half = 6000000u * sec[rtc.mode - 8];
    }
    rtc.clk = clk; rtc.stb = stb;
}

#ifndef NEO_BANK0
#define NEO_BANK0 0x100000
#endif
/* ---- mapa ---- */
static void map_bank(void) {
    u32 p, off = NEO_BANK0 + pvc.bank;
    for (p = 0x20; p < 0x30; p++, off += 0x10000) {
        const u8 *h = off + 0x10000 <= NEO_PROM ? prom + off - (p << 16) : 0;
#ifdef NEO_FF2
        h = 0;
#endif
        m68k_ex[p] = h; 
#if defined NEO_PLAIN && !defined NEO_SMA && !defined NEO_MSX
        m68k_rd[p] = h;
#else
        m68k_rd[p] = p == 0x2f ? 0 : h;
#endif
                        /* 2FE000 em diante e o NEO-PVC */
    }
}
static void set_vectors(int cart) { memcpy(prom, vecs[cart], 0x80); }

#ifdef NEO_MSX
/* o chip do Metal Slug X devolve, um bit por leitura, uma tabela que esta no proprio programa (0DEDD2). Regras como no FBNeo e no MAME */
static u32 msx_cmd, msx_n;
static u32 msx_bit(u32 n) { return prom[(0xdedd2 + (n >> 3 & 0xfff)) ^ 1] >> (~n & 7) & 1; }
#endif
#ifdef NEO_FF2
/* o chip do Fatal Fury 2: escrever num endereco escolhe quatro bytes, e cada escrita nos de leitura passa ao seguinte. Regras do FBNeo e do MAME */
static u32 ff2;
static void ff2_write(u32 a, int word) {
    switch (a) {
    case 0x211112: if (word) ff2 = 0xff000000; break;
    case 0x233332: if (word) ff2 = 0x0000ffff; break;
    case 0x244442: if (word) ff2 = 0x00ff0000; break;
    case 0x255552: if (word) ff2 = 0xff00ff00; break;
    case 0x256782: if (word) ff2 = 0xf05a3601; break;
    case 0x242812: if (word) ff2 = 0x81422418; break;
    case 0x255550: case 0x2ffff0: case 0x2ff000: case 0x236000: case 0x236004: case 0x236008: case 0x23600c: ff2 <<= 8; break;
    }
}
static u32 ff2_read(u32 a) {
    u32 r = ff2 >> 24;
    switch (a) {
    case 0x255550: case 0x2ffff0: case 0x200000: case 0x2ff000: case 0x236000: case 0x236008: return r;
    case 0x236004: case 0x23600c: return r >> 4 | (r << 4 & 0xf0);
    }
    return 0;
}
#endif
static void pvc_write(u32 a, u32 v, int hi, int lo) {
#ifdef NEO_FF2
    if (lo) ff2_write(a, hi);
    return;
#endif
    u32 b = pvc.bank;
#ifdef NEO_PLAIN
#ifdef NEO_SMA
    static const u8 bk[] = { 0x00, 0x20, 0x40, 0x60, 0x50, 0x70, 0x5a, 0x7a, 0x5e, 0x7e, 0x80, 0xa0, 0x84, 0xa4, 0x88, 0xa8, 0x93, 0xb3, 0x94, 0xb4, 0x95, 0xb5, 0x96, 0xb6, 0x97, 0xb7, 0x98, 0xb8, 0x99, 0xb9, 0x9a, 0xba, 0x8b, 0xab, 0x8c, 0xac, 0x8d, 0xad, 0x8e, 0xae, 0x8f, 0xaf, 0x90, 0xb0, 0x91, 0xb1, 0x92, 0xb2, 0xba, 0xbb, 0xbc, 0xbd, 0xbe, 0xbf, 0xc0 };       /* de 32 em 32 KB */
    if (a != 0x2fffc0) return;
    a = (v >> 5 & 1) | (v >> 8 & 2) | (v >> 5 & 4) | (v >> 3 & 8) | (v >> 10 & 16) | (v >> 7 & 32);
    b = a < sizeof bk ? (u32)bk[a] << 15 : 0;
    if (b != pvc.bank) { pvc.bank = b; map_bank(); }
    return;
#endif
#ifdef NEO_MSX
    if (a == 0x2fffe0) msx_cmd = 0; else if (a == 0x2fffe2 || a == 0x2fffe4) msx_cmd |= v; else if (a == 0x2fffea) msx_n = 0;
#endif
    if (a < 0x2ffff0) return;
    b = (v & 7) << 20; if (0x100000 + b >= NEO_PROM) b = 0;
    if (b != pvc.bank) { pvc.bank = b; map_bank(); }
    return;
#endif
    if (a < 0x2fe000) return;
    { u8 *at = &pvc.ram[a - 0x2fe000]; if (hi) at[1] = (u8)(v >> 8); if (lo) at[0] = (u8)v; }
    if (a < 0x2fffe0) return;
#define PUT(to, m, x) to = (u16)((to & ~(m)) | ((x) & (m)))
    switch (a) {
    case 0x2fffe0:
        if (hi) { PUT(pvc.gb, 0x0101, (v >> 12 & 1) | (v >> 5 & 0x100)); PUT(pvc.sr, 0x011f, (v >> 7 & 0x1e) | (v >> 14 & 1) | (v >> 7 & 0x100)); }
        if (lo) PUT(pvc.gb, 0x1e1e, (v << 1 & 0x1e) | (v << 5 & 0x1e00));
        break;
    case 0x2fffe8:
        if (hi) PUT(pvc.packed, 0x20f0, (v << 5 & 0x2000) | (v >> 5 & 0xf0));
        if (lo) PUT(pvc.packed, 0x100f, (v << 12 & 0x1000) | (v >> 1 & 0x0f));
        break;
    case 0x2fffea:
        if (hi) PUT(pvc.packed, 0x8000, v << 7);
        if (lo) PUT(pvc.packed, 0x4f00, (v << 14 & 0x4000) | (v << 7 & 0x0f00));
        break;
    case 0x2ffff0: if (hi) b = (b & 0xffff00) | (v >> 8 & 0xfe); break;
    case 0x2ffff2:
        if (hi) b = (b & 0x00ffff) | (v << 8 & 0x7f0000);
        if (lo) b = (b & 0xff00ff) | (v << 8 & 0x00ff00);
        break;
    }
    if (b != pvc.bank) { pvc.bank = b; map_bank(); }
}
static u16 sma_r = 0x2345;                  /* o sorteio do chip SMA: registrador de 16 bits que anda a cada leitura */
static u32 pvc_read(u32 a) {
#ifdef NEO_FF2
    return ff2_read(a);
#endif
#ifdef NEO_MSX
    if (a == 0x2fffe8) return msx_cmd == 1 ? msx_bit(msx_n++) : msx_cmd == 0xfff ? msx_bit(*(u16 *)(neo_ram + 0xf00a) - 1u) : 0;
    { u32 o = 0x100000 + pvc.bank + (a - 0x200000); return o < NEO_PROM ? *(u16 *)(prom + o) : 0xffff; }
#endif
#ifdef NEO_SMA
    if (a == 0x2fffcc || a == 0x2ffff0) { u32 v = sma_r; sma_r = (u16)(v << 1 | ((v >> 2 ^ v >> 3 ^ v >> 5 ^ v >> 6 ^ v >> 7 ^ v >> 11 ^ v >> 12 ^ v >> 15) & 1)); return v; }
    if (a == 0x2fe446) return 0x9a37;       /* a senha que o jogo confere */
    { u32 o = NEO_BANK0 + pvc.bank + (a - 0x200000); return o < NEO_PROM ? *(u16 *)(prom + o) : 0xffff; }
#endif
    if (a < 0x2fe000) { u32 o = NEO_BANK0 + pvc.bank + (a - 0x200000); return o < NEO_PROM ? *(u16 *)(prom + o) : 0xffff; }
    switch (a) {
    case 0x2fffe2: return pvc.gb;
    case 0x2fffe4: return pvc.sr;
    case 0x2fffec: return pvc.packed;
    case 0x2ffff0: return (pvc.bank & 255) << 8 | 0xa0;
    case 0x2ffff2: return pvc.bank >> 8;
    }
    return *(u16 *)&pvc.ram[a - 0x2fe000];
}

/* ---- video, lado do processador ---- */
static u32 vidx(u32 a) { return a & 0x8000 ? 0x8000 | (a & 0x7ff) : a; }
static void timer_load(s32 from) {
    if (t_reload >= 0x40000000u) { t_on = 0; return; }
    t_at = from + (s32)(t_reload + 1) * 2; t_on = 1;
}
/* a interrupcao de linha desloca um sprite no meio do quadro (o chao em perspectiva). A placa monta cada linha com uma de antecedencia:
 * o que se escreve na linha n aparece na n+2 (conferido com o neogecomp: imagem identica) */
static struct { u16 line, x; } ras[256]; static int ras_n; static u16 ras_x0;
static void ras_note(u32 v) {
    int n = v_addr & 0x1ff;
    if (ras_n && n != neo_rspr) return;
    if (!ras_n) { neo_rspr = n; ras_x0 = neo.vram[v_addr]; }
    if (ras_n < 256) { ras[ras_n].line = (u16)(now() / 768); ras[ras_n++].x = (u16)v; }
}
/* o Samurai Shodown III faz isso com a altura de um grupo de sprites: o chao desce uma linha a cada tantas, para parecer deitado.
 * O Metal Slug 2 faz com 21 ou 22 colunas vizinhas, soltas, todas com o mesmo valor: a ondulacao de calor do deserto */
typedef struct { u16 line, c; } rasy_t;
/* Pode haver mais de um grupo no mesmo quadro (o Super Sidekicks 3 esconde dois, em linhas diferentes) */
static struct { int n, p; u16 c0; rasy_t e[264]; } rasy[NEO_YG]; static int rasy_n;
static void rasy_note(u32 v) {
    int n = v_addr & 0x1ff, g;
    for (g = 0; g < rasy_n; g++) {
        if (n == rasy[g].p + 1 && v == rasy[g].e[rasy[g].n - 1].c) { rasy[g].p = n; if (n > neo_yhi[g]) neo_yhi[g] = n; return; }   /* a coluna seguinte da mesma linha */
        if (n >= neo_ylo[g] && n <= neo_yhi[g]) break;
    }
    if (g == rasy_n) { if (g == NEO_YG) return; rasy_n++; neo_ylo[g] = neo_yhi[g] = n; rasy[g].n = 0; rasy[g].c0 = neo.vram[v_addr]; }
    rasy[g].p = n;
    if (rasy[g].n < 264) { rasy_t *e = &rasy[g].e[rasy[g].n++]; e->line = (u16)(now() / 768); e->c = (u16)v; }
}
static void rasy_done(void) {
    int y, i, g;
    for (g = 0; g < rasy_n; g++) { u16 c = rasy[g].c0; for (i = y = 0; y < 240; y++) { while (i < rasy[g].n && rasy[g].e[i].line + 2 <= y) c = rasy[g].e[i++].c; neo_ry[g][y] = c; } }
    neo_yn = rasy_n; rasy_n = 0;
}
static void ras_done(void) {
    int y, i = 0; s32 x = ras_x0 >> 7, last;
    if (!ras_n) { neo_rspr = 0; return; }
    last = neo.vram[0x8400 + neo_rspr] >> 7;
    for (y = 0; y < 240; y++) { while (i < ras_n && ras[i].line + 2 <= y) x = ras[i++].x >> 7; neo_rx[y] = (s16)(x - last); }
    ras_n = 0;
}
#ifdef NEO_FAIXAS
static int fx_n;
static void faixa_note(u32 v) {
    u32 a = vidx(v_addr);
    if (a < 0x8000 || a >= 0x8600 || fx_n >= 2048) return;
    neo_ev[fx_n].a = (u16)(a - 0x8000); neo_ev[fx_n].v = (u16)v; neo_ev[fx_n].old = neo.vram[a]; neo_ev[fx_n++].line = (u16)(now() / 768);
}
#endif
static void lspc_write(u32 a, u32 v) {
    switch (a & 14) {
    case 0: v_addr = (u16)v; break;
    case 2:
#ifdef NEO_FAIXAS
        if (cpu.ipl == 2 && now() < NEO_VBL) faixa_note(v);
#else
        if (cpu.ipl == 2 && (v_addr & 0xfe00) == 0x8400 && now() < NEO_VBL) ras_note(v); else if (cpu.ipl == 2 && (v_addr & 0xfe00) == 0x8200 && now() < NEO_VBL) rasy_note(v);
#endif
        neo.vram[vidx(v_addr)] = (u16)v; v_addr = (u16)((v_addr & 0x8000) | ((v_addr + v_mod) & 0x7fff)); break;
    case 4: v_mod = (u16)v; break;
    case 6: a_speed = (u8)(v >> 8); a_off = v >> 3 & 1; t_ctrl = v & 0xf0; break;
    case 8: t_reload = (t_reload & 0xffff) | v << 16; break;
    case 10: t_reload = (t_reload & 0xffff0000u) | v; if (t_ctrl & 0x20) { timer_load((s32)now()); cut_run(); } break;
    case 12: if (v & 1) irqs &= ~4; if (v & 2) irqs &= ~2; if (v & 4) irqs &= ~1; irq_update(); break;
    }
}
static u32 lspc_read(u32 a) {
    switch (a & 6) {
    case 0: case 2: return neo.vram[vidx(v_addr)];
    case 4: return v_mod;
    default: { u32 l = now() / 768; l = l < 0x100 ? l + 0x100 : l - 8; return (l << 7 | (neo.anim & 7)) & 0xffff; }
    }
}

/* ---- dispositivos ---- */
static u32 io_r8(u32 a) {
    switch (a >> 16 & 0xfe) {
    case 0x30: if (a & 1) return a & 0x80 ? 0xc0 : 0xff; return ~neo.in[0] & 255;
    case 0x32:
        if (!(a & 1)) return snd_reply;
        if (neo_aes) return 0;
        { u32 v = 0x3f; uint64_t t = clock_now();
          if (neo.sys & NEO_COIN1) v &= ~1u; if (neo.sys & NEO_COIN2) v &= ~2u;
          if (t / rtc.half & 1) v |= 0x40;
          if (rtc.mode == 1 ? rtc.reg & 1 : t / 6000000 & 1) v |= 0x80;
          return v; }
    case 0x34: return a & 1 ? 0xff : ~neo.in[1] & 255;
    case 0x38: if (a & 1) return 0xff; { u32 v = 0xff; if (neo.sys & NEO_START1) v &= ~1u; if (neo.sys & NEO_START2) v &= ~4u; if (neo_aes) { v &= 0x7f; if (neo.sys & NEO_COIN1) v &= ~2u; if (neo.sys & NEO_COIN2) v &= ~8u; } return v; }
    }
    return 0xff;
}
static void latch(u32 a) {
    int on = a >> 4 & 1; u32 p;
    switch (a >> 1 & 7) {
    case 0: neo.shadow = on; break;
    case 1: set_vectors(on); break;
    case 5: if (!neo_aes) neo.boardfix = !on; break;
    case 6: if (!neo_aes) for (p = 0xd0; p < 0xe0; p++) m68k_wr[p] = on ? neo_backup - (p << 16) : 0; break;
    case 7: neo.palbank = on; break;
    }
}
u32 bus_r16(u32 a) {
    u32 p = a >> 16;
    if ((p & 0xfe) == 0x3c) return lspc_read(a);
    if (p >= 0x40 && p < 0x80) return neo.pal[neo.palbank][a >> 1 & 0xfff];
    if (p >= 0x20 && p < 0x30) return pvc_read(a);
    if (p >= 0x30 && p < 0x40) return io_r8(a) << 8 | io_r8(a | 1);
    return 0xffff;
}
u32 bus_r8(u32 a) {
    u32 p = a >> 16;
    if (p >= 0x30 && p < 0x40 && (p & 0xfe) != 0x3c) return io_r8(a);
    { u32 v = bus_r16(a & ~1u); return a & 1 ? v & 255 : v >> 8; }
}
void bus_w16(u32 a, u32 v) {
    u32 p = a >> 16;
    if ((p & 0xfe) == 0x3c) { lspc_write(a, v); return; }
    if (p >= 0x40 && p < 0x80) { neo.pal[neo.palbank][a >> 1 & 0xfff] = (u16)v; return; }
    if (p >= 0x20 && p < 0x30) { pvc_write(a, v, 1, 1); return; }
    bus_w8(a, v >> 8); if ((p & 0xfe) != 0x32) bus_w8(a | 1, v & 255);
}
void bus_w8(u32 a, u32 v) {
    u32 p = a >> 16;
    switch (p & 0xfe) {
    case 0x30: if (a & 1) dog = 0; return;
    case 0x32:
        /* o Z80 roda no tempo do som, nao no do 68000: a resposta que a BIOS e o jogo esperam e dada aqui (1 = pronto) */
        if (!(a & 1)) { if (v == 1) snd_reply = 1; else if (v == 3) snd_reply = 0; if (neo_sound) neo_sound((u8)v); }
        return;
    case 0x38: if ((a & 0xff) == 0x51) rtc_write(v); return;
    case 0x3a: if (a & 1) latch(a); return;
    case 0x3c: lspc_write(a & ~1u, v * 0x101); return;
    }
    if (p >= 0x40 && p < 0x80) { u16 *q = &neo.pal[neo.palbank][a >> 1 & 0xfff]; *q = (u16)(a & 1 ? (*q & 0xff00) | v : (*q & 0xff) | v << 8); return; }
    if (p >= 0x20 && p < 0x30) pvc_write(a & ~1u, v * 0x101, !(a & 1), a & 1);
}

int neo_aes;                                /* 1: console AES (sem ficha, relogio nem memoria com bateria; letras sempre do cartucho) */
int neo_init(u8 *p, u8 *bios) {
    u32 i; int n;
    prom = m68k_prom = p; dog = 0;
#ifdef NEO_SMA
    sma_r = 0x2345;
#endif
    memset(&neo, 0, sizeof neo); memset(&pvc, 0, sizeof pvc);
    for (i = 0; i < sizeof pvc.ram; i++) pvc.ram[i] = (u8)(i >> 1);
    memcpy(vecs[1], p, 0x80); memcpy(vecs[0], bios, 0x80);
    memset(m68k_rd, 0, sizeof m68k_rd); memset(m68k_wr, 0, sizeof m68k_wr); memset(m68k_ex, 0, sizeof m68k_ex);
    for (i = 0; i < 0x10; i++) m68k_rd[i] = m68k_ex[i] = p;
    for (i = 0x10; i < 0x20; i++) { m68k_wr[i] = neo_ram - (i << 16); m68k_rd[i] = m68k_ex[i] = m68k_wr[i]; }
    for (i = 0xc0; i < 0xd0; i++) m68k_rd[i] = m68k_ex[i] = bios - ((i & ~1u) << 16);
    if (!neo_aes) for (i = 0xd0; i < 0xe0; i++) m68k_rd[i] = neo_backup - (i << 16);
    map_bank();
    m68k_init(); n = m68k_patch_native();
    neo.boardfix = !neo_aes; v_mod = 1; rtc.half = 6000000 / 64; t_reload = 0xffffffffu; irqs = 4;
    set_vectors(0);
    m68k_reset();
    irq_update();
    return n;
}

/* o cao de guarda da placa: 8 quadros sem aviso reiniciam a maquina, com a memoria como estava. O KOF 95 (revisao kof95h) conta com isto
 * no MVS: na primeira partida ele para de avisar de proposito e, se ninguem o reinicia, acha que a placa e pirata */
static void dog_reset(void) {
    u32 p;
    dog = 0; neo.shadow = neo.palbank = 0; neo.boardfix = !neo_aes;
    for (p = 0xd0; p < 0xe0; p++) m68k_wr[p] = 0;
    pvc.bank = 0; map_bank(); set_vectors(0);
    v_mod = 0; t_ctrl = 0; t_on = 0; t_reload = 0xffffffffu; a_speed = a_off = 0; irqs = 4; ras_n = rasy_n = 0;
#ifdef NEO_FAIXAS
    fx_n = neo_evn = 0;
#endif
    m68k_reset(); irq_update();
}
/* um quadro, de imagem pronta a imagem pronta: os jogos leem o controle na interrupcao da varredura, logo depois do ponto em que a imagem e
 * guardada. Parando ali, o que e apertado antes da chamada ja vale para a imagem que ela entrega (indo de linha 0 a linha 0, so na seguinte) */
void neo_frame(void) {
    static int meio; static s32 t_meio; s32 t; int vbl;
    if (meio) { t = t_meio; vbl = 1; meio = 0; goto varredura; }
  outro:
    t = (s32)now_base; vbl = 0;
    while (t < NEO_FRAME) {
        s32 e = vbl ? NEO_FRAME : NEO_VBL;
        if (t_on && t_at < e) e = t_at;
        if (e > t) { cut = 0; seg_end = (u32)e; m68k_run(e - t); t = (s32)now(); }
        seg_end = (u32)t; cut = 0; cpu.cyc = 0;
        if (t_on && t >= t_at) {
            s32 at = t_at; t_on = 0;
            if (t_ctrl & 0x10) irqs |= 2;
            if (t_ctrl & 0x80) { timer_load(at); if (t_on && t_at <= t) t_at = t + 2; }
        }
        if (!vbl && t >= NEO_VBL) {
            vbl = 1;
            ras_done(); rasy_done();
#ifdef NEO_FAIXAS
            neo_evn = fx_n; fx_n = 0;
#endif
            if (neo_vblank) neo_vblank();
            meio = 1; t_meio = t; return;
          varredura:
            irqs |= 1;
            if (!a_off) { if (!a_count) { a_count = a_speed; neo.anim++; } else a_count--; }
            if (t_ctrl & 0x40) timer_load(NEO_VBL);
        }
        irq_update();
    }
    if (t_on) t_at -= NEO_FRAME;
    now_base = (u32)(t - NEO_FRAME);
    if (!neo_aes && ++dog >= 8) dog_reset();
    neo.frame++;
    goto outro;
}
