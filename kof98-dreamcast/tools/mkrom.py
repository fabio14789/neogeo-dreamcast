#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""Pasta rom do KOF 98 (NGM-2420, a original do fliperama) a partir do kof98.7z aberto:  mkrom.py PASTA_KOF98 ROM"""
import sys, os
import numpy as np
D, O = sys.argv[1:3]; rd = lambda n: np.fromfile(os.path.join(D, n), 'u1'); w = lambda n, x: x.tofile(os.path.join(O, n)); M = 1 << 20
# o primeiro mega do programa vem embaralhado (protecao do cartucho); o p2 e normal
p = rd('242-p1.p1'); i = np.arange(M); j = i.copy()
for m, v, eq, x in ((0xfc, 0, 1, 0x100), (0xc0000, 0x80000, 0, 0x100), (0xc0008, 0x80008, 1, 0x100), (0xc00fe, 0x80000, 1, 0x100), (0xc0002, 0x80002, 1, 0x100), (2, 2, 1, 0x100002), (8, 8, 1, 0x100002)):
    j ^= np.where(((i & m) == v) == bool(eq), x, 0)
q = p[j]; q[:0x800] = p[:0x800]
w('p1.bin', np.concatenate([q, rd('242-p2.sp2')]))
gfx = np.zeros(64 * M, 'u1')
for a, b, at in (('242-c1.c1', '242-c2.c2', 0), ('242-c3.c3', '242-c4.c4', 16 * M), ('242-c5.c5', '242-c6.c6', 32 * M), ('242-c7.c7', '242-c8.c8', 48 * M)):
    sp = np.stack([rd(a), rd(b)], 1).reshape(-1, 4, 8, 4); t = np.zeros((len(sp), 16, 8), 'u1')
    for y0, x0, q in ((0, 2, 0), (1, 2, 1), (0, 0, 2), (1, 0, 3)):
        s = sp[:, q]
        for x in range(8): t[:, y0 * 8:y0 * 8 + 8, x0 * 2 + (x >> 1)] |= ((s[..., 0] >> x & 1) | (s[..., 2] >> x & 1) << 1 | (s[..., 1] >> x & 1) << 2 | (s[..., 3] >> x & 1) << 3) << (4 * (x & 1))
    t = t.reshape(-1); gfx[at:at + len(t)] = t
w('c1.bin', gfx)
w('s2.bin', np.concatenate([rd('242-s1.s1')] * 4)); w('m1.bin', np.concatenate([rd('242-m1.m1')] * 2))
w('v1.bin', np.concatenate([rd('242-v1.v1'), rd('242-v2.v2'), rd('242-v3.v3'), rd('242-v4.v4')]))
