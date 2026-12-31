# SVC Chaos Super Plus no Dreamcast

Port do jogo de Neo Geo para o Dreamcast, em GDI (GDEMU). Este repositorio traz so o codigo: **a ROM e a BIOS nao acompanham**; cada um usa as suas.

**Para compilar:** ponha a ROM e a BIOS em `roms/` e rode `bash compilar.sh`. O passo a passo esta no [leia.txt](leia.txt).

## Controles
| Dreamcast | Neo Geo |
|---|---|
| X, Y, A, B | A, B, C, D (soco fraco, chute fraco, soco forte, chute forte; muda na tela de configuracao) |
| Gatilho L | ficha |
| Start | start |
| Gatilho R | A+B (soco fraco + chute fraco) |
| Start segurado + gatilho R | mostra ou esconde os numeros |
| Start+A+B+X+Y por 1 segundo | volta ao menu do Dreamcast |

## Tela de configuracao
Aparece na primeira vez, ou segurando Start enquanto carrega: MVS (ficha) ou AES (menu do jogo), regiao e o golpe de X, Y, A e B.
Fica salvo no VMU (SVCPLUS.CFG, 2 blocos). O jogo liga direto na BIOS original escolhida.

## Os numeros na tela
`FPS` quadros por segundo (o alvo e perto de 60) · `J` tempo do jogo em ms · `V` tempo do desenho em ms ·
`P` pior quadro em ms (acima de 16,6 atrasa) · `D` leituras do disco no segundo · `F` ladrilhos que ainda nao tinham chegado.
No fim da linha: `E!` erro de leitura, `C` faltaram cores, `N0` sem o codigo convertido.

## Creditos e licencas
- Codigo: GPL-3.0 (`LICENSE`).
- O comportamento da placa segue o neogecomp (Tommy McLeroy, GPL-3.0) e o neogeorecomp (sp00nznet, MIT).
- Tabelas do YM2610: ymfm, de Aaron Giles (BSD-3-Clause, `LICENSE-ymfm.txt`). Protecoes dos cartuchos: metodo e tabelas do MAME (BSD-3-Clause, `LICENSE-mame.txt`).
- Compilado com o KallistiOS.

O jogo, os nomes e as marcas sao dos seus donos. Projeto de fas, sem ligacao com a SNK nem com a SEGA.
