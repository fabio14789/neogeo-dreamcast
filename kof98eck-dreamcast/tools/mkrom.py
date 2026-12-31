#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""Pasta rom do KOF 98 Easy Combo Edition (kof98eck, hack do gunloc941) a partir do kof98.7z aberto:  mkrom.py PASTA_KOF98 ROM"""
import sys, os
import numpy as np
D, O = sys.argv[1:3]; rd = lambda n: np.fromfile(os.path.join(D, n), 'u1'); w = lambda n, x: x.tofile(os.path.join(O, n)); M = 1 << 20
p = np.concatenate([rd('242-p1eck.p1'), rd('242-p2eck.sp2')]); q = p.view('<u2')                                                    # este hack ja vem sem a protecao
# defeito do hack: o ultimo quadro do clarao dos especiais (roteiro 26/61, 2BEEE2 no banco 2) e o 38E, cujo desenho nao existe (o ponteiro cai
# dentro da BIOS e, com as originais, o programa se perde). Repete o quadro de antes, 36C
i = 0x3beee2 // 2; assert q[i] == 0x38e and q[i - 3] == 0x36c; q[i] = 0x36c; w('p1.bin', p)
gfx = np.zeros(80 * M, 'u1')
for a, b, at in (('242-c1eck.c1', '242-c2eck.c2', 0), ('242-c3eck.c3', '242-c4eck.c4', 16 * M), ('242-c5eck.c5', '242-c6eck.c6', 32 * M), ('242-c7eck.c7', '242-c8eck.c8', 48 * M), ('242-c9eck.c9', '242-c10eck.c10', 64 * M)):
    sp = np.stack([rd(a), rd(b)], 1).reshape(-1, 4, 8, 4); t = np.zeros((len(sp), 16, 8), 'u1')
    for y0, x0, q in ((0, 2, 0), (1, 2, 1), (0, 0, 2), (1, 0, 3)):
        s = sp[:, q]
        for x in range(8): t[:, y0 * 8:y0 * 8 + 8, x0 * 2 + (x >> 1)] |= ((s[..., 0] >> x & 1) | (s[..., 2] >> x & 1) << 1 | (s[..., 1] >> x & 1) << 2 | (s[..., 3] >> x & 1) << 3) << (4 * (x & 1))
    t = t.reshape(-1); gfx[at:at + len(t)] = t
w('c1.bin', gfx)
w('s2.bin', np.concatenate([rd('242-s1eck.s1')] * 4)); w('m1.bin', np.concatenate([rd('242-m1eck.m1')] * 2))
w('v1.bin', np.concatenate([rd('242-v1eck.v1'), rd('242-v2eck.v2'), rd('242-v3eck.v3'), rd('242-v4eck.v4')]))
