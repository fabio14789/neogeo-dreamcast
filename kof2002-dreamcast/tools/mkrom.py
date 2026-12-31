#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""Pasta rom do KOF 2002 (NGM-2650, a original do fliperama) a partir do kof2002.7z aberto:  mkrom.py PASTA_KOF2002 ROM"""
import sys, os
import numpy as np
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import protecao
D, O = sys.argv[1:3]; rd = lambda n: np.fromfile(os.path.join(D, n), 'u1'); w = lambda n, x: x.tofile(os.path.join(O, n)); M = 1 << 20
p2 = rd('265-p2.sp2').reshape(8, -1)[[2, 5, 6, 3, 0, 7, 4, 1]]                   # os 8 pedacos de 512 KB do p2 vem fora de ordem
w('p1.bin', np.concatenate([rd('265-p1.p1'), p2.reshape(-1)]))
enc = np.concatenate([np.stack([rd('265-c%d.c%d' % (i, i)), rd('265-c%d.c%d' % (i + 1, i + 1))], 1).reshape(-1) for i in (1, 3, 5, 7)])
enc = protecao.gfx(enc, 'kof2000', 0xec)                                     # graficos cifrados pelo CMC50; as letras estao no fim deles
gfx = np.zeros(64 * M, 'u1')
for at in range(0, 64 * M, 16 * M):
    sp = enc[at:at + 16 * M].reshape(-1, 4, 8, 4); t = np.zeros((len(sp), 16, 8), 'u1')
    for y0, x0, q in ((0, 2, 0), (1, 2, 1), (0, 0, 2), (1, 0, 3)):
        s = sp[:, q]
        for x in range(8): t[:, y0 * 8:y0 * 8 + 8, x0 * 2 + (x >> 1)] |= ((s[..., 0] >> x & 1) | (s[..., 2] >> x & 1) << 1 | (s[..., 1] >> x & 1) << 2 | (s[..., 3] >> x & 1) << 3) << (4 * (x & 1))
    t = t.reshape(-1); gfx[at:at + len(t)] = t
w('c1.bin', gfx)
w('s2.bin', np.concatenate([protecao.fix(enc, 0x20000)] * 4)); w('m1.bin', np.concatenate([protecao.som(rd('265-m1.m1'))] * 4))
w('v1.bin', protecao.amostras(np.concatenate([rd('265-v1.v1'), rd('265-v2.v2')]), 0, 0xa5000, (0xf9, 0xe0, 0x5d, 0xf3, 0xea, 0x92, 0xbe, 0xef)))
