#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""Pasta rom do Samurai Shodown V Special (NGM-2720, a original do fliperama) a partir do samsh5sp.7z aberto:  mkrom.py PASTA ROM"""
import sys, os
import numpy as np
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import protecao
D, O = sys.argv[1:3]; rd = lambda n: np.fromfile(os.path.join(D, n), 'u1'); w = lambda n, x: x.tofile(os.path.join(O, n)); M = 1 << 20
p = np.zeros(8 * M, 'u1')
for n, at in [('272-p1.p1', 0), ('272-p2.sp2', 4)]:
    d = rd(n); p[at * M:at * M + len(d)] = d
p = p.reshape(16, -1)[[0, 1, 10, 9, 12, 11, 14, 5, 2, 13, 8, 15, 4, 7, 6, 3]].reshape(-1)      # 16 pedacos de 512 KB fora de ordem
w('p1.bin', p)
raw = np.zeros(64 * M, 'u1')
for a, b, at in [('272-c1.c1', '272-c2.c2', 0), ('272-c3.c3', '272-c4.c4', 16), ('272-c5.c5', '272-c6.c6', 32), ('272-c7.c7', '272-c8.c8', 48)]:
    c = np.stack([rd(a), rd(b)], 1).reshape(-1); raw[at * M:at * M + len(c)] = c
nc = 64 * M; raw[:nc] = protecao.gfx(raw[:nc].copy(), 'kof2000', 0x0d); enc = raw[:nc]     # graficos cifrados pelo CMC50; as letras estao no fim deles
sp = raw.reshape(-1, 4, 8, 4); t = np.zeros((len(sp), 16, 8), 'u1')
for y0, x0, q in ((0, 2, 0), (1, 2, 1), (0, 0, 2), (1, 0, 3)):
    s = sp[:, q]
    for x in range(8): t[:, y0 * 8:y0 * 8 + 8, x0 * 2 + (x >> 1)] |= ((s[..., 0] >> x & 1) | (s[..., 2] >> x & 1) << 1 | (s[..., 1] >> x & 1) << 2 | (s[..., 3] >> x & 1) << 3) << (4 * (x & 1))
w('c1.bin', t)
w('s2.bin', np.concatenate([protecao.fix(enc, 0x20000)] * 4)); w('m1.bin', np.tile(protecao.som(rd('272-m1.m1')), 4)[:M // 2])
w('v1.bin', protecao.amostras(np.concatenate([rd(n) for n in ['272-v1.v1', '272-v2.v2']]), 0xffb440, 0x02000, (0x4b, 0xa4, 0x63, 0x46, 0xf0, 0x91, 0xea, 0x62)))
