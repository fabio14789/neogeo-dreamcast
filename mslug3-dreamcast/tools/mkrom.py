#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""Pasta rom do Metal Slug 3 (NGM-2560, a original do fliperama) a partir do mslug3.7z aberto:  mkrom.py PASTA_MSLUG3 ROM"""
import sys, os
import numpy as np
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import protecao
from protecao import bits
D, O = sys.argv[1:3]; rd = lambda n: np.fromfile(os.path.join(D, n), 'u1'); w = lambda n, x: x.tofile(os.path.join(O, n)); M = 1 << 20
# o chip SMA (verde) tem um pedaco do programa e embaralha o resto: dados, parte fixa (vem de 5D0000) e blocos de 64 KB; os bancos so vao ate 6C0000
p = np.concatenate([np.zeros(0xc0000, 'u1'), rd('green.neo-sma'), rd('256-pg1.p1'), rd('256-pg2.p2')]).view('<u2').astype('i4')
p[0x80000:] = bits(p[0x80000:], (4, 11, 14, 3, 1, 13, 0, 7, 2, 8, 12, 15, 10, 9, 5, 6))
p[:0x60000] = p[0x5d0000 // 2 + bits(np.arange(0x60000), (18, 15, 2, 1, 13, 3, 0, 9, 6, 16, 4, 11, 5, 7, 12, 17, 14, 10, 8))]
p[0x80000:] = p[0x80000:].reshape(-1, 0x8000)[:, bits(np.arange(0x8000), (2, 11, 0, 14, 6, 4, 13, 8, 9, 3, 10, 7, 5, 12, 1))].reshape(-1)
w('p1.bin', p[:0x6c0000 // 2].astype('<u2'))
enc = np.concatenate([np.stack([rd('256-c%d.c%d' % (i, i)), rd('256-c%d.c%d' % (i + 1, i + 1))], 1).reshape(-1) for i in (1, 3, 5, 7)])
enc = protecao.gfx(enc, 'kof99', 0xad)                                  # graficos cifrados pelo CMC42; as letras estao no fim deles
gfx = np.zeros(64 * M, 'u1')
for at in range(0, 64 * M, 16 * M):
    sp = enc[at:at + 16 * M].reshape(-1, 4, 8, 4); t = np.zeros((len(sp), 16, 8), 'u1')
    for y0, x0, q in ((0, 2, 0), (1, 2, 1), (0, 0, 2), (1, 0, 3)):
        s = sp[:, q]
        for x in range(8): t[:, y0 * 8:y0 * 8 + 8, x0 * 2 + (x >> 1)] |= ((s[..., 0] >> x & 1) | (s[..., 2] >> x & 1) << 1 | (s[..., 1] >> x & 1) << 2 | (s[..., 3] >> x & 1) << 3) << (4 * (x & 1))
    t = t.reshape(-1); gfx[at:at + len(t)] = t
w('c1.bin', gfx)
w('s2.bin', protecao.fix(enc, 0x80000)); w('m1.bin', rd('256-m1.m1'))
w('v1.bin', np.concatenate([rd('256-v%d.v%d' % (i, i)) for i in (1, 2, 3, 4)]))
