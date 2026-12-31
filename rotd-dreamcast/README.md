# Rage of the Dragons no Dreamcast

Port do jogo de Neo Geo para o Dreamcast, em GDI (GDEMU). Este repositorio traz so o codigo: **a ROM e a BIOS nao acompanham**; cada um usa as suas.

**Para compilar:** ponha a ROM e a BIOS em `roms/` e rode `bash compilar.sh`. O passo a passo esta no [leia.txt](leia.txt).

## Controles
| Dreamcast | Neo Geo |
|---|---|
| X, Y, A, B | A, B, C, D (muda na tela de configuracao) |
| Gatilho R | B+C (troca de parceiro) |
| Gatilho L | ficha |
| Start segurado + gatilho R | mostra ou esconde os numeros |
| Start+A+B+X+Y por 1 segundo | volta ao menu do Dreamcast |

## Tela de configuracao
Aparece na primeira vez, ou segurando Start enquanto carrega: MVS (ficha) ou AES (menu do jogo), regiao e o golpe de X, Y, A e B.
Fica salvo no VMU (RAGEDRAG.CFG, 2 blocos). O jogo liga direto na BIOS original escolhida.

## Novidades deste jogo
- Ele soma o proprio programa na partida (06E5EE) e reinicia se algo mudou: `m68k_sum` em `src/m68k.c` soma os valores do cartucho.
- Usa ate 96 paletas; as que nao cabem no PowerVR viram textura de 16 bits (`dir_tex`).

- **Teste 3:** tique no som. Na volta da memoria de som, cada canal lia uma amostra que nao era dele; agora ha uma folga com copia do comeco (FOLGA em `src/main_dc.c`).
- A tela "Parental Advisory Warning" e do jogo e so aparece na regiao EUA.

## Creditos e licencas
- Codigo: GPL-3.0 (`LICENSE`).
- O comportamento da placa segue o neogecomp (Tommy McLeroy, GPL-3.0) e o neogeorecomp (sp00nznet, MIT).
- Tabelas do YM2610: ymfm, de Aaron Giles (BSD-3-Clause, `LICENSE-ymfm.txt`). Protecoes dos cartuchos: metodo e tabelas do MAME (BSD-3-Clause, `LICENSE-mame.txt`).
- Compilado com o KallistiOS.

O jogo, os nomes e as marcas sao dos seus donos. Projeto de fas, sem ligacao com a SNK nem com a SEGA.
