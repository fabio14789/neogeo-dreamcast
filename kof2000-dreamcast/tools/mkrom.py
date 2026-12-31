#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""Pasta rom do KOF 2000 (NGM-2570, a original do fliperama) a partir do kof2000.7z aberto:  mkrom.py PASTA_KOF2000 ROM"""
import sys, os
import numpy as np
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import protecao
D, O = sys.argv[1:3]; rd = lambda n: np.fromfile(os.path.join(D, n), 'u1'); w = lambda n, x: x.tofile(os.path.join(O, n)); M = 1 << 20
# o chip SMA  tem um pedaco do programa e embaralha o resto; os bancos so vao ate 73A000
p = np.concatenate([np.zeros(0xc0000, 'u1'), rd('neo-sma'), rd('257-p1.p1'), rd('257-p2.p2')]).view('<u2')
p = protecao.sma(p, (12, 8, 11, 3, 15, 14, 7, 0, 10, 13, 6, 5, 9, 2, 1, 4), 0x63a000, (10, 4, 1, 3, 8, 6, 2, 7, 0, 9, 5), 0x73a000,
                 (18, 8, 4, 15, 13, 3, 14, 16, 2, 6, 17, 7, 12, 10, 0, 5, 11, 1, 9))
w('p1.bin', p[:0x73a000 // 2])
enc = np.concatenate([np.stack([rd('257-c%d.c%d' % (i, i)), rd('257-c%d.c%d' % (i + 1, i + 1))], 1).reshape(-1) for i in (1, 3, 5, 7)])
enc = protecao.gfx(enc, 'kof2000', 0)                                     # graficos cifrados pelo CMC50; as letras estao no fim deles
gfx = np.zeros(64 * M, 'u1')
for at in range(0, 64 * M, 16 * M):
    sp = enc[at:at + 16 * M].reshape(-1, 4, 8, 4); t = np.zeros((len(sp), 16, 8), 'u1')
    for y0, x0, q in ((0, 2, 0), (1, 2, 1), (0, 0, 2), (1, 0, 3)):
        s = sp[:, q]
        for x in range(8): t[:, y0 * 8:y0 * 8 + 8, x0 * 2 + (x >> 1)] |= ((s[..., 0] >> x & 1) | (s[..., 2] >> x & 1) << 1 | (s[..., 1] >> x & 1) << 2 | (s[..., 3] >> x & 1) << 3) << (4 * (x & 1))
    t = t.reshape(-1); gfx[at:at + len(t)] = t
w('c1.bin', gfx)
w('s2.bin', protecao.fix(enc, 0x80000)); w('m1.bin', np.concatenate([protecao.som(rd('257-m1.m1'))] * 2))
w('v1.bin', np.concatenate([rd('257-v1.v1'), rd('257-v2.v2'), rd('257-v3.v3'), rd('257-v4.v4')]))
