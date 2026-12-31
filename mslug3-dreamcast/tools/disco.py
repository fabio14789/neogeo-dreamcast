#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""Partes do disco que nao dependem do jogo:  disco.py PASTA_DO_KOS SAIDA
IP.BIN sai do modelo do makeip, que vem com o KallistiOS (BSD). As faixas 1 (dados vazios) e 2 (silencio) sao geradas aqui:
o console so usa a area de alta densidade, a partir da faixa 3."""
import sys, os, re
K, O = sys.argv[1:3]; p = os.path.join(K, 'utils/makeip/src/iptmpl.h')
if not os.path.exists(p): sys.exit('nao achei %s: o KallistiOS esta completo?' % p)
ip = bytearray(int(x, 16) for x in re.findall(r'0x([0-9a-fA-F]{1,2})\b', open(p, errors='replace').read()))
if len(ip) != 0x8000: sys.exit('iptmpl.h com tamanho inesperado: %d' % len(ip))
campos = [('SEGA SEGAKATANA', 16), ('SEGA ENTERPRISES', 16), ('2BF2 GD-ROM1/1', 16), ('JUE     0619810', 16), ('T-00000   V1.000', 16),
          ('20261201', 16), ('1ST_READ.BIN', 16), ('HOMEBREW', 16), ('NEO GEO', 128)]
ip[:0x100] = b''.join(t.encode().ljust(n) for t, n in campos)          # o mkdisc.py troca o nome e o numero e refaz a soma
os.makedirs(O, exist_ok=True); w = lambda n, d: open(os.path.join(O, n), 'wb').write(d)
w('IP.BIN', ip); w('track01.iso', bytes(300 * 2048)); w('track02.raw', bytes(526 * 2352))
