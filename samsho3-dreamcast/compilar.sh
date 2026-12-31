#!/bin/bash
# SPDX-License-Identifier: GPL-3.0-only
# Compila o jogo:  bash compilar.sh      Recomecar do zero:  bash compilar.sh limpar      Leia o leia.txt antes.
cd "$(dirname "$(readlink -f "$0")")" || exit 1
erro() { echo; echo "ERRO: $*"; echo "Veja a parte ERROS COMUNS do leia.txt."; exit 1; }
[ "$1" = limpar ] && { rm -rf build rom gen/native.c gen/program.bin gen/m68k_ops.c; echo "limpo: a ROM, a BIOS e os discos prontos nao foram mexidos"; exit; }
VAR= OPC= MARCA=
for p in python3 make; do command -v $p >/dev/null || erro "falta o $p:  sudo apt install make python3 python3-numpy"; done
python3 -c 'import numpy' 2>/dev/null || erro "falta o numpy:  sudo apt install python3-numpy"
# KallistiOS: usa o que ja estiver ligado no terminal; senao, o de /opt/toolchains/dc (ou da pasta em DC)
if [ -z "$KOS_BASE" ] || ! command -v kos-cc >/dev/null; then
  DC="${DC:-/opt/toolchains/dc}"
  [ -x "$DC/sh-elf/bin/sh-elf-gcc" ] && [ -f "$DC/kos/environ_base.sh" ] || erro "nao achei o KallistiOS em $DC"
  export KOS_BASE="$DC/kos" KOS_PORTS="$DC/kos-ports" KOS_CC_BASE="$DC/sh-elf" KOS_CC_PREFIX=sh-elf KOS_ARCH=dreamcast KOS_SUBARCH=pristine KOS_CFLAGS="$KOS_CFLAGS_EXTRA" KOS_LDFLAGS="$KOS_LDFLAGS_EXTRA"
  . "$KOS_BASE/environ_base.sh" >/dev/null
fi
command -v kos-cc >/dev/null || erro "o kos-cc nao funciona: confira a instalacao do KallistiOS"
sh-elf-gcc --version >/dev/null 2>&1 || "$KOS_CC_BASE/bin/sh-elf-gcc" --version >/dev/null || erro "o compilador sh-elf-gcc nao roda neste Linux"
set -e
echo "1/4 ROM e BIOS"; [ "$(cat rom/pronta 2>/dev/null)" = "$MARCA" ] && [ -n "$MARCA" ] || [ -f rom/pronta -a -z "$MARCA" ] || python3 tools/preparar.py rom $VAR
echo "2/4 partes comuns do disco"; [ -f build/disco/track02.raw ] || python3 tools/disco.py "$KOS_BASE" build/disco
echo "3/4 programa (o passo mais demorado e o native)"
export PATH="$PATH:$KOS_CC_BASE/bin"
make -j"$(nproc)" ROM=rom $OPC build/1ST_READ.BIN
echo "4/4 dados e disco"; make ROM=rom $OPC
echo; echo "PRONTO. Copie a pasta $(pwd)/${SAIDA:-gdi} para uma pasta numerada do cartao do GDEMU."
