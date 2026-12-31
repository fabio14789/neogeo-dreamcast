#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""Pasta rom do KOF 95 Special (kof95sp, hack do GSC2007) a partir do kof95.7z aberto:  mkrom.py PASTA_KOF95 ROM"""
import sys, os
import numpy as np
D, O = sys.argv[1:3]; rd = lambda n: np.fromfile(os.path.join(D, n), 'u1'); w = lambda n, x: x.tofile(os.path.join(O, n)); M = 1 << 20
p = np.concatenate([rd('084-p1sp.p1'), rd('084-p2d.sp2'), rd('084-p3sp.p3')])       # P1, banco 200000 e o codigo extra em 900000
q = p.view('<u2')
for a, b in ((0, M), (2 * M, len(p))):                                # o mesmo acerto que o FBNeo faz (kof95PatchCallback)
    r = q[a // 2:b // 2]; r[r == 0x4e7d] = 0x4e71; r[r == 0x4e7c] = 0x4e75
q[0x1f3a8:0x1f3ab] = (0x2b7c, 0x0003, 0xe7fa); w('p1.bin', p)
gfx = np.zeros(32 * M, 'u1')           # 26 MB, com um buraco
for a, b, at in (('084-c1.c1', '084-c2.c2', 0), ('084-c3.c3', '084-c4.c4', 8 * M), ('084-c5.c5', '084-c6.c6', 16 * M), ('084-c7.c7', '084-c8.c8', 24 * M)):
    sp = np.stack([rd(a), rd(b)], 1).reshape(-1, 4, 8, 4); t = np.zeros((len(sp), 16, 8), 'u1')
    for y0, x0, q in ((0, 2, 0), (1, 2, 1), (0, 0, 2), (1, 0, 3)):
        s = sp[:, q]
        for x in range(8): t[:, y0 * 8:y0 * 8 + 8, x0 * 2 + (x >> 1)] |= ((s[..., 0] >> x & 1) | (s[..., 2] >> x & 1) << 1 | (s[..., 1] >> x & 1) << 2 | (s[..., 3] >> x & 1) << 3) << (4 * (x & 1))
    t = t.reshape(-1); gfx[at:at + len(t)] = t
w('c1.bin', gfx)
w('s2.bin', np.concatenate([rd('084-s1sp.s1')] * 4)); w('m1.bin', np.concatenate([rd('084-m1.m1')] * 4))
w('v1.bin', np.concatenate([rd('084-v1.v1'), rd('084-v2.v2'), np.zeros(2 * M, 'u1'), rd('084-v3.v3')]))
