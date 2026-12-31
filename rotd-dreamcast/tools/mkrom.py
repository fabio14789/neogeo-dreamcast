#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""Pasta rom do Rage of the Dragons (NGM-264) a partir do rotd.7z aberto:  mkrom.py PASTA_DO_JOGO ROM"""
import sys, os
import numpy as np
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import protecao
D, O = sys.argv[1:3]; rd = lambda n: np.fromfile(os.path.join(D, n), 'u1'); w = lambda n, x: x.tofile(os.path.join(O, n)); M = 1 << 20
w('p1.bin', rd('264-p1.p1'))                                               # o programa nao e cifrado
enc = np.concatenate([np.stack([rd('264-c%d.c%d' % (i, i)), rd('264-c%d.c%d' % (i + 1, i + 1))], 1).reshape(-1) for i in (1, 3, 5, 7)])
enc = protecao.gfx(enc, 'kof2000', 0x3f)                                     # graficos cifrados pelo CMC50; as letras estao no fim deles
gfx = np.zeros(64 * M, 'u1')
for at in range(0, 64 * M, 16 * M):
    sp = enc[at:at + 16 * M].reshape(-1, 4, 8, 4); t = np.zeros((len(sp), 16, 8), 'u1')
    for y0, x0, q in ((0, 2, 0), (1, 2, 1), (0, 0, 2), (1, 0, 3)):
        s = sp[:, q]
        for x in range(8): t[:, y0 * 8:y0 * 8 + 8, x0 * 2 + (x >> 1)] |= ((s[..., 0] >> x & 1) | (s[..., 2] >> x & 1) << 1 | (s[..., 1] >> x & 1) << 2 | (s[..., 3] >> x & 1) << 3) << (4 * (x & 1))
    t = t.reshape(-1); gfx[at:at + len(t)] = t
w('c1.bin', gfx)
w('s2.bin', np.concatenate([protecao.fix(enc, 0x20000)] * 4)); w('m1.bin', np.concatenate([protecao.som(rd('264-m1.m1'))] * 4))
v = np.concatenate([rd('264-v1.v1'), rd('264-v2.v2')]).reshape(-1, 2, 8)[:, ::-1]     # NEO-PCM2: as metades de cada 16 bytes vem trocadas
w('v1.bin', v.reshape(-1))
