#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""Pasta rom do Kizuna Encounter (NGM-216, a original do fliperama) a partir do kizuna.7z aberto:  mkrom.py PASTA ROM"""
import sys, os
import numpy as np
D, O = sys.argv[1:3]; rd = lambda n: np.fromfile(os.path.join(D, n), 'u1'); w = lambda n, x: x.tofile(os.path.join(O, n)); M = 1 << 20
p = np.zeros(2 * M, 'u1')
for n, at in [('216-p1.p1', 0)]:
    d = rd(n); p[at * M:at * M + len(d)] = d
p = np.concatenate([p[M:], p[:M]])       # as duas metades vem trocadas
w('p1.bin', p)
raw = np.zeros(32 * M, 'u1')
for a, b, at in [('059-c1.c1', '059-c2.c2', 0), ('216-c3.c3', '216-c4.c4', 8), ('059-c5.c5', '059-c6.c6', 16), ('059-c7.c7', '059-c8.c8', 24)]:
    c = np.stack([rd(a), rd(b)], 1).reshape(-1); raw[at * M:at * M + len(c)] = c
sp = raw.reshape(-1, 4, 8, 4); t = np.zeros((len(sp), 16, 8), 'u1')
for y0, x0, q in ((0, 2, 0), (1, 2, 1), (0, 0, 2), (1, 0, 3)):
    s = sp[:, q]
    for x in range(8): t[:, y0 * 8:y0 * 8 + 8, x0 * 2 + (x >> 1)] |= ((s[..., 0] >> x & 1) | (s[..., 2] >> x & 1) << 1 | (s[..., 1] >> x & 1) << 2 | (s[..., 3] >> x & 1) << 3) << (4 * (x & 1))
w('c1.bin', t)
w('s2.bin', np.concatenate([rd('216-s1.s1')] * 4)); w('m1.bin', np.tile(rd('216-m1.m1'), 4)[:M // 2])
w('v1.bin', np.concatenate([rd(n) for n in ['059-v1.v1', '216-v2.v2', '059-v3.v3', '216-v4.v4']] + [np.zeros(0, 'u1')]))
