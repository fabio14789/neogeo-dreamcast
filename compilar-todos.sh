#!/bin/bash
# SPDX-License-Identifier: GPL-3.0-only
# Compila todos os jogos que tiverem ROM; o resultado de cada um fica em registro/JOGO.txt.
cd "$(dirname "$(readlink -f "$0")")" || exit 1
mkdir -p registro
for d in *-dreamcast; do
  [ -f "$d/compilar.sh" ] || continue
  if bash "$d/compilar.sh" > "registro/$d.txt" 2>&1; then echo "ok      $d"; else echo "FALHOU  $d  (veja registro/$d.txt)"; fi
done
