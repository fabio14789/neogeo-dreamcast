#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""Pasta rom do KOF 99 (NGM-2510, a original do fliperama) a partir do kof99.7z aberto:  mkrom.py PASTA_KOF99 ROM"""
import sys, os
import numpy as np
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import protecao
D, O = sys.argv[1:3]; rd = lambda n: np.fromfile(os.path.join(D, n), 'u1'); w = lambda n, x: x.tofile(os.path.join(O, n)); M = 1 << 20
# o chip SMA (ka) tem um pedaco do programa e embaralha o resto; os bancos so vao ate 899800
p = np.concatenate([np.zeros(0xc0000, 'u1'), rd('ka.neo-sma'), rd('251-p1.p1'), rd('251-p2.p2')]).view('<u2')
p = protecao.sma(p, (13, 7, 3, 0, 9, 4, 5, 6, 1, 12, 8, 14, 10, 11, 2, 15), 0x600000, (10, 6, 2, 4, 9, 8, 3, 1, 7, 0, 5), 0x700000,
                 (18, 11, 6, 14, 17, 16, 5, 8, 10, 12, 0, 4, 3, 2, 7, 9, 15, 13, 1))
w('p1.bin', p[:0x7a0000 // 2])
enc = np.concatenate([np.stack([rd('251-c%d.c%d' % (i, i)), rd('251-c%d.c%d' % (i + 1, i + 1))], 1).reshape(-1) for i in (1, 3, 5, 7)])
enc = protecao.gfx(enc, 'kof99', 0)                                     # graficos cifrados pelo CMC42; as letras estao no fim deles
gfx = np.zeros(64 * M, 'u1')
for at in range(0, 64 * M, 16 * M):
    sp = enc[at:at + 16 * M].reshape(-1, 4, 8, 4); t = np.zeros((len(sp), 16, 8), 'u1')
    for y0, x0, q in ((0, 2, 0), (1, 2, 1), (0, 0, 2), (1, 0, 3)):
        s = sp[:, q]
        for x in range(8): t[:, y0 * 8:y0 * 8 + 8, x0 * 2 + (x >> 1)] |= ((s[..., 0] >> x & 1) | (s[..., 2] >> x & 1) << 1 | (s[..., 1] >> x & 1) << 2 | (s[..., 3] >> x & 1) << 3) << (4 * (x & 1))
    t = t.reshape(-1); gfx[at:at + len(t)] = t
w('c1.bin', gfx)
w('s2.bin', np.concatenate([protecao.fix(enc, 0x20000)] * 4)); w('m1.bin', np.concatenate([rd('251-m1.m1')] * 4))
w('v1.bin', np.concatenate([rd('251-v1.v1'), rd('251-v2.v2'), rd('251-v3.v3'), rd('251-v4.v4'), np.zeros(2 * M, 'u1')]))
