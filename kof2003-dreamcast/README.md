# KOF 2003 no Dreamcast

Port do jogo de Neo Geo para o Dreamcast, em GDI (GDEMU). Este repositorio traz so o codigo: **a ROM e a BIOS nao acompanham**; cada um usa as suas.

**Para compilar:** ponha a ROM e a BIOS em `roms/` e rode `bash compilar.sh`. O passo a passo esta no [leia.txt](leia.txt).

## Controles
| Dreamcast | Neo Geo |
|---|---|
| X, Y, A, B | A, B, C, D (de fabrica; muda na tela de configuracao) |
| Gatilho R | C+D |
| Gatilho L | ficha |
| Start segurado + gatilho R | mostra ou esconde os numeros |
| Start+A+B+X+Y por 1 segundo | volta ao menu do Dreamcast |

## MVS ou AES
Na primeira vez aparece a tela de configuracao: modo (MVS com ficha, AES com menu do jogo), regiao e o golpe de cada botao X, Y, A e B (vale para os dois controles; os gatilhos nao mudam). A escolha fica no VMU (KOF2003.CFG, 2 blocos).
Sem VMU, a tela aparece toda vez. Para mudar depois, segure Start enquanto carrega.
O jogo liga direto na BIOS original escolhida: MVS (sp-j2, sp-u2 ou sp-s3) ou AES (neo-po ou neo-epo), sem UniBIOS.

## Creditos e licencas
- Codigo: GPL-3.0 (`LICENSE`).
- O comportamento da placa segue o neogecomp (Tommy McLeroy, GPL-3.0) e o neogeorecomp (sp00nznet, MIT).
- Tabelas do YM2610: ymfm, de Aaron Giles (BSD-3-Clause, `LICENSE-ymfm.txt`). Protecoes dos cartuchos: metodo e tabelas do MAME (BSD-3-Clause, `LICENSE-mame.txt`).
- Compilado com o KallistiOS.

O jogo, os nomes e as marcas sao dos seus donos. Projeto de fas, sem ligacao com a SNK nem com a SEGA.
