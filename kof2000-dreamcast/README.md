# The King of Fighters 2000 no Dreamcast

Port do jogo de Neo Geo para o Dreamcast, em GDI (GDEMU). Este repositorio traz so o codigo: **a ROM e a BIOS nao acompanham**; cada um usa as suas.

**Para compilar:** ponha a ROM e a BIOS em `roms/` e rode `bash compilar.sh`. O passo a passo esta no [leia.txt](leia.txt).

## Controles
| Dreamcast | Neo Geo |
|---|---|
| X | A: soco fraco |
| Y | B: chute fraco |
| A | C: soco forte |
| B | D: chute forte |
| Gatilho R | B+C: chama o Striker |
| Gatilho L | ficha |
| Start segurado + gatilho R | mostra ou esconde os numeros |
| Start+A+B+X+Y por 1 segundo | volta ao menu do Dreamcast |

X, Y, A e B mudam na tela de configuracao.

## Tela de configuracao
Aparece na primeira vez, ou segurando Start enquanto carrega: MVS (ficha) ou AES (menu do jogo), regiao e os botoes.
Fica salvo no VMU (KOF2000.CFG, 2 blocos). O jogo liga direto na BIOS original escolhida.

## Protecao do cartucho
Programa embaralhado e bancos do chip NEO-SMA e graficos cifrados pelo NEO-CMC50 (e o programa do som tambem): abertos em `tools/protecao.py` (metodo e tabelas do MAME, BSD-3-Clause). O chip que responde durante o jogo esta em `src/neo.c` (NEO_SMA).

## Creditos e licencas
- Codigo: GPL-3.0 (`LICENSE`).
- O comportamento da placa segue o neogecomp (Tommy McLeroy, GPL-3.0) e o neogeorecomp (sp00nznet, MIT).
- Tabelas do YM2610: ymfm, de Aaron Giles (BSD-3-Clause, `LICENSE-ymfm.txt`). Protecoes dos cartuchos: metodo e tabelas do MAME (BSD-3-Clause, `LICENSE-mame.txt`).
- Compilado com o KallistiOS.

O jogo, os nomes e as marcas sao dos seus donos. Projeto de fas, sem ligacao com a SNK nem com a SEGA.
