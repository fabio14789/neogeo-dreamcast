#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""Pasta rom do Metal Slug 4 (NGM-2630, a original do fliperama) a partir do mslug4.7z aberto:  mkrom.py PASTA_MSLUG4 ROM"""
import sys, os
import numpy as np
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import protecao
D, O = sys.argv[1:3]; rd = lambda n: np.fromfile(os.path.join(D, n), 'u1'); w = lambda n, x: x.tofile(os.path.join(O, n)); M = 1 << 20
w('p1.bin', np.concatenate([rd('263-p1.p1'), rd('263-p2.sp2')]))         # o programa nao e cifrado
enc = np.concatenate([np.stack([rd('263-c%d.c%d' % (i, i)), rd('263-c%d.c%d' % (i + 1, i + 1))], 1).reshape(-1) for i in (1, 3, 5)])
enc = protecao.gfx(enc, 'kof2000', 0x31)                                # graficos cifrados pelo CMC50; as letras estao no fim deles
gfx = np.zeros(64 * M, 'u1')
for at in range(0, 48 * M, 16 * M):
    sp = enc[at:at + 16 * M].reshape(-1, 4, 8, 4); t = np.zeros((len(sp), 16, 8), 'u1')
    for y0, x0, q in ((0, 2, 0), (1, 2, 1), (0, 0, 2), (1, 0, 3)):
        s = sp[:, q]
        for x in range(8): t[:, y0 * 8:y0 * 8 + 8, x0 * 2 + (x >> 1)] |= ((s[..., 0] >> x & 1) | (s[..., 2] >> x & 1) << 1 | (s[..., 1] >> x & 1) << 2 | (s[..., 3] >> x & 1) << 3) << (4 * (x & 1))
    t = t.reshape(-1); gfx[at:at + len(t)] = t
if len(sys.argv) > 3: enc.tofile(sys.argv[3])
w('c1.bin', gfx)
w('s2.bin', protecao.fix(enc, 0x80000)); w('m1.bin', np.concatenate([protecao.som(rd('263-m1.m1'))] * 4))     # programa do som: CMC50 tambem
v = np.concatenate([rd('263-v1.v1'), rd('263-v2.v2')]).view('<u2').reshape(-1, 4)      # amostras: o NEO-PCM2 troca os pares de palavras
w('v1.bin', v[:, [2, 3, 0, 1]].reshape(-1))
