# Metal Slug 5 no Dreamcast

Port do jogo de Neo Geo para o Dreamcast, em GDI (GDEMU). Este repositorio traz so o codigo: **a ROM e a BIOS nao acompanham**; cada um usa as suas.

**Para compilar:** ponha a ROM e a BIOS em `roms/` e rode `bash compilar.sh`. O passo a passo esta no [leia.txt](leia.txt).

## Controles
| Dreamcast | Neo Geo |
|---|---|
| X | A: tiro |
| A | B: pulo; com o direcional para baixo, desliza (a pe) ou sai do tanque |
| B | C: granada; no tanque, canhao |
| Y | D: no tanque, Metal Slug Attack: joga o tanque no inimigo (perde o tanque) |
| Gatilho R | C: granada tambem |
| Gatilho L | ficha |
| Start segurado + gatilho R | mostra ou esconde os numeros |
| Start+A+B+X+Y por 1 segundo | volta ao menu do Dreamcast |

X, Y, A e B mudam na tela de configuracao.

## Tela de configuracao
Aparece na primeira vez, ou segurando Start enquanto carrega: MVS (ficha) ou AES (menu do jogo), regiao e os botoes.
Fica salvo no VMU (MSLUG5.CFG, 2 blocos). O jogo liga direto na BIOS original escolhida.

## Protecao do cartucho
Programa embaralhado, graficos e programa do som cifrados pelo NEO-CMC50 e amostras pelo NEO-PCM2: abertos em `tools/mkrom.py` e `tools/protecao.py` (metodo e tabelas do MAME, BSD-3-Clause, e do FBNeo). O chip NEO-PVC, que responde durante o jogo, esta em `src/neo.c`.

## Creditos e licencas
- Codigo: GPL-3.0 (`LICENSE`).
- O comportamento da placa segue o neogecomp (Tommy McLeroy, GPL-3.0) e o neogeorecomp (sp00nznet, MIT).
- Tabelas do YM2610: ymfm, de Aaron Giles (BSD-3-Clause, `LICENSE-ymfm.txt`). Protecoes dos cartuchos: metodo e tabelas do MAME (BSD-3-Clause, `LICENSE-mame.txt`).
- Compilado com o KallistiOS.

O jogo, os nomes e as marcas sao dos seus donos. Projeto de fas, sem ligacao com a SNK nem com a SEGA.
