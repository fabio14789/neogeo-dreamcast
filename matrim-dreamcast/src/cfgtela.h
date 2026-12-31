/* ---- MVS ou AES: o disco leva as BIOS originais (3 regioes de cada); a escolha diz qual delas e carregada ---- */
static u8 cfg_region = 1, cfg_aes, cfg_ok, cfg_ask;
static u32 cfg_pad(void) { maple_device_t *d = maple_enum_type(0, MAPLE_FUNC_CONTROLLER); cont_state_t *s = d ? (cont_state_t *)maple_dev_status(d) : 0; return s ? s->buttons : 0; }
static void cfg_keys_set(const u8 *v) {     /* so aceita os 4 golpes, um em cada botao */
    int i, m = 0; for (i = 0; i < 4; i++) if (v[i] < 4) m |= 1 << v[i];
    if (m == 15) memcpy(cfg_key, v, 4);
}
static void cfg_load(void) {
    maple_device_t *d; int i, k, n; void *b;
    for (i = 0; !cfg_ok && (d = maple_enum_type(i, MAPLE_FUNC_MEMCARD)); i++) {
        if (vmufs_read(d, CFG_FILE, &b, &n) < 0) continue;
        for (k = 0; k + 6 <= n; k += 4) if (!memcmp((u8 *)b + k, "NGC1", 4)) { u8 *c = (u8 *)b + k; if (c[4] < 3 && c[5] < 2) { cfg_region = c[4]; cfg_aes = c[5]; cfg_ok = 1; if (c[6] == 0xb1 && k + 11 <= n) cfg_keys_set(c + 7); } break; }
        free(b);
    }
}
static int cfg_save(void) {                 /* 2 blocos; grava no VMU que ja tem o arquivo ou no primeiro com espaco */
    static u8 dado[16] __attribute__((aligned(4))); vmu_pkg_t p; maple_device_t *d, *to = 0; u8 *out; int n, i, r; void *b;
    for (i = 0; !to && (d = maple_enum_type(i, MAPLE_FUNC_MEMCARD)); i++) if (vmufs_read(d, CFG_FILE, &b, &n) == 0) { free(b); to = d; }
    for (i = 0; !to && (d = maple_enum_type(i, MAPLE_FUNC_MEMCARD)); i++) if (vmufs_free_blocks(d) >= 2) to = d;
    if (!to) return -1;
    memcpy(dado, "NGC1", 4); dado[4] = cfg_region; dado[5] = cfg_aes; dado[6] = 0xb1; memcpy(dado + 7, cfg_key, 4);
    memset(&p, 0, sizeof p); strcpy(p.desc_short, CFG_NAME); strcpy(p.desc_long, CFG_NAME " - MVS / AES"); strcpy(p.app_id, "NEOGEO-DC");
    p.icon_cnt = 1; p.data_len = sizeof dado; p.icon_pal[0] = 0xf124; p.icon_pal[1] = 0xffff; p.icon_pal[2] = 0xffb0; p.icon_data = (u8 *)cfg_icon; p.data = dado;
    if (vmu_pkg_build(&p, &out, &n) < 0) return -1;
    r = vmufs_write(to, CFG_FILE, out, n, VMUFS_OVERWRITE); free(out);
    return r;
}
static void cfg_screen(void) {
    static const char *const reg[3] = { "JAPAO ", "EUA   ", "EUROPA" }, *const golpe[4] = { "SOCO FRACO  (A)", "CHUTE FRACO (B)", "SOCO FORTE  (C)", "CHUTE FORTE (D)" };
    static const u8 fabrica[4] = { 0, 1, 2, 3 };
    int line = 0, i; u32 k, old = 0xffffffff; char t[64];
    screen(0); text(40, CFG_NAME " - CONFIGURACAO");
    text(310, "CIMA/BAIXO: ESCOLHE   ESQ/DIR: MUDA"); text(340, "Y: BOTOES DE FABRICA"); text(370, "A: SALVAR E JOGAR");
    for (;;) {
        snprintf(t, sizeof t, "%c MODO:    %s", line == 0 ? '>' : ' ', cfg_aes ? "AES (CONSOLE)   " : "MVS (FLIPERAMA) "); text(85, t);
        snprintf(t, sizeof t, "%c REGIAO:  %s", line == 1 ? '>' : ' ', reg[cfg_region]); text(115, t);
        text(145, cfg_aes ? "  MENU DO JOGO, TREINO E VERSUS, SEM FICHA" : "  COM FICHA (GATILHO L)                   ");
        for (i = 0; i < 4; i++) { snprintf(t, sizeof t, "%c BOTAO %c: %s", line == 2 + i ? '>' : ' ', "XYAB"[i], golpe[cfg_key[i]]); text(185 + i * 28, t); }
        for (;;) { thd_sleep(20); k = cfg_pad(); if (k & ~old) break; old = k; }
        { u32 p = k & ~old; int dir = p & CONT_DPAD_RIGHT ? 1 : p & CONT_DPAD_LEFT ? -1 : 0; old = k;
          if (p & CONT_DPAD_UP) line = (line + 5) % 6; else if (p & CONT_DPAD_DOWN) line = (line + 1) % 6;
          else if (dir && line == 0) cfg_aes ^= 1;
          else if (dir && line == 1) cfg_region = (u8)((cfg_region + 3 + dir) % 3);
          else if (dir) {                   /* o botao que tinha esse golpe fica com o antigo: nunca falta nem repete */
              u8 a = cfg_key[line - 2], b = (u8)((a + 4 + dir) & 3);
              for (i = 0; i < 4; i++) if (cfg_key[i] == b) cfg_key[i] = a;
              cfg_key[line - 2] = b; }
          if (p & CONT_Y) memcpy(cfg_key, fabrica, 4);
          if (p & CONT_A) break; }
    }
    text(420, "SALVANDO NO VMU...            ");
    i = cfg_save(); text(420, i < 0 ? "SEM VMU COM 2 BLOCOS LIVRES: NAO SALVOU" : "SALVO                                  ");
    thd_sleep(i < 0 ? 2500 : 700);
    while (cfg_pad() & CONT_A) thd_sleep(20);
    screen(0); text(180, "INICIANDO...");
}
