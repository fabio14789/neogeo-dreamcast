#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""Pasta rom do World Heroes a partir do wh1.7z aberto:  mkrom.py PASTA_WH1 ROM"""
import sys, os
import numpy as np
D, O = sys.argv[1:3]; rd = lambda n: np.fromfile(os.path.join(D, n), 'u1'); w = lambda n, x: x.tofile(os.path.join(O, n)); M = 1 << 20; out = []
w('p1.bin', np.concatenate([rd('053-epr.p1'), rd('053-epr.p2')]))
for i in (1, 3):
    sp = np.stack([rd('053-c%d.c%d' % (i, i)), rd('053-c%d.c%d' % (i + 1, i + 1))], 1).reshape(-1, 4, 8, 4); t = np.zeros((len(sp), 16, 8), 'u1')
    for y0, x0, q in ((0, 2, 0), (1, 2, 1), (0, 0, 2), (1, 0, 3)):
        b = sp[:, q]
        for x in range(8): t[:, y0 * 8:y0 * 8 + 8, x0 * 2 + (x >> 1)] |= ((b[..., 0] >> x & 1) | (b[..., 2] >> x & 1) << 1 | (b[..., 1] >> x & 1) << 2 | (b[..., 3] >> x & 1) << 3) << (4 * (x & 1))
    out.append(t.reshape(-1))
w('c1.bin', np.concatenate([out[0][:2 * M], out[1], out[0][2 * M:], np.zeros(2 * M, 'u1')]))     # 6 MB e 2 vazios
w('s2.bin', np.concatenate([rd('053-s1.s1')] * 4)); w('m1.bin', np.concatenate([rd('053-m1.m1')] * 4))
w('v1.bin', np.concatenate([rd('053-v2.v2'), rd('053-v4.v4')]))
