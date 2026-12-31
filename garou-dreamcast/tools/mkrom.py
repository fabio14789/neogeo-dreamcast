#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""Pasta rom do Garou: Mark of the Wolves (NGM-2530, a original do fliperama) a partir do garou.7z aberto:  mkrom.py PASTA_GAROU ROM"""
import sys, os
import numpy as np
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import protecao
from protecao import bits
D, O = sys.argv[1:3]; rd = lambda n: np.fromfile(os.path.join(D, n), 'u1'); w = lambda n, x: x.tofile(os.path.join(O, n)); M = 1 << 20
# o chip SMA (kf) tem um pedaco do programa e embaralha o resto: dados, parte fixa (vem de 710000) e blocos de 32 KB
p = np.concatenate([np.zeros(0xc0000, 'u1'), rd('kf.neo-sma')] + [rd('253-ep%d.p%d' % (i, i)) for i in (1, 2, 3, 4)]).view('<u2').astype('i4')
p[0x80000:] = bits(p[0x80000:], (13, 12, 14, 10, 8, 2, 3, 1, 5, 9, 11, 4, 15, 0, 6, 7))
p[:0x60000] = p[0x710000 // 2 + bits(np.arange(0x60000), (18, 4, 5, 16, 14, 7, 9, 6, 13, 17, 15, 3, 1, 2, 12, 11, 8, 10, 0))]
p[0x80000:] = p[0x80000:].reshape(-1, 0x4000)[:, bits(np.arange(0x4000), (9, 4, 8, 3, 13, 6, 2, 7, 0, 12, 1, 11, 10, 5))].reshape(-1)
w('p1.bin', p[:0x800000 // 2].astype('<u2'))
enc = np.concatenate([np.stack([rd('253-c%d.c%d' % (i, i)), rd('253-c%d.c%d' % (i + 1, i + 1))], 1).reshape(-1) for i in (1, 3, 5, 7)])
enc = protecao.gfx(enc, 'kof99', 0x06)                                  # graficos cifrados pelo CMC42; as letras estao no fim deles
gfx = np.zeros(64 * M, 'u1')
for at in range(0, 64 * M, 16 * M):
    sp = enc[at:at + 16 * M].reshape(-1, 4, 8, 4); t = np.zeros((len(sp), 16, 8), 'u1')
    for y0, x0, q in ((0, 2, 0), (1, 2, 1), (0, 0, 2), (1, 0, 3)):
        s = sp[:, q]
        for x in range(8): t[:, y0 * 8:y0 * 8 + 8, x0 * 2 + (x >> 1)] |= ((s[..., 0] >> x & 1) | (s[..., 2] >> x & 1) << 1 | (s[..., 1] >> x & 1) << 2 | (s[..., 3] >> x & 1) << 3) << (4 * (x & 1))
    t = t.reshape(-1); gfx[at:at + len(t)] = t
w('c1.bin', gfx)
w('s2.bin', protecao.fix(enc, 0x80000)); w('m1.bin', np.concatenate([rd('253-m1.m1')] * 2))
w('v1.bin', np.concatenate([rd('253-v%d.v%d' % (i, i)) for i in (1, 2, 3, 4)]))
