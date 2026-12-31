/* SPDX-License-Identifier: GPL-3.0-only */
/* Blazing Star no Dreamcast (teste), sobre o motor do SVC Chaos: video no PowerVR em 320x240, graficos e amostras de som lidos do GD-ROM conforme aparecem.
 *
 * Disco (tools/mkdisc.py): o arquivo BLAZSTAR.DAT fica sempre no LBA 451000 (faixa 4). Cabecalho de um setor ("BLZDC1"), depois programa, BIOS,
 * letras (fix) e os ladrilhos 16x16, ja na ordem de textura do PowerVR: 16 ladrilhos = um setor = um bloco. */
#include <kos.h>
#include <string.h>
#include <stdio.h>
#include <dc/pvr.h>
#include <dc/cdrom.h>
#include <dc/maple.h>
#include <dc/maple/vmu.h>
#include <dc/vmufs.h>
#include <dc/vmu_pkg.h>
#include <dc/spu.h>
#include <dc/g2bus.h>
#include <dc/sound/sound.h>
#include <dc/sound/sfxmgr.h>
#include <dc/sound/aica_comm.h>
#include "neo.h"
#include "sound.h"
#include "vmulogo.h"
#include "config.h"

#define DAT_FAD (451000 + 150)
#define VERSAO "TESTE 4"
typedef struct { char id[8]; u32 prog, bios, fix, gfx, gfx_blocks, m1, v1, v1_pages, blank, end, strm, lst; } dat_t;      /* em setores desde o cabecalho */
static u8 sector[2048] __attribute__((aligned(32)));
static dat_t dat;
static volatile u32 beat, where;           /* para o vigia: quadros feitos e a etapa em andamento */

/* ---- mensagens antes do video do jogo ---- */
static void screen(u16 c) { int i; for (i = 0; i < 640 * 480; i++) vram_s[i] = c; }
static void text(int y, const char *s) { bfont_draw_str(vram_s + y * 640 + 40, 640, 1, s); }
static void stop(const char *a, const char *b) {
    pvr_shutdown(); vid_set_mode(DM_640x480, PM_RGB565);
    screen(0x8000); text(100, "BLAZING STAR - PAROU"); text(150, a); text(190, b); text(400, "START+A+B+X+Y: MENU DO CONSOLE");
    for (;;) {
        maple_device_t *d = maple_enum_type(0, MAPLE_FUNC_CONTROLLER); cont_state_t *s = d ? (cont_state_t *)maple_dev_status(d) : 0;
        if (s && (s->buttons & CONT_RESET_BUTTONS) == CONT_RESET_BUTTONS) arch_menu();
        thd_sleep(50);
    }
}
void m68k_crash(const char *why, u32 a) {
    char t[64], u[64];
    snprintf(t, sizeof t, "%s %06lX", why, (unsigned long)a); snprintf(u, sizeof u, "PC %06lX  QUADRO %lu", (unsigned long)m68k_pcaddr(), (unsigned long)neo.frame);
    stop(t, u);
}
static int rd(void *p, u32 sec, u32 n) {
    int k;
    for (k = 0; k < 4; k++) { if (cdrom_read_sectors_ex(p, DAT_FAD + sec, n, k < 2) == ERR_OK) return 1; thd_sleep(20); }
    return 0;
}

/* ---- ladrilhos: blocos de 2 KB na memoria de video, lidos do disco por outra tarefa ---- */
#define NONE 0xffff
#define WAIT 0xfffe
#define MAXSLOT 3400
static u16 *slot_of;                     /* bloco -> lugar na memoria de video */
static u16 block_in[MAXSLOT]; static u32 used_at[MAXSLOT]; static int nslots, clockp;
static u32 tex_base, fix_base, bfix_base;
static u32 now_f = 10;
#define RQ 1024
static volatile u16 rq[RQ]; static volatile u32 rq_in, rq_out;      /* pedidos */
#define ST 96
static u8 *stage; static volatile u16 st_blk[ST]; static volatile u8 st_pre[ST]; static volatile u32 st_in, st_out;    /* lidos, para copiar no comeco do quadro */
static semaphore_t rq_sem = SEM_INITIALIZER(0), st_sem = SEM_INITIALIZER(ST);
static u32 s_hold, s_reads, s_err;
/* leitura adiantada: as poses de um personagem ficam em blocos vizinhos, entao o disco parado vai lendo em volta do que faltou por ultimo */
#define NANCH 8
#define AHEAD 32
#define PRUN 8
static volatile u32 pf_at, pf_n; static volatile u32 pf_in, pf_out; static u32 pf_pause; static s32 anch[NANCH]; static int anch_at;

/* amostras de som: paginas de 8 KB na memoria principal, pedidas por quem toca (uma voz espera a dela chegar) */
#define PG 2048
#define MAXPG 880
#define PS ((1 << SND_PAGE) / 2048)
static u8 *pg_mem; static int npg, pg_clock; static u16 pg_slot[PG]; static u16 pg_in[MAXPG]; static u32 pg_used[MAXPG]; static volatile u8 pg_ok[MAXPG];
#define AQ 64
static struct { u16 page, slot; } aq[AQ]; static volatile u32 aq_in, aq_out;
const u8 *snd_page(u32 p) {
    u32 s; int k;
    if (p >= dat.v1_pages || !npg) return pg_mem;
    s = pg_slot[p];
    if (s != NONE) { pg_used[s] = now_f; return pg_ok[s] ? pg_mem + (s << SND_PAGE) : 0; }
    if (aq_in - aq_out >= AQ) return 0;
    for (k = 0; k < npg; k++) {
        s = (u32)pg_clock; pg_clock = pg_clock + 1 == npg ? 0 : pg_clock + 1;
        if (pg_in[s] == NONE || (pg_ok[s] && pg_used[s] + 180 < now_f)) {     /* uma pagina dura menos de 1 s: com 3 s ninguem mais a toca */
            if (pg_in[s] != NONE) pg_slot[pg_in[s]] = NONE;
            pg_in[s] = (u16)p; pg_slot[p] = (u16)s; pg_ok[s] = 0; pg_used[s] = now_f;
            aq[aq_in % AQ].page = (u16)p; aq[aq_in % AQ].slot = (u16)s; __asm__ __volatile__("" ::: "memory"); aq_in++; sem_signal(&rq_sem);
            return 0;
        }
    }
    return 0;
}
static void sound_reads(void) {
    while (aq_out != aq_in) {
        u32 i = aq_out % AQ, p = aq[i].page, s = aq[i].slot; u8 *to = pg_mem + (s << SND_PAGE);
        if (!rd(to, dat.v1 + p * PS, PS)) { s_err++; memset(to, 0x80, PS * 2048); }
        s_reads++; __asm__ __volatile__("" ::: "memory"); pg_ok[s] = 1; aq_out++;
    }
}

/* ---- roteiro ----
 * as fases sao sempre iguais: a lista (tools/mkdata.py) diz que blocos cada uma usa, na ordem em que aparecem. O disco tem uma copia deles
 * nessa ordem (dat.strm), lida em seguida, sem procurar. Uma fase inteira cabe na memoria de video, com o comeco da seguinte */
#define NEXTB 600
#define SRUN 16
static u16 *rot; static u32 rot_at, rot_pause; static int rot_f = -1, rot_part; static volatile u32 pf_need;      /* rot: fases, comecos, paginas de som, blocos */
static u8 in_f[0x8000 / 8];
#define ROT_ST(f) rot[1 + (f)]
#define ROT_BLK (rot + 10 + rot[9])
static u32 rot_end(int part) { u32 a; if (!part) return ROT_ST(rot_f + 1); a = ROT_ST(rot_f + 1) + NEXTB; return rot_f + 1 >= rot[0] ? ROT_ST(rot_f + 1) : a > ROT_ST(rot_f + 2) ? ROT_ST(rot_f + 2) : a; }
static int fits(int s, u32 age) { u32 b = block_in[s]; return b == NONE || (!(in_f[b >> 3] >> (b & 7) & 1) && used_at[s] + age < now_f); }
static void *loader(void *x) {
    static u8 buf[32 * 2048] __attribute__((aligned(32)));
    static u16 w[64]; int n = 0, i, j;
    (void)x;
    for (;;) {
        sound_reads();                       /* o som passa na frente */
        while (n < 64 && rq_out != rq_in) { w[n++] = rq[rq_out % RQ]; rq_out++; }
        if (!n && pf_out != pf_in) {
            u32 a = pf_at, c = pf_n, need = pf_need; int ok = rd(buf, (need ? dat.strm : dat.gfx) + a, c); s_reads++;
            if (!ok) s_err++;
            for (i = 0; i < (int)c; i++) {
                if (need && !(need >> i & 1)) continue;
                sem_wait(&st_sem);
                if (ok) memcpy(stage + (st_in % ST) * 2048, buf + i * 2048, 2048);
                st_blk[st_in % ST] = need ? ROT_BLK[a + i] : (u16)(a + i); st_pre[st_in % ST] = !ok ? 2 : need ? 3 : 1; __asm__ __volatile__("" ::: "memory"); st_in++;
            }
            pf_out++; continue;
        }
        if (!n) { sem_wait(&rq_sem); continue; }
        for (i = 1; i < n; i++) { u16 v = w[i]; for (j = i; j && w[j - 1] > v; j--) w[j] = w[j - 1]; w[j] = v; }
        /* uma leitura para blocos vizinhos (com buracos pequenos) */
        for (i = 1; i < n && w[i] - w[i - 1] <= 4 && w[i] - w[0] < 32; i++);
        { u32 a = w[0], c = w[i - 1] - a + 1; int ok = rd(buf, dat.gfx + a, c); s_reads++;
          if (!ok) s_err++;
          for (j = 0; j < i; j++) {
              sem_wait(&st_sem);
              if (ok) memcpy(stage + (st_in % ST) * 2048, buf + (w[j] - a) * 2048, 2048); else memset(stage + (st_in % ST) * 2048, 0, 2048);
              st_blk[st_in % ST] = w[j]; st_pre[st_in % ST] = 0; __asm__ __volatile__("" ::: "memory"); st_in++;
          } }
        memmove(w, w + i, (n - i) * 2); n -= i;
    }
    return 0;
}
static int take_slot(int pre) {              /* pre: 1 leitura adiantada, so ocupa lugar vazio ou parado ha 30 s; 3 roteiro. Nenhuma tira o que a fase ainda usa */
    static const u16 age[3] = { 1800, 240, 3 }; int k, i = 0, n = 0; u32 g = pre == 3 ? 120 : pre ? 1800 : 300;
    for (k = 0; k < nslots; k++) {
        int s = clockp; clockp = clockp + 1 == nslots ? 0 : clockp + 1;
        if (fits(s, g)) { if (block_in[s] != NONE) slot_of[block_in[s]] = NONE; return s; }
    }
    if (pre) return -1;
    for (k = 0; k < nslots * 3; k++, n++) {
        int s = clockp; clockp = clockp + 1 == nslots ? 0 : clockp + 1;
        if (n == nslots) { n = 0; i++; }
        if (block_in[s] == NONE || used_at[s] + age[i] < now_f) { if (block_in[s] != NONE) slot_of[block_in[s]] = NONE; return s; }
    }
    return -1;
}
static void uploads(void) {
    while (st_out != st_in) {
        u32 i = st_out % ST; u16 b = st_blk[i]; int s = st_pre[i] == 2 ? -1 : take_slot(st_pre[i]);
        if (s >= 0) { pvr_txr_load(stage + i * 2048, (pvr_ptr_t)(PVR_RAM_INT_BASE + tex_base + s * 2048), 2048); block_in[s] = b; used_at[s] = now_f; slot_of[b] = (u16)s; }
        else { slot_of[b] = NONE; if (st_pre[i] == 3 || st_pre[i] == 2) rot_pause = now_f + 300; if (st_pre[i]) pf_pause = now_f + 600; }
        st_out++; sem_signal(&st_sem);
    }
}
static inline u32 tile_tex(u32 t) {      /* endereco na memoria de video, ou 0 se ainda nao chegou */
    u32 b = t >> 4, s = slot_of[b];
    if (s < WAIT) { used_at[s] = now_f; return tex_base + s * 2048 + (t & 15) * 128; }
    return 0;
}
static void want(u32 b) {                   /* o quadro novo precisa do bloco: pede ja, enquanto o resto do quadro e feito */
    u32 s = slot_of[b]; int k;
    if (s < WAIT) { used_at[s] = now_f; return; }
    if (s != NONE || rq_in - rq_out >= RQ - 1) return;
    slot_of[b] = WAIT; rq[rq_in % RQ] = (u16)b; __asm__ __volatile__("" ::: "memory"); rq_in++; sem_signal(&rq_sem);
    for (k = 0; k < NANCH; k++) if (anch[k] >= 0 && anch[k] - (s32)b < AHEAD / 2 && (s32)b - anch[k] < AHEAD / 2) break;
    if (k == NANCH) { k = anch_at; anch_at = (anch_at + 1) % NANCH; }
    anch[k] = (s32)b;
}
static int script(void) {                   /* 1: pediu uma leitura do roteiro */
    int f = neo_ram[0x249e ^ 1], k; u32 e, n, p; const u16 *blk = ROT_BLK;
    if (f >= rot[0]) f = 0;                 /* ligando */
    if (f != rot_f) {
        rot_f = f; rot_part = 0; rot_at = ROT_ST(f); rot_pause = 0; memset(in_f, 0, sizeof in_f);
        for (p = ROT_ST(f), e = rot_end(1); p < e; p++) in_f[blk[p] >> 3] |= 1 << (blk[p] & 7);
    }
    if (now_f < rot_pause) return 0;
    for (k = 0, e = rot_end(rot_part); k < 512; k++, rot_at++) {
        if (rot_at >= e) { if (rot_part) { rot_part = 0; rot_at = ROT_ST(f); rot_pause = now_f + 120; return 0; } rot_part = 1; e = rot_end(1); if (rot_at >= e) continue; }
        if (slot_of[blk[rot_at]] == NONE) break;
    }
    if (k == 512) return 1;
    n = e - rot_at < SRUN ? e - rot_at : SRUN; pf_need = 0;
    for (p = 0; p < n; p++) if (slot_of[blk[rot_at + p]] == NONE) { pf_need |= 1u << p; slot_of[blk[rot_at + p]] = WAIT; }
    while (!(pf_need >> (n - 1) & 1)) n--;
    pf_at = rot_at; pf_n = n; rot_at += n; __asm__ __volatile__("" ::: "memory"); pf_in++; sem_signal(&rq_sem);
    return 1;
}
static void voices(void) {                  /* com o disco parado, vai guardando as amostras que o jogo usa, enquanto ha paginas vazias */
    static u32 at; const u16 *p = rot + 10; u32 n = rot[9];
    while (at < n && aq_in == aq_out && npg && pg_in[(pg_clock + 16) % npg] == NONE) { u32 v = p[at++]; if (v < dat.v1_pages && pg_slot[v] == NONE) { snd_page(v); return; } }
}
static void ahead(void) {
    s32 best = -1, bd = AHEAD + 1, d, x; int k; u32 n;
    if (pf_in != pf_out || rq_in != rq_out || st_in - st_out > ST / 2 || script()) return;
    voices();
    if (now_f < pf_pause) return;
    for (k = 0; k < NANCH; k++) if (anch[k] >= 0) for (d = 1; d < bd; d++) {        /* para a frente vale mais que para tras */
        x = anch[k] + d; if (x < (s32)dat.gfx_blocks && slot_of[x] == NONE) { bd = d; best = x; break; }
        x = anch[k] - d; if (d * 3 < bd && x >= 0 && slot_of[x] == NONE) { bd = d * 3; best = x; break; }
    }
    if (best < 0) return;
    for (n = 0; n < PRUN && best + n < dat.gfx_blocks && slot_of[best + n] == NONE; n++) slot_of[best + n] = WAIT;
    pf_at = (u32)best; pf_n = n; pf_need = 0; __asm__ __volatile__("" ::: "memory"); pf_in++; sem_signal(&rq_sem);
}

/* ---- paletas: as 256 da placa nas 64 do PowerVR ---- */
static u16 pal_copy[256][16]; static u8 pal_slot[256]; static u8 slot_pal[64]; static u32 pal_used[64]; static u8 pal_ok[256];
static u16 pal_new[64][16]; static uint64_t pal_dirty; static u32 s_palover;
static inline u32 argb(u32 w) { return 0x8000 | (w << 3 & 0x7800) | (w >> 4 & 0x400) | (w << 2 & 0x3c0) | (w >> 8 & 0x20) | (w << 1 & 0x1e) | (w >> 12 & 1); }
static int pal_get(int p, const u16 *all) {
    const u16 *c = all + p * 16; int s, i;
    if (pal_ok[p] && pal_used[pal_slot[p]] == now_f) return pal_slot[p];
    if (pal_ok[p]) s = pal_slot[p];
    else {
        u32 best = 0xffffffff; s = -1;
        for (i = 0; i < 63; i++) if (pal_used[i] < best) { best = pal_used[i]; s = i; }
        if (best == now_f) {                  /* mais de 63 paletas no quadro: usa a mais parecida das que ja estao nele */
            u32 bd = 0xffffffff; int k; s_palover++; s = 0;
            for (i = 0; i < 63 && bd; i++) {
                u32 d = 0;
                for (k = 1; k < 16 && d < bd; k++) { u32 v = argb(c[k]), w = pal_new[i][k]; int r = (int)(v >> 10 & 31) - (int)(w >> 10 & 31), g = (int)(v >> 5 & 31) - (int)(w >> 5 & 31), b = (int)(v & 31) - (int)(w & 31); d += (u32)(r * r + g * g + b * b); }
                if (d < bd) { bd = d; s = i; }
            }
            return s;
        }
        if (pal_ok[slot_pal[s]] && pal_slot[slot_pal[s]] == s) pal_ok[slot_pal[s]] = 0;
        slot_pal[s] = (u8)p; pal_slot[p] = (u8)s; pal_ok[p] = 1; pal_copy[p][0] = c[0] ^ 1;
    }
    pal_used[s] = now_f;
    if (memcmp(pal_copy[p], c, 32)) {
        memcpy(pal_copy[p], c, 32); pal_new[s][0] = 0;
        for (i = 1; i < 16; i++) pal_new[s][i] = (u16)argb(c[i]);
        pal_dirty |= 1ull << s;
    }
    return s;
}
static void pal_flush(void) {
    int s, i;
    for (s = 0; s < 64; s++) if (pal_dirty >> s & 1) for (i = 0; i < 16; i++) pvr_set_pal_entry(s * 16 + i, pal_new[s][i]);
    pal_dirty = 0;
}

/* ---- paletas que nao cabem ----
 * o PowerVR guarda 64 paletas de 16 cores, e um cenario daqui usa 97. As que sobram sao marcadas como diretas: cada ladrilho delas
 * vira uma textura de 16 bits ja colorida (a ordem dos pontos e a mesma da de 4 bits) e fica guardado para os proximos quadros */
#define ND 1200
#define DH 2048
#define DBUDGET 160                         /* conversoes por quadro */
static u32 dir_base, dir_key[ND], dir_used[ND]; static u16 dir_ver[ND]; static s16 dir_next[ND], dir_head[DH]; static int dir_clock, dir_left, dir_n;
static u8 direct[256]; static u16 dpal[256][16], dcopy[256][16], dver[256]; static u32 dcheck[256], dir_since; static int ndirect;
static void dir_init(void) { memset(dir_head, 0xff, sizeof dir_head); memset(dir_key, 0xff, sizeof dir_key); memset(dir_next, 0xff, sizeof dir_next); }
static u32 dir_tex(u32 src, u32 t, u32 p, const u16 *all) {     /* textura do ladrilho t na paleta p, ou 0 */
    static u16 buf[256] __attribute__((aligned(32)));
    u32 key = t << 8 | p, h = (t ^ p * 37) & (DH - 1); int e, i, k; const u16 *c = all + p * 16;
    if (dcheck[p] != now_f) {
        dcheck[p] = now_f;
        if (memcmp(dcopy[p] + 1, c + 1, 30)) { memcpy(dcopy[p], c, 32); for (i = 1; i < 16; i++) dpal[p][i] = (u16)argb(c[i]); dver[p]++; }
    }
    for (e = dir_head[h]; e >= 0; e = dir_next[e]) if (dir_key[e] == key) break;
    if (e >= 0) { dir_used[e] = now_f; if (dir_ver[e] == dver[p] || !dir_left) return dir_base + e * 512; }
    else {
        if (!dir_left) return 0;
        for (k = 0; k < dir_n; k++) { e = dir_clock; dir_clock = dir_clock + 1 == dir_n ? 0 : dir_clock + 1; if (dir_key[e] == 0xffffffff || dir_used[e] + 3 < now_f) break; }
        if (k == dir_n) return 0;
        if (dir_key[e] != 0xffffffff) { u32 o = ((dir_key[e] >> 8) ^ (dir_key[e] & 255) * 37) & (DH - 1); s16 *q = &dir_head[o]; while (*q != e) q = &dir_next[*q]; *q = dir_next[e]; }
        dir_key[e] = key; dir_used[e] = now_f; dir_next[e] = dir_head[h]; dir_head[h] = (s16)e;
    }
    dir_left--; dir_ver[e] = dver[p];
    { const volatile u32 *v = (const volatile u32 *)(PVR_RAM_INT_BASE + src); const u16 *d = dpal[p]; u16 *o = buf;
      for (i = 0; i < 32; i++) { u32 w = *v++; for (k = 0; k < 8; k++, w >>= 4) *o++ = d[w & 15]; } }
    pvr_txr_load(buf, (pvr_ptr_t)(PVR_RAM_INT_BASE + dir_base + e * 512), 512);
    return dir_base + e * 512;
}

/* ---- desenho ---- */
#define MAXDRAW 2400
/* um quadro pronto para desenhar. Sao dois: se faltam pedacos do novo, o anterior continua na tela ate chegarem */
#define MAXT (MAXDRAW + 200)
#define HOLD 20
typedef struct { neo_tile_t t[MAXT]; struct { u8 x, y, pal; u32 tex; } f[1200]; u16 pal[0x1000]; u16 back; int nt, nf; } shot_t;
static shot_t shots[2]; static int cur, have, held; static int ntiles, nfix;
static u8 *blank;                           /* ladrilhos todos transparentes: 1 bit cada */
static u8 fix_blank[2][16384 / 8];
static pvr_sprite_hdr_t h16, h8, hback;
static char infos[41]; static int info_on = 0;

static void pal_plan(const shot_t *q) {    /* escolhe quais paletas vao pelo caminho direto; a escolha fica enquanto a cena precisar */
    static u16 cnt[256]; static u8 order[256], fx[256]; int i, n = 0, all, need, pass;
    memset(cnt, 0, sizeof cnt); memset(fx, 0, sizeof fx);
    for (i = 0; i < q->nt; i++) { u32 p = q->t[i].pal; if (!cnt[p]++) order[n++] = (u8)p; }
    all = n;
    for (i = 0; i < q->nf; i++) { u32 p = q->f[i].pal; if (!fx[p]) { fx[p] = 1; if (!cnt[p]) all++; else if (direct[p]) all++; } }
    if (all > 58) dir_since = now_f;
    else if (ndirect && dir_since + 180 < now_f) { memset(direct, 0, sizeof direct); ndirect = 0; }
    for (need = all - 62, i = 0; i < n; i++) if (direct[order[i]]) need--;
    if (need <= 0) return;
    need += 3;
    /* o fundo e desenhado primeiro e muda pouco: comeca por ele, e pelas paletas de poucos ladrilhos */
    for (pass = 0; pass < 3 && need > 0; pass++) for (i = 0; i < n && need > 0; i++) { u32 p = order[i]; if (!direct[p] && cnt[p] <= (pass == 0 ? 16 : pass == 1 ? 48 : 2000)) { direct[p] = 1; ndirect++; need--; } }
}
static void on_vblank(void) {            /* a imagem do quadro esta pronta na memoria da placa: vira lista de desenho */
    int c, r, n = 0, i; shot_t *q = &shots[cur]; u32 last = 0xffffffff;
    memcpy(q->pal, neo.pal[neo.palbank], sizeof q->pal);
    q->back = q->pal[0xfff];
    ntiles = neo_sprites(q->t, MAXT, neo.vram, neo.anim);
    /* a placa mostra no maximo 96 sprites por linha (1440 ladrilhos na tela). Mais que isso e o padrao com que a BIOS testa a
     * memoria ao ligar: desenhado inteiro, estoura a memoria de vertices do PowerVR e o console para */
    if (ntiles > MAXDRAW || neo.boardfix) ntiles = 0;
    for (i = 0; i < ntiles; i++) {
        u32 t = q->t[i].tile;
        if (blank[t >> 3] >> (t & 7) & 1) continue;
        if (n != i) q->t[n] = q->t[i];
        n++; if (t >> 4 != last) { last = t >> 4; want(last); }
    }
    q->nt = ntiles = n; n = 0;
    for (c = 0; c < 40; c++) for (r = 2; r < 30; r++) {
        int p; u32 k = neo_fix_code(neo.vram, c, r, neo.boardfix, &p) & (neo.boardfix ? 0xfff : 0x3fff);
        if (fix_blank[neo.boardfix][k >> 3] >> (k & 7) & 1) continue;
        q->f[n].x = (u8)c; q->f[n].y = (u8)(r - 2); q->f[n].pal = (u8)p; q->f[n].tex = (neo.boardfix ? bfix_base : fix_base) + k * 32; n++;
    }
    q->nf = nfix = n;
    pal_plan(q);
}
static void quad(pvr_sprite_hdr_t *h, u32 tex, int pal /* -1: textura de 16 bits */, float x, float y, float w, float hh, float z, int flip, int top, int full) {
    pvr_sprite_txr_t s; static const u32 U = 0x3f80;     /* 1.0 em 16 bits */
    u32 u0 = flip & 1 ? U : 0, u1 = U - u0, v0 = flip & 2 ? U : 0, v1 = U - v0;
    if (full >= 254) v0 = v1 = (full & 1) ^ (flip >> 1 & 1) ? 0x3f78 : 0x3d00;      /* uma linha so, esticada: 15,5/16 ou 0,5/16 */
    else if (top || hh != full) { union { float f; u32 u; } a, b; a.f = (float)top / full; b.f = (top + hh) / full; if (flip & 2) { a.f = 1 - a.f; b.f = 1 - b.f; } v0 = (a.u + 0x8000) >> 16; v1 = (b.u + 0x8000) >> 16; }     /* so umas linhas do ladrilho */
    if (h) { h->mode3 = (pal < 0 ? PVR_TXRFMT_ARGB1555 : PVR_TXRFMT_PAL4BPP | PVR_TXRFMT_4BPP_PAL(pal)) | tex >> 3; pvr_prim(h, 32); }
    s.flags = PVR_CMD_VERTEX_EOL; s.dummy = 0;
    s.ax = x; s.ay = y; s.az = z; s.bx = x + w; s.by = y; s.bz = z; s.cx = x + w; s.cy = y + hh; s.cz = z; s.dx = x; s.dy = y + hh;
    s.auv = u0 << 16 | v0; s.buv = u1 << 16 | v0; s.cuv = u1 << 16 | v1;
    pvr_prim(&s, sizeof s);
}
static void header(pvr_sprite_hdr_t *h, int w, int hh, int fmt, int list) {
    pvr_sprite_cxt_t c;
    pvr_sprite_cxt_txr(&c, list, fmt, w, hh, (pvr_ptr_t)PVR_RAM_INT_BASE, PVR_FILTER_NONE);
    c.gen.culling = PVR_CULLING_NONE;
    pvr_sprite_compile(h, &c); h->argb = 0xffffffff; h->oargb = 0;
}
static void flat(u32 color, float x0, float x1, float y0, float y1, float z) {
    pvr_sprite_col_t s; memset(&s, 0, sizeof s); hback.argb = color; pvr_prim(&hback, 32);
    s.flags = PVR_CMD_VERTEX_EOL; s.ax = x0; s.ay = y0; s.az = z; s.bx = x1; s.by = y0; s.bz = z; s.cx = x1; s.cy = y1; s.cz = z; s.dx = x0; s.dy = y1; pvr_prim(&s, sizeof s);
}
static u32 t_wait;
static int lacks(const shot_t *q) {
    int i; u32 last = 0xffffffff, b;
    for (i = 0; i < q->nt; i++) if ((b = q->t[i].tile >> 4) != last) { last = b; if (slot_of[b] >= WAIT) return 1; }
    return 0;
}
static void draw(const shot_t *q) {
    int i; float z = 1.0f; dir_left = DBUDGET;
    where = 4; pvr_scene_begin();
    pvr_list_begin(PVR_LIST_OP_POLY);
    { u32 c = argb(q->back); flat(0xff000000 | (c >> 7 & 0xf8) << 16 | (c >> 2 & 0xf8) << 8 | (c << 3 & 0xf8), 0, 320, 8, 232, .5f); }
    flat(0xff000000, 0, 320, 0, 8, 50.0f); flat(0xff000000, 0, 320, 232, 240, 50.0f);       /* a imagem tem 224 linhas: nada fora delas */
    pvr_list_finish();
    pvr_list_begin(PVR_LIST_PT_POLY);
    for (i = 0; i < q->nt; i++) {
        const neo_tile_t *t = &q->t[i]; u32 a = tile_tex(t->tile); int p;
        if (!a) continue;
        { u32 d = direct[t->pal] ? dir_tex(a, t->tile, t->pal, q->pal) : 0; if (d) { a = d; p = -1; } else p = pal_get(t->pal, q->pal); }
        z += 0.001f;
        quad(&h16, a, p, t->x, t->y + 8, t->w, t->h, z, t->flip, t->top, t->full);
    }
    z += 1.0f;
    for (i = 0; i < q->nf; i++) quad(&h8, q->f[i].tex, pal_get(q->f[i].pal, q->pal), q->f[i].x * 8, q->f[i].y * 8 + 8, 8, 8, z, 0, 0, 8);
    if (info_on) for (i = 0; infos[i]; i++) if (infos[i] > 32) quad(&h8, bfix_base + (0x300 + (u8)infos[i]) * 32, 63, 8 + i * 8, 216, 8, 8, z + 1, 0, 0, 8);
    /* as cores so podem trocar com o desenho anterior terminado e antes de este comecar */
    where = 5; { uint64_t t = timer_us_gettime64(); pvr_wait_render_done(); t_wait += (u32)(timer_us_gettime64() - t); } where = 6;
    pal_flush();
    pvr_list_finish();
    pvr_scene_finish();
}

/* ---- controles: X Y A B como escolhido na tela de configuracao (de fabrica X=A, Y=B, A=C, B=D), L = ficha, R = B (especial), START segurado + R = mostra os numeros ---- */
static u8 cfg_key[4] = CFG_FABRICA;      /* X, Y, A, B do Dreamcast -> 0 A, 1 B, 2 C, 3 D */
static void pads(void) {
    static const u8 neo_b[4] = { NEO_A, NEO_B, NEO_C, NEO_D };
    static int lr[2]; int p, r;
    neo.sys = 0;
    for (p = 0; p < 2; p++) {
        maple_device_t *d = maple_enum_type(p, MAPLE_FUNC_CONTROLLER); cont_state_t *s = d ? (cont_state_t *)maple_dev_status(d) : 0; u32 b = 0, k;
        if (!s) { neo.in[p] = 0; continue; }
        k = s->buttons;
        if (k & CONT_DPAD_UP || s->joyy < -50) b |= NEO_UP;
        if (k & CONT_DPAD_DOWN || s->joyy > 50) b |= NEO_DOWN;
        if (k & CONT_DPAD_LEFT || s->joyx < -50) b |= NEO_LEFT;
        if (k & CONT_DPAD_RIGHT || s->joyx > 50) b |= NEO_RIGHT;
        if (k & CONT_X) b |= neo_b[cfg_key[0]];
        if (k & CONT_Y) b |= neo_b[cfg_key[1]];
        if (k & CONT_A) b |= neo_b[cfg_key[2]];
        if (k & CONT_B) b |= neo_b[cfg_key[3]];
        r = s->rtrig > 64;
        if (r && !lr[p]) lr[p] = k & CONT_START ? 2 : 1;     /* o que o gatilho faz fica decidido quando ele e apertado */
        else if (!r) lr[p] = 0;
        if (lr[p] == 1) b |= NEO_B;
        else if (lr[p] == 2) { info_on ^= 1; lr[p] = 3; }
        neo.in[p] = (u8)b;
        if (k & CONT_START) neo.sys |= p ? NEO_START2 : NEO_START1;
        if (s->ltrig > 128) neo.sys |= p ? NEO_COIN2 : NEO_COIN1;
    }
}

/* logo na tela de cada VMU: desenha 3 vezes (a primeira pode se perder) e de novo se ele for trocado */
static void vmu_logos(void) {
    static u8 done[4][6]; int p, u;
    for (p = 0; p < 4; p++) for (u = 1; u < 6; u++) {
        maple_device_t *d = maple_enum_dev(p, u);
        if (!d || !(d->info.functions & MAPLE_FUNC_LCD)) { done[p][u] = 0; continue; }
        if (done[p][u] < 3 && vmu_draw_lcd_xbm(d, vmu_logo) == MAPLE_EOK) done[p][u]++;
    }
}
/* vigia: START+A+B+X+Y volta ao menu mesmo com o jogo parado; se nenhum quadro sai em 6 s, mostra a etapa em que parou */
static void *guard(void *x) {
    int hold = 0, idle = 0, tick = 0; u32 last = 0;
    (void)x;
    for (;;) {
        if (++tick % 20 == 0) { vmu_logos(); }
        maple_device_t *d = maple_enum_type(0, MAPLE_FUNC_CONTROLLER); cont_state_t *s = d ? (cont_state_t *)maple_dev_status(d) : 0;
        hold = s && (s->buttons & CONT_RESET_BUTTONS) == CONT_RESET_BUTTONS ? hold + 1 : 0;
        if (hold > 20) arch_menu();
        if (beat != last) { last = beat; idle = 0; }
        else if (++idle > 120) {
            char t[64], u[64];
            snprintf(t, sizeof t, "PAROU NA ETAPA %lu, QUADRO %lu", (unsigned long)where, (unsigned long)neo.frame);
            snprintf(u, sizeof u, "PC %06lX PECAS %d LETRAS %d FILA %lu", (unsigned long)m68k_pcaddr(), ntiles, nfix, (unsigned long)(rq_in - rq_out));
            stop(t, u);
        }
        thd_sleep(50);
    }
    return 0;
}

/* ---- som: dois canais do AICA em volta (esquerda e direita), escritos um pouco a frente do que toca ---- */
#define RING 8192
#define A_POS(ch) (SPU_RAM_UNCACHED_BASE + 0x20000 + (ch) * sizeof(aica_channel_t) + offsetof(aica_channel_t, pos))    /* o programa do ARM no KOS anota aqui */
/* na volta, o AICA mistura a ultima amostra com a que vem depois do fim: cada canal tem uma folga com copia do proprio comeco. Sem ela,
 * o esquerdo le o comeco do direito e o direito le o que houver na memoria (um tique a cada 0,22 s, que se ouve no silencio) */
#define FOLGA 32                            /* bytes, 16 amostras */
#define LEAD 1856                           /* 50 ms */
static u32 a_mem[2], a_wpos; static int a_ch[2], a_ok;
static s16 a_buf[2][LEAD + 64] __attribute__((aligned(32)));
static void audio_init(void) {
    AICA_CMDSTR_CHANNEL(tmp, cmd, chan); int i;
    if (snd_init() < 0) return;
    a_mem[0] = snd_mem_malloc(RING * 4 + FOLGA * 2); if (!a_mem[0]) return;
    a_mem[1] = a_mem[0] + RING * 2 + FOLGA; spu_memset_sq(a_mem[0], 0, RING * 4 + FOLGA * 2);
    memset(tmp, 0, sizeof tmp);
    snd_sh4_to_aica_stop();
    for (i = 0; i < 2; i++) {
        a_ch[i] = snd_sfx_chn_alloc();
        cmd->cmd = AICA_CMD_CHAN; cmd->timestamp = 0; cmd->size = AICA_CMDSTR_CHANNEL_SIZE; cmd->cmd_id = a_ch[i];
        chan->cmd = AICA_CH_CMD_START | AICA_CH_START_DELAY; chan->base = a_mem[i]; chan->type = AICA_SM_16BIT; chan->length = RING; chan->loop = 1; chan->loopstart = 0; chan->loopend = RING;
        chan->freq = SND_RATE; chan->vol = 255; chan->pan = i ? 255 : 0;
        snd_sh4_to_aica(tmp, cmd->size);
    }
    cmd->cmd_id = (1u << a_ch[0]) | (1u << a_ch[1]); chan->cmd = AICA_CH_CMD_START | AICA_CH_START_SYNC;
    snd_sh4_to_aica(tmp, cmd->size);
    snd_sh4_to_aica_start();
    a_ok = 1;
}
static void audio(void) {                   /* completa a dianteira; se o jogo atrasa, a musica nao atrasa junto */
    u32 pos, lead; int n, i;
    if (!a_ok) return;
    pos = g2_read_32(A_POS(a_ch[0])) & (RING - 1);
    lead = (a_wpos - pos) & (RING - 1);
    if (lead > RING / 2) { a_wpos = (pos + 320) & (RING - 1) & ~31u; lead = (a_wpos - pos) & (RING - 1); }      /* ficou para tras */
    n = lead < LEAD ? (int)(LEAD - lead) & ~31 : 0;
    if (n > (int)(RING - a_wpos)) n = (int)(RING - a_wpos);
    if (!n) return;
    for (i = 0; i < n; i += SND_BLOCK) snd_make(a_buf[0] + i, a_buf[1] + i);
    spu_memload_sq(a_mem[0] + a_wpos * 2, a_buf[0], n * 2); spu_memload_sq(a_mem[1] + a_wpos * 2, a_buf[1], n * 2);
    if (!a_wpos) for (i = 0; i < 2; i++) spu_memload_sq(a_mem[i] + RING * 2, a_buf[i], FOLGA);
    a_wpos = (a_wpos + n) & (RING - 1);
}

#include "cfgtela.h"
static void load(void *p, u32 sec, u32 n, const char *what, u32 done, u32 all) {
    u32 i, k;
    text(300, "SEGURE START PARA CONFIGURAR (MVS / AES)");
    for (i = 0; i < n; i += k) {
        char t[48];
        k = n - i > 128 ? 128 : n - i;
        if (!rd((u8 *)p + i * 2048, sec + i, k)) stop("ERRO DE LEITURA DO DISCO", what);
        if (cfg_pad() & CONT_START) cfg_ask = 1;
        snprintf(t, sizeof t, "CARREGANDO %3lu%%", (unsigned long)((done + i + k) * 100 / all)); text(240, t);
    }
}

/* ---- ritmo: um quadro por varredura, com o minimo de atraso ----
 * no comeco da varredura le o controle, roda o jogo e entrega a imagem; se o PowerVR termina antes da proxima varredura, ela aparece ja nela.
 * Se nao termina, fica uma imagem na fila e o atraso sobe um quadro, sem perder o ritmo. Quando volta a sobrar tempo, um quadro deixa de ser
 * desenhado e a fila esvazia */
static volatile u32 vb_n; static volatile uint64_t vb_us;
static void on_vb(uint32_t c, void *d) { (void)c; (void)d; vb_n++; vb_us = timer_us_gettime64(); genwait_wake_all((void *)&vb_n); }
static u32 since_vb(void) { return (u32)(timer_us_gettime64() - vb_us); }
static void pace(void) {
    static u32 next; int f = irq_disable();
    if ((s32)(vb_n - next) > 2) next = vb_n;                /* atrasou demais: nao tenta recuperar tudo */
    while ((s32)(vb_n - next) < 0) if (genwait_wait((void *)&vb_n, "varredura", 100) < 0) break;
    next++; irq_restore(f);
    while (maple_dma_in_progress() && since_vb() < 2500);   /* a leitura do controle comeca na varredura e leva perto de 1 ms */
}
static int queued, skip_one;                                /* imagem na fila; pular o desenho do proximo quadro */
static void queue_check(u32 end) {                          /* end: quando a imagem foi entregue, contado da varredura (us) */
    static u32 calm, need = 90, since = 0; pvr_stats_t st; u32 t = since_vb();
    while (pvr_check_ready() && since_vb() - t < 600);       /* o aviso de que a lista chegou inteira demora um pouco */
    queued = pvr_check_ready() != 0; since++;
    if (!queued) { calm = 0; if (since > 1200) need = 90; return; }
    if (pvr_get_stats(&st) == 0) end += (u32)(st.rnd_last_time / 1000);
    if (end > 13500) { calm = 0; return; }
    if (++calm < need) return;
    calm = 0; skip_one = 1; if (since < 600 && need < 1800) need *= 2; since = 0;
}
int main(int argc, char **argv) {
    u8 *prog, *bios, *fix, *m1; u32 all, i; int nat, av;
    pvr_init_params_t pp = { .opb_sizes = { PVR_BINSIZE_8, PVR_BINSIZE_0, PVR_BINSIZE_0, PVR_BINSIZE_0, PVR_BINSIZE_32 }, .vertex_buf_size = 320 * 1024, .opb_overflow_count = 12 };
    (void)argc; (void)argv;
    vid_set_mode(DM_640x480, PM_RGB565); screen(0); bfont_set_encoding(BFONT_CODE_ISO8859_1);
    text(180, "BLAZING STAR - " VERSAO);
    vmu_logos();
    cdrom_reinit(); cfg_load();
    if (!rd(sector, 0, 1)) stop("ERRO DE LEITURA DO DISCO", "CABECALHO");
    memcpy(&dat, sector, sizeof dat);
    if (memcmp(dat.id, "BLZDC1", 6)) stop("DADOS DO DISCO NAO ENCONTRADOS", "BLAZSTAR.DAT");
    all = dat.gfx - 1 + 256 + 32;
    prog = memalign(32, NEO_PROM); bios = memalign(32, 0x20000); fix = memalign(32, (dat.gfx - dat.fix) * 2048);
    slot_of = malloc(0x8000 * 2); stage = memalign(32, ST * 2048);
    blank = memalign(32, 0x10000);
    if (!prog || !bios || !fix || !slot_of || !stage || !blank) stop("FALTOU MEMORIA", "");
    load(prog, dat.prog, NEO_PROM / 2048, "PROGRAMA", 0, all);
    load(fix, dat.fix, dat.gfx - dat.fix, "LETRAS", dat.fix - 1, all);
    for (i = 0; i < 0xa0000 / 32; i++) { const u32 *q = (const u32 *)(fix + i * 32); int b = !(q[0] | q[1] | q[2] | q[3] | q[4] | q[5] | q[6] | q[7]), k = i >= 0x4000; if (b) fix_blank[k][(i & 0x3fff) >> 3] |= 1 << (i & 7); }
    m1 = memalign(32, 0x80000); if (!m1) stop("FALTOU MEMORIA", "SOM");
    load(m1, dat.m1, 256, "SOM", dat.gfx - 1, all);
    load(blank, dat.blank, 32, "GRAFICOS", dat.gfx - 1 + 256, all);
    memset(anch, 0xff, sizeof anch);
    rot = memalign(32, 16 * 2048); if (!rot) stop("FALTOU MEMORIA", "ROTEIRO");
    load(rot, dat.lst, 16, "ROTEIRO", dat.gfx - 1 + 256, all);

    if (cfg_ask || !cfg_ok) cfg_screen();
    if (!rd(bios, dat.bios + (cfg_aes * 3 + cfg_region) * 64, 64)) stop("ERRO DE LEITURA DO DISCO", "BIOS");
    neo_aes = cfg_aes;
    vid_set_mode(DM_320x240, PM_RGB565);
    pvr_init(&pp); pvr_set_pal_format(PVR_PAL_ARGB1555); pvr_set_bg_color(0, 0, 0);
    { pvr_ptr_t f = pvr_mem_malloc(0xa0000); pvr_txr_load(fix, f, 0xa0000); fix_base = (u32)f & 0x7fffff; bfix_base = fix_base + 0x80000; }
    free(fix);
    dir_n = ND; dir_base = (u32)pvr_mem_malloc(ND * 512) & 0x7fffff; dir_init();
    av = (int)pvr_mem_available() - 4096; nslots = av / 2048 > MAXSLOT ? MAXSLOT : av / 2048;
    { pvr_ptr_t f = pvr_mem_malloc(nslots * 2048); if (!f) { nslots -= 64; f = pvr_mem_malloc(nslots * 2048); } if (!f) stop("FALTOU MEMORIA DE VIDEO", ""); tex_base = (u32)f & 0x7fffff; }
    memset(slot_of, 0xff, 0x8000 * 2); memset(block_in, 0xff, sizeof block_in);
    /* o que sobrar de memoria, menos 256 KB de folga, guarda amostras (ate 4 MB) */
    memset(pg_slot, 0xff, sizeof pg_slot); memset(pg_in, 0xff, sizeof pg_in);
    { void *spare = malloc(256 * 1024); for (npg = MAXPG; npg >= 64 && !(pg_mem = memalign(32, npg << SND_PAGE)); npg -= 16); free(spare); if (!pg_mem) stop("FALTOU MEMORIA", "AMOSTRAS"); }
    header(&h16, 16, 16, PVR_TXRFMT_PAL4BPP, PVR_LIST_PT_POLY); header(&h8, 8, 8, PVR_TXRFMT_PAL4BPP, PVR_LIST_PT_POLY);
    { pvr_sprite_cxt_t c; pvr_sprite_cxt_col(&c, PVR_LIST_OP_POLY); c.gen.culling = PVR_CULLING_NONE; pvr_sprite_compile(&hback, &c); }
    pvr_set_pal_entry(63 * 16, 0); pvr_set_pal_entry(63 * 16 + 1, 0xffe0); for (i = 2; i < 16; i++) pvr_set_pal_entry(63 * 16 + i, 0);      /* letras da BIOS: 1 letra, 2 fundo */
    strcpy(infos, "BLAZING STAR " VERSAO);
    { kthread_t *t = thd_create(1, loader, 0); if (t) thd_set_prio(t, PRIO_DEFAULT - 1); }
    { kthread_t *t = thd_create(1, guard, 0); if (t) thd_set_prio(t, PRIO_DEFAULT - 2); }
    snd_reset(m1); neo_sound = snd_command; audio_init();
    vblank_handler_add(on_vb, 0);
    neo_vblank = on_vblank; nat = neo_init(prog, bios);
    {
        uint64_t t0 = timer_us_gettime64(), a, b, c, e, f; u32 emu = 0, snd = 0, drw = 0, worst = 0, nf = 0; int stuck = 0;
        for (;;) {
            int late, sounded = 0, drawn = 0; u32 end;
            pace();
            pads();
            beat++; where = 1; a = timer_us_gettime64(); neo_frame(); b = timer_us_gettime64();
            where = 2;
            /* (100 ms sem o chip de video terminar: se repete, ele parou; diz em que quadro e com quantas pecas) */
            if (pvr_wait_ready() < 0) { if (++stuck > 20) { char t[64]; snprintf(t, sizeof t, "QUADRO %lu PECAS %d LETRAS %d", (unsigned long)neo.frame, ntiles, nfix); stop("O CHIP DE VIDEO PAROU", t); } } else stuck = 0;
            /* o som normalmente fica para depois, enquanto o PowerVR desenha. Se faltam pedacos da imagem, ele vem antes, e ainda se espera um pouco pelo disco */
            c = e = b; where = 3; uploads(); late = lacks(&shots[cur]);
            if (late) {
                where = 7; c = timer_us_gettime64(); audio(); e = timer_us_gettime64(); sounded = 1; where = 3;
                for (uploads(); lacks(&shots[cur]) && since_vb() < 10000; uploads()) thd_sleep(1);
            }
            if (skip_one) skip_one = 0;
            else {
            if (have && held < HOLD && lacks(&shots[cur])) { held++; s_hold++; draw(&shots[cur ^ 1]); }
            else { if (!lacks(&shots[cur])) held = 0; draw(&shots[cur]); cur ^= 1; have = 1; }
            drawn = 1; }
            f = timer_us_gettime64(); end = since_vb();
            if (!sounded) { where = 7; c = f; audio(); e = timer_us_gettime64(); }
            if (drawn) queue_check(end);
            ahead();
            { u32 x = (u32)(b - a), y = (u32)(e - c), w = (u32)(f - b) - (sounded ? y : 0); emu += x; snd += y; drw += w; if (x + y + w > worst) worst = x + y + w; }
            now_f++;
            if (++nf == 60) {
                uint64_t t = timer_us_gettime64(); u32 fps = (u32)(600000000ull / (t - t0)); drw -= t_wait;
#define MS(v) (unsigned long)((v) / 60000), (unsigned long)((v) / 6000 % 10)
                /* FPS; em ms: jogo, som, desenho (e a espera do PowerVR), pior quadro; leituras do disco, quadros segurados e quadros entre o controle e a tela (L) */
                snprintf(infos, sizeof infos, "%lu.%lu J%lu.%lu S%lu.%lu V%lu.%lu+%lu.%lu P%lu D%lu H%lu L%d%s", (unsigned long)fps / 10, (unsigned long)fps % 10, MS(emu), MS(snd), MS(drw), MS(t_wait),
                         (unsigned long)worst / 1000, (unsigned long)s_reads, (unsigned long)s_hold, queued ? 2 : 1, s_err ? "E" : s_palover ? "C" : !a_ok ? "M" : nat ? "" : "N");
                t0 = t; emu = snd = drw = worst = nf = 0; t_wait = 0; s_reads = s_hold = 0; s_palover = 0; snd_waits = 0;
            }
        }
    }
    return 0;
}
