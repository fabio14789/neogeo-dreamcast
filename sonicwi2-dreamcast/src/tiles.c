/* SPDX-License-Identifier: GPL-3.0-only */
/* Da memoria de video da placa para uma lista de ladrilhos, na ordem em que a placa os desenha */
#include "neo.h"
/* s: linha do sprite em que o ladrilho comeca; R: quantas linhas o sprite mostra */
static neo_tile_t *put(neo_tile_t *o, const u16 *m, int k, int x, int y, int s, int R, int w, int h, int anim) {
    u32 lo = m[k * 2], at = m[k * 2 + 1], t = lo | (at & 0xf0) << 12; int vis = R - s < h ? R - s : h;
    if (vis <= 0) return o;
    y = (y + s) & 511;
    if (y + h > 512 + 16) y -= 512;
    if (y >= 240 || y + vis <= 16) return o;
    if (at & 8) t = (t & ~7u) | (anim & 7); else if (at & 4) t = (t & ~3u) | (anim & 3);
    o->x = (s16)x; o->y = (s16)(y - 16); o->w = (u8)w; o->h = (u8)vis; o->flip = (u8)(at & 3); o->pal = (u8)(at >> 8); o->tile = t & NEO_TMASK; o->top = 0; o->full = (u8)h;
    return o + 1;
}
/* o mesmo, so com as linhas do sprite de 256 em diante */
static neo_tile_t *put_end(neo_tile_t *o, const u16 *m, int k, int x, int y, int s, int w, int h, int anim) {
    int c = 256 - s; neo_tile_t *n;
    if (c <= 0) return put(o, m, k, x, y, s, 512, w, h, anim);
    n = put(o, m, k, x, y + c, s, 512, w, h - c, anim);
    if (n != o) { o->top = (u8)c; o->full = (u8)h; }
    return n;
}
int neo_rspr; s16 neo_rx[240];
/* o sprite muda de lugar no meio do quadro (chao em perspectiva): corta os ladrilhos dele em faixas de linhas com a mesma posicao */
static neo_tile_t *strips(neo_tile_t *from, neo_tile_t *o, neo_tile_t *end, int x0) {
    static neo_tile_t in[64]; int n = (int)(o - from), i, a, b;
    if (n > 64) n = 64;
    for (i = 0; i < n; i++) in[i] = from[i];
    for (o = from, i = 0; i < n; i++) for (a = 0; a < in[i].h; a = b) {
        int l = in[i].y + a + 16, dx = l >= 0 && l < 240 ? neo_rx[l] : 0, x;
        for (b = a + 1; b < in[i].h && (l + b - a >= 240 || l + b - a < 0 || neo_rx[l + b - a] == dx); b++);
        x = (x0 + dx) & 511; if (x >= 320 && x <= 496) continue;
        if (l + b - a <= 16 || l >= 240 || o >= end) continue;
        *o = in[i]; o->x = (s16)(x >= 320 ? x - 512 : x); o->y = (s16)(in[i].y + a); o->top = (u8)(in[i].top + a); o->h = (u8)(b - a); o++;
    }
    return o;
}
/* os ladrilhos de um sprite */
static neo_tile_t *gen(neo_tile_t *o, neo_tile_t *end, const u16 *m, int x1, int y, int rows, int H, int zx, int anim) {
    int k;
#define EDGE(i) (((i) * H + 15) >> 4)
    if (rows <= 32) {                   /* a altura conta linhas na tela: encolhido, o sprite mostra mais ladrilhos */
        int R = rows * 16;
        for (k = 0; k < 16; k++) o = put(o, m, k, x1, y, EDGE(k), R < 256 ? R : 256, zx + 1, EDGE(k + 1) - EDGE(k), anim);
        /* a segunda metade encolhe para a borda de baixo dos 512 pontos */
        /* passou do desenho: a placa repete a ultima linha do ladrilho 15 (e, na segunda metade, a primeira do 16). O titulo do Art of
         * Fighting usa isto para as letras escorrerem */
        if (R > H && H < 256) { neo_tile_t *f = o; o = put(o, m, 15, x1, y, H, R < 256 ? R : 256, zx + 1, 256 - H > 240 ? 240 : 256 - H, anim); if (o != f) f->full = 255; }
        if (R > 256 && H < 256) { neo_tile_t *f = o; o = put(o, m, 16, x1, y, 256, R, zx + 1, 256 - H > 240 ? 240 : 256 - H, anim); if (o != f) f->full = 254; }
        if (R > 256) for (; k < 32; k++) o = put(o, m, k, x1, y, 512 - EDGE(32 - k), R, zx + 1, EDGE(32 - k) - EDGE(31 - k), anim);
    } else {
        /* mais de 32 ladrilhos: o desenho encolhido se repete. As linhas 256 a 511 sao o espelho das 0 a 255, contadas do fim dos 512
         * (conferido com o MAME). O Samurai Shodown usa isto quando a camera se afasta: o cenario vem da segunda metade */
        int off, e, t;
        for (off = 0; off < 256; off += 2 * H) for (k = 0; k < 32; k++) {
            t = k < 16 ? off + EDGE(k) : off + 2 * H - EDGE(32 - k); e = k < 16 ? off + EDGE(k + 1) : off + 2 * H - EDGE(31 - k);
            if (t >= 256 || e <= t || o >= end) continue;
            o = put(o, m, k, x1, y, t, 256, zx + 1, e - t, anim);
            o = put_end(o, m, 31 - k, x1, y, 512 - e, zx + 1, e - t, anim);
        }
    }
    return o;
}
/* fica so com as linhas a..b-1 da placa */
static neo_tile_t *band(neo_tile_t *from, neo_tile_t *o, int a, int b) {
    neo_tile_t *t, *w = from;
    for (t = from; t < o; t++) {
        int l = t->y + 16, s = a > l ? a - l : 0, e = b - l < t->h ? b - l : t->h;
        if (s >= e) continue;
        *w = *t; w->y = (s16)(t->y + s); w->top = (u8)(t->top + s); w->h = (u8)(e - s); w++;
    }
    return w;
}
int neo_yn, neo_ylo[NEO_YG], neo_yhi[NEO_YG]; u16 neo_ry[NEO_YG][240];
int neo_sprites(neo_tile_t *out, int max, const u16 *v, int anim) {
    neo_tile_t *o = out, *end = out + max - 70, *from;
    int n, x = 0, y = 0, rows = 0, zy = 255, zx = 15, ras = 0, yg = 0, g;
    for (n = 1; n < 381 && o < end; n++) {
        u32 c = v[0x8200 + n], z = v[0x8000 + n]; const u16 *m = v + n * 64; int H, x1;
        if (c & 0x40) { x = (x + zx + 1) & 511; zx = z >> 8 & 15; }
        else { y = (0x200 - (int)(c >> 7)) & 511; x = v[0x8400 + n] >> 7; zy = z & 255; zx = z >> 8 & 15; rows = c & 63; ras = n == neo_rspr; for (yg = 0, g = neo_yn; g--;) if (n >= neo_ylo[g] && n <= neo_yhi[g]) yg = g + 1; }
        if ((!rows && !yg) || (!ras && x >= 320 && x <= 496)) continue;
        x1 = x >= 320 ? x - 512 : x; H = zy + 1; from = o;
        if (yg) {                           /* a altura muda no meio do quadro: uma faixa de linhas por vez */
            int a, b;
            for (a = 16; a < 240; a = b) {
                neo_tile_t *f = o; u32 q = neo_ry[yg - 1][a];
                for (b = a + 1; b < 240 && neo_ry[yg - 1][b] == q; b++);
                if (q & 63) o = band(f, gen(o, end, m, x1, (0x200 - (int)(q >> 7)) & 511, (int)(q & 63), H, zx, anim), a, b);
            }
        } else o = gen(o, end, m, x1, y, rows, H, zx, anim);
        if (ras) o = strips(from, o, end, x);
    }
    return (int)(o - out);
}
u32 neo_fix_code(const u16 *v, int col, int row, int board, int *pal) {
    u32 e = v[0x7000 + col * 32 + row], c = e & 0xfff;
    *pal = (int)(e >> 12);
    if (board) return c;
#ifdef NEO_FIXLIN
    {   /* a lista em 7500 diz em que linha o banco muda; os valores estao em 7580 */
        static u16 bk[34];
        if (!col && row == 2) { int y = 0, z = 0; u16 b = 3 << 12; while (y < 32) { if (v[0x7500 + z] == 0x200 && (v[0x7580 + z] & 0xff00) == 0xff00) { b = (u16)(((v[0x7580 + z] & 3) ^ 3) << 12); bk[y++] = b; } bk[y++] = b; z += 2; } }
        return c + bk[row - 2];
    }
#endif
    return c + 0x1000 * (((v[0x7500 + ((row - 1) & 31) + 32 * (col / 6)] >> (5 - col % 6) * 2) & 3) ^ 3);
}
