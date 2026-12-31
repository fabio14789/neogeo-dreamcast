# Metal Slug X no Dreamcast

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
Fica salvo no VMU (MSLUGX.CFG, 2 blocos). O jogo liga direto na BIOS original escolhida.

## Protecao do cartucho
O cartucho tem um chip que devolve, bit a bit, uma tabela do proprio programa: esta em `src/neo.c` (NEO_MSX), com as regras do FBNeo e do MAME. Graficos e som nao sao cifrados.

## Creditos e licencas
- Codigo: GPL-3.0 (`LICENSE`).
- O comportamento da placa segue o neogecomp (Tommy McLeroy, GPL-3.0) e o neogeorecomp (sp00nznet, MIT).
- Tabelas do YM2610: ymfm, de Aaron Giles (BSD-3-Clause, `LICENSE-ymfm.txt`). Protecoes dos cartuchos: metodo e tabelas do MAME (BSD-3-Clause, `LICENSE-mame.txt`).
- Compilado com o KallistiOS.

O jogo, os nomes e as marcas sao dos seus donos. Projeto de fas, sem ligacao com a SNK nem com a SEGA.
