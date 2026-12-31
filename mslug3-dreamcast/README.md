# Metal Slug 3 no Dreamcast

Port do jogo de Neo Geo para o Dreamcast, em GDI (GDEMU). Este repositorio traz so o codigo: **a ROM e a BIOS nao acompanham**; cada um usa as suas.

**Para compilar:** ponha a ROM e a BIOS em `roms/` e rode `bash compilar.sh`. O passo a passo esta no [leia.txt](leia.txt).

## Controles
| Dreamcast | Neo Geo |
|---|---|
| X | A: tiro |
| A | B: pulo (com o direcional para baixo, sai do tanque) |
| B | C: granada; no tanque, canhao |
| Y | D: sem funcao no jogo |
| Gatilho R | C: granada tambem |
| X+A juntos | A+B: no tanque, Metal Slug Attack (perde o tanque) |
| Gatilho L | ficha |
| Start segurado + gatilho R | mostra ou esconde os numeros |
| Start+A+B+X+Y por 1 segundo | volta ao menu do Dreamcast |

X, Y, A e B mudam na tela de configuracao.

## Tela de configuracao
Aparece na primeira vez, ou segurando Start enquanto carrega: MVS (ficha) ou AES (menu do jogo), regiao e os botoes.
Fica salvo no VMU (MSLUG3.CFG, 2 blocos). O jogo liga direto na BIOS original escolhida.

## Protecao do cartucho
Programa embaralhado e bancos do chip NEO-SMA (verde), graficos cifrados pelo NEO-CMC42: abertos em `tools/mkrom.py` e `tools/protecao.py` (metodo e tabelas do MAME, BSD-3-Clause). O chip que responde durante o jogo esta em `src/neo.c` (NEO_SMA) e a troca de banco das letras por linha em `src/tiles.c` (NEO_FIXLIN).

## Creditos e licencas
- Codigo: GPL-3.0 (`LICENSE`).
- O comportamento da placa segue o neogecomp (Tommy McLeroy, GPL-3.0) e o neogeorecomp (sp00nznet, MIT).
- Tabelas do YM2610: ymfm, de Aaron Giles (BSD-3-Clause, `LICENSE-ymfm.txt`). Protecoes dos cartuchos: metodo e tabelas do MAME (BSD-3-Clause, `LICENSE-mame.txt`).
- Compilado com o KallistiOS.

O jogo, os nomes e as marcas sao dos seus donos. Projeto de fas, sem ligacao com a SNK nem com a SEGA.
