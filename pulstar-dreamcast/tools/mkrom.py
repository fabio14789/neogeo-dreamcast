#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""Pasta rom do Pulstar (NGM-089, a original do fliperama) a partir do pulstar.7z aberto:  mkrom.py PASTA ROM"""
import sys, os
import numpy as np
D, O = sys.argv[1:3]; rd = lambda n: np.fromfile(os.path.join(D, n), 'u1'); w = lambda n, x: x.tofile(os.path.join(O, n)); M = 1 << 20
p = np.zeros(3 * M, 'u1')
for n, at in [('089-p1.p1', 0), ('089-p2.sp2', 1)]:
    d = rd(n); p[at * M:at * M + len(d)] = d
w('p1.bin', p)
raw = np.zeros(32 * M, 'u1')
for a, b, at in [('089-c1.c1', '089-c2.c2', 0), ('089-c3.c3', '089-c4.c4', 8), ('089-c5.c5', '089-c6.c6', 16), ('089-c7.c7', '089-c8.c8', 24)]:
    c = np.stack([rd(a), rd(b)], 1).reshape(-1); raw[at * M:at * M + len(c)] = c
sp = raw.reshape(-1, 4, 8, 4); t = np.zeros((len(sp), 16, 8), 'u1')
for y0, x0, q in ((0, 2, 0), (1, 2, 1), (0, 0, 2), (1, 0, 3)):
    s = sp[:, q]
    for x in range(8): t[:, y0 * 8:y0 * 8 + 8, x0 * 2 + (x >> 1)] |= ((s[..., 0] >> x & 1) | (s[..., 2] >> x & 1) << 1 | (s[..., 1] >> x & 1) << 2 | (s[..., 3] >> x & 1) << 3) << (4 * (x & 1))
w('c1.bin', t)
w('s2.bin', np.concatenate([rd('089-s1.s1')] * 4)); w('m1.bin', np.concatenate([rd('089-m1.m1')] * 4))
w('v1.bin', np.concatenate([rd(n) for n in ['089-v1.v1', '089-v2.v2']] + [np.zeros(0, 'u1')]))
