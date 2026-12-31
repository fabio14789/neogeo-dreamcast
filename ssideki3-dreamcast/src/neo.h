/* SPDX-License-Identifier: GPL-3.0-only */
/* A placa Neo Geo do port, no que o SVC Chaos usa. O comportamento segue o neogecomp (GPL-3.0, Tommy McLeroy) e o
 * neogeorecomp (MIT, sp00nznet), que documentam a placa. */
#ifndef NEO_H
#define NEO_H
#include "m68k.h"
#define NEO_PROM 0x200000u
#define NEO_PLAIN 1               /* cartucho comum: banco de 1 MB escolhido em 2FFFF0 */
#define NEO_TMASK 0x1ffffu         /* ladrilhos: 16 MB */
#define NEO_FAIXAS 1              /* a interrupcao de linha muda zoom, lugar e altura de muitos sprites: guarda tudo o que ela escreve */
#define NEO_FRAME (264 * 768)
#define NEO_VBL (240 * 768)
enum { NEO_UP = 1, NEO_DOWN = 2, NEO_LEFT = 4, NEO_RIGHT = 8, NEO_A = 16, NEO_B = 32, NEO_C = 64, NEO_D = 128 };
enum { NEO_START1 = 1, NEO_START2 = 2, NEO_COIN1 = 4, NEO_COIN2 = 8 };
typedef struct {
    u16 vram[0x8800];
    u16 pal[2][0x1000];
    u8 palbank, shadow, boardfix, anim;
    u8 in[2], sys;              /* controles, 1 = apertado */
    u32 frame;
} neo_t;
extern neo_t neo;
extern u8 neo_ram[0x10000], neo_backup[0x10000];
extern int neo_aes;                         /* antes de neo_init: 0 fliperama (MVS), 1 console (AES) */
int  neo_init(u8 *prom, u8 *bios);      /* palavras little-endian; devolve quantos blocos convertidos entraram */
void neo_frame(void);                   /* um quadro da placa; no fim, vram e paleta sao as do quadro */
extern void (*neo_vblank)(void);        /* chamado quando a imagem do quadro termina (linha 240) */
extern void (*neo_sound)(u8 cmd);       /* comando do 68000 para o som */
/* um ladrilho 16x16 na tela, ja na ordem do fundo para a frente */
typedef struct { s16 x, y; u8 w, h, flip, pal; u32 tile; u8 top, full; } neo_tile_t;    /* flip: 1 horizontal, 2 vertical; mostra as linhas top a top+h das full do ladrilho; full 255 repete a ultima linha dele, 254 a primeira */
#ifdef NEO_FAIXAS
typedef struct { u16 a, v, old, line; } neo_ev_t; extern neo_ev_t neo_ev[2048]; extern int neo_evn;     /* escritas em 8000-85FF durante a imagem, em ordem */
#endif
#define NEO_YG 8
extern int neo_yn, neo_ylo[NEO_YG], neo_yhi[NEO_YG]; extern u16 neo_ry[NEO_YG][240];      /* o mesmo para a altura: grupo de sprites que o jogo sobe ou desce no meio do quadro, e o controle (8200+n) em cada linha */
extern int neo_rspr; extern s16 neo_rx[240];    /* sprite que o jogo desloca no meio do quadro (0: nenhum) e a posicao dele em cada linha */
#define NEO_MAXTILES 4096
int neo_sprites(neo_tile_t *out, int max, const u16 *vram, int anim);
u32 neo_fix_code(const u16 *vram, int col, int row, int board, int *pal);
#endif
