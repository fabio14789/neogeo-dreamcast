/* SPDX-License-Identifier: GPL-3.0-only */
/* Som da placa: Z80 com o programa M1 e o YM2610, no que o SVC Chaos usa. O comportamento segue o ymfm (BSD, Aaron Giles) e o neogecomp. */
#ifndef SOUND_H
#define SOUND_H
#include "m68k.h"
#define SND_RATE 37037                  /* 8 MHz / 216: um passo do ADPCM-A a cada 2 amostras */
#define SND_BLOCK 32
void snd_reset(const u8 *m1);           /* 512 KB */
void snd_command(u8 v);                 /* do 68000 */
void snd_make(s16 *l, s16 *r);          /* faz SND_BLOCK amostras */
/* amostras: blocos de 8 KB. devolve o bloco ou 0 se ainda nao chegou (e pede) */
#define SND_PAGE 13
const u8 *snd_page(u32 page);
extern u32 snd_waits;                   /* vezes em que uma voz esperou o disco */
#endif
