#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""Pasta rom do Samurai Shodown V (NGM-2700, a original do fliperama) a partir do samsho5.7z aberto:  mkrom.py PASTA_SAMSHO5 ROM"""
import sys, os
import numpy as np
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import protecao
D, O = sys.argv[1:3]; rd = lambda n: np.fromfile(os.path.join(D, n), 'u1'); w = lambda n, x: x.tofile(os.path.join(O, n)); M = 1 << 20
p = np.concatenate([rd('270-p1.p1'), rd('270-p2.sp2')]).reshape(16, -1)          # 16 pedacos de 512 KB fora de ordem
w('p1.bin', p[[0, 1, 14, 13, 10, 3, 4, 9, 6, 15, 12, 5, 2, 11, 8, 7]].reshape(-1))
enc = np.concatenate([np.stack([rd('270-c%d.c%d' % (i, i)), rd('270-c%d.c%d' % (i + 1, i + 1))], 1).reshape(-1) for i in (1, 3, 5, 7)])
enc = protecao.gfx(enc, 'kof2000', 0x0f)                                     # graficos cifrados pelo CMC50; as letras estao no fim deles
gfx = np.zeros(64 * M, 'u1')
for at in range(0, 64 * M, 16 * M):
    sp = enc[at:at + 16 * M].reshape(-1, 4, 8, 4); t = np.zeros((len(sp), 16, 8), 'u1')
    for y0, x0, q in ((0, 2, 0), (1, 2, 1), (0, 0, 2), (1, 0, 3)):
        s = sp[:, q]
        for x in range(8): t[:, y0 * 8:y0 * 8 + 8, x0 * 2 + (x >> 1)] |= ((s[..., 0] >> x & 1) | (s[..., 2] >> x & 1) << 1 | (s[..., 1] >> x & 1) << 2 | (s[..., 3] >> x & 1) << 3) << (4 * (x & 1))
    t = t.reshape(-1); gfx[at:at + len(t)] = t
w('c1.bin', gfx)
w('s2.bin', np.concatenate([protecao.fix(enc, 0x20000)] * 4)); w('m1.bin', protecao.som(rd('270-m1.m1')))
w('v1.bin', protecao.amostras(np.concatenate([rd('270-v1.v1'), rd('270-v2.v2')]), 0xfeb2c0, 0x0a000, (0xcb, 0x29, 0x7d, 0x43, 0xd2, 0x3a, 0xc2, 0xb4)))
