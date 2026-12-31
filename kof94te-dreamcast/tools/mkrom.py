#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""Pasta rom do KOF 94 Team Edit (kof94tea) a partir do kof94hack.zip aberto; o 056-c1.bin, do jogo original, nao entra:  mkrom.py PASTA ROM"""
import sys, os
import numpy as np
D, O = sys.argv[1:3]; rd = lambda n: np.fromfile(os.path.join(D, n), 'u1'); w = lambda n, x: x.tofile(os.path.join(O, n)); M = 1 << 20
p = rd('055-p1.bin'); w('p1.bin', np.concatenate([p[M:], p[:M]]))          # os dois megas vem trocados
gfx = np.zeros(16 * M, 'u1')
for a, b, at in (('055-c1.bin', '055-c2.bin', 0), ('055-c3.bin', '055-c4.bin', 4 * M), ('055-c5.bin', '055-c6.bin', 8 * M), ('055-c7.bin', '055-c8.bin', 12 * M)):
    sp = np.stack([rd(a), rd(b)], 1).reshape(-1, 4, 8, 4); t = np.zeros((len(sp), 16, 8), 'u1')
    for y0, x0, q in ((0, 2, 0), (1, 2, 1), (0, 0, 2), (1, 0, 3)):
        s = sp[:, q]
        for x in range(8): t[:, y0 * 8:y0 * 8 + 8, x0 * 2 + (x >> 1)] |= ((s[..., 0] >> x & 1) | (s[..., 2] >> x & 1) << 1 | (s[..., 1] >> x & 1) << 2 | (s[..., 3] >> x & 1) << 3) << (4 * (x & 1))
    t = t.reshape(-1); gfx[at:at + len(t)] = t
w('c1.bin', gfx)
w('s2.bin', np.concatenate([rd('055-s1.bin')] * 4)); w('m1.bin', np.concatenate([rd('055-m1.bin')] * 4))
w('v1.bin', np.concatenate([rd('055-v1.bin'), rd('055-v2.bin'), rd('055-v3.bin')]))
