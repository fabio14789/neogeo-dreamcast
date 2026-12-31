#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""Pasta rom do SVC Chaos Super Plus (svcsplus) a partir do svc.7z ou do svcsplus.7z aberto:  mkrom.py PASTA_DO_JOGO ROM
A ordem das linhas trocadas dos cartuchos segue o MAME (prot_misc.cpp, BSD-3-Clause) e o neogecomp."""
import sys, os
import numpy as np
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import protecao
D, O = sys.argv[1:3]
rd = lambda n: np.fromfile(os.path.join(D, n), 'u1')
def lines(n, bits):
    a = np.arange(n, dtype=np.uint32); r = np.zeros(n, np.uint32)
    for b in bits: r = r << 1 | (a >> b & 1)
    return r
M = 0x100000
def put(p, at, w): p[at], p[at + 1] = w & 255, w >> 8          # palavras little-endian
f = np.concatenate([rd('svc-p1sp.bin'), rd('svc-p2sp.bin')]); s = rd('svc-s1sp.bin')
k = lines(65536, (1, 9, 10, 12, 11, 13, 14, 5, 4, 2, 8, 7, 3, 6, 15, 0)); p = f.reshape(-1, 65536)[:, k].reshape(8, M)[[6, 7, 1, 2, 3, 4, 5, 0]].reshape(-1).copy()
for a, w in ((0x9e90, 0xf), (0x9e92, 0xc9c0), (0xa10c, 0x4eb9), (0xa10e, 0xe), (0xa110, 0x9750)): put(p, a, w)
s = (s & 0xde) | (s & 1) << 5 | (s >> 5 & 1)
assert bytes(p[0x100:0x108].reshape(-1, 2)[:, ::-1].reshape(-1))[:7] == b'NEO-GEO', 'programa nao abriu'
# graficos: as linhas do numero do ladrilho e os planos -> 4 bits por ponto
c = [rd('svc-c%d.bin' % i) for i in range(1, 9)]
sp = np.concatenate([np.stack([c[i], c[i + 1]], 1).reshape(-1) for i in (0, 2, 4, 6)]).reshape(-1, 16, 128)
order = [0, 1, 0, 1, 2, 3, 2, 3, 3, 4, 3, 4, 4, 5, 4, 5]; L = [(2, 1, 0, 3), (1, 0, 3, 2), (0, 3, 2, 1), (3, 2, 1, 0), (0, 1, 2, 3), (1, 2, 0, 3)]
row = (np.arange(len(sp)) * 16 >> 8) & 15
for r in range(16): i = row == r; sp[i] = sp[i][:, lines(16, L[order[r]])]
sp = sp.reshape(-1, 4, 8, 4)                       # quadrantes (dir. cima, dir. baixo, esq. cima, esq. baixo), linha, plano 0 2 1 3
out = np.zeros((len(sp), 16, 8), 'u1')
for y0, x0, q in ((0, 2, 0), (1, 2, 1), (0, 0, 2), (1, 0, 3)):
    b = sp[:, q]
    for x in range(8): out[:, y0 * 8:y0 * 8 + 8, x0 * 2 + (x >> 1)] |= ((b[..., 0] >> x & 1) | (b[..., 2] >> x & 1) << 1 | (b[..., 1] >> x & 1) << 2 | (b[..., 3] >> x & 1) << 3) << (4 * (x & 1))
# o som e o original da SNK (do svc): no cartucho pirata o programa do som e outro e as amostras tem 2 bytes estragados
m = protecao.som(rd('269-m1.m1'))
v = protecao.amostras(np.concatenate([rd('269-v1.v1'), rd('269-v2.v2')]), 0xffac28, 0xc2000, (0xc3, 0xfd, 0x81, 0xac, 0x6d, 0xe7, 0xbf, 0x9e))
os.makedirs(O, exist_ok=True)
for n, x in (('p1', p), ('s2', np.concatenate([s] * 4)), ('c1', out.reshape(-1)), ('v1', v), ('m1', m)): x.tofile(os.path.join(O, n + '.bin'))
