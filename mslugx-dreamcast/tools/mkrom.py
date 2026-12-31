#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""Pasta rom do Metal Slug X (NGM-2500, a original do fliperama) a partir do mslugx.7z aberto:  mkrom.py PASTA_MSLUGX ROM"""
import sys, os
import numpy as np
D, O = sys.argv[1:3]; rd = lambda n: np.fromfile(os.path.join(D, n), 'u1'); w = lambda n, x: x.tofile(os.path.join(O, n)); M = 1 << 20
w('p1.bin', np.concatenate([rd('250-p1.p1'), rd('250-p2.ep1')]))
gfx = np.zeros(64 * M, 'u1')
for a, b, at in (('250-c1.c1', '250-c2.c2', 0), ('250-c3.c3', '250-c4.c4', 16 * M), ('250-c5.c5', '250-c6.c6', 32 * M)):
    sp = np.stack([rd(a), rd(b)], 1).reshape(-1, 4, 8, 4); t = np.zeros((len(sp), 16, 8), 'u1')
    for y0, x0, q in ((0, 2, 0), (1, 2, 1), (0, 0, 2), (1, 0, 3)):
        s = sp[:, q]
        for x in range(8): t[:, y0 * 8:y0 * 8 + 8, x0 * 2 + (x >> 1)] |= ((s[..., 0] >> x & 1) | (s[..., 2] >> x & 1) << 1 | (s[..., 1] >> x & 1) << 2 | (s[..., 3] >> x & 1) << 3) << (4 * (x & 1))
    t = t.reshape(-1); gfx[at:at + len(t)] = t
w('c1.bin', gfx)
w('s2.bin', np.concatenate([rd('250-s1.s1')] * 4)); w('m1.bin', np.concatenate([rd('250-m1.m1')] * 4))
w('v1.bin', np.concatenate([rd('250-v%d.v%d' % (i, i)) for i in (1, 2, 3)] + [np.zeros(6 * M, 'u1')]))
