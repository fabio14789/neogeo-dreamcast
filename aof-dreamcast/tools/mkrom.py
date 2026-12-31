#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""Pasta rom do Art of Fighting (NGM-044, a original do fliperama) a partir do aof.7z aberto:  mkrom.py PASTA ROM"""
import sys, os
import numpy as np
D, O = sys.argv[1:3]; rd = lambda n: np.fromfile(os.path.join(D, n), 'u1'); w = lambda n, x: x.tofile(os.path.join(O, n)); M = 1 << 20
w('p1.bin', np.concatenate([rd('044-p1.p1'), np.zeros(M // 2, 'u1')]))
raw = np.zeros(8 * M, 'u1')
for a, b, at in [('c1.c1', 'c2.c2', 0), ('c3.c3', 'c4.c4', 4)]:
    c = np.stack([rd('044-' + a), rd('044-' + b)], 1).reshape(-1); raw[at * M:at * M + len(c)] = c
raw[2 * M:4 * M], raw[4 * M:6 * M] = raw[4 * M:6 * M].copy(), raw[2 * M:4 * M].copy()     # neste cartucho o segundo e o terceiro par de megas vem trocados
sp = raw.reshape(-1, 4, 8, 4); t = np.zeros((len(sp), 16, 8), 'u1')
for y0, x0, q in ((0, 2, 0), (1, 2, 1), (0, 0, 2), (1, 0, 3)):
    s = sp[:, q]
    for x in range(8): t[:, y0 * 8:y0 * 8 + 8, x0 * 2 + (x >> 1)] |= ((s[..., 0] >> x & 1) | (s[..., 2] >> x & 1) << 1 | (s[..., 1] >> x & 1) << 2 | (s[..., 3] >> x & 1) << 3) << (4 * (x & 1))
w('c1.bin', t)
w('s2.bin', np.concatenate([rd('044-s1.s1')] * 4)); w('m1.bin', np.concatenate([rd('044-m1.m1')] * 4))
w('v1.bin', np.concatenate([rd('044-' + n) for n in ['v2.v2', 'v4.v4']] + [np.zeros(0 * M, 'u1')]))
