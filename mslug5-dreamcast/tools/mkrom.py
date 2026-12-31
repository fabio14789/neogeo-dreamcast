#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""Pasta rom do Metal Slug 5 (NGM-2680, a original do fliperama) a partir do mslug5.7z aberto:  mkrom.py PASTA_MSLUG5 ROM"""
import sys, os
import numpy as np
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import protecao
from protecao import bits
D, O = sys.argv[1:3]; rd = lambda n: np.fromfile(os.path.join(D, n), 'u1'); w = lambda n, x: x.tofile(os.path.join(O, n)); M = 1 << 20
# programa cifrado: mascaras de 32 bytes, bits trocados, blocos de 64 KB (parte fixa) e de 256 bytes (bancos); so 7 dos 8 MB valem
p = np.stack([rd('268-p1cr.p1').view('<u2'), rd('268-p2cr.p2').view('<u2')], 1).reshape(-1).view('u1').copy()
i = np.arange(M); p[:M] ^= p[0xfffe0 + (i & 31)]; j = np.arange(M, 7 * M); p[j] ^= ~p[0x7fffe0 + (j & 31)]
q = p[M:7 * M].reshape(-1, 4); r = bits(q[:, 1].astype('i4') | q[:, 2].astype('i4') << 8, (15, 14, 13, 12, 10, 11, 8, 9, 6, 7, 4, 5, 3, 2, 1, 0)); q[:, 1] = r & 255; q[:, 2] = r >> 8
o = p[:7 * M].copy(); b = np.arange(16); o[:M] = p[:M].reshape(16, -1)[bits(b, (7, 6, 5, 4, 1, 0, 3, 2))].reshape(-1)
b = np.arange(0x1000); k = (b & 15 ^ 7) | bits(b >> 4, (5, 4, 7, 6, 1, 0, 3, 2)) << 4
for a in range(M, 7 * M, M): o[a:a + M] = p[a:a + M].reshape(-1, 256)[k].reshape(-1)
w('p1.bin', o)
enc = np.concatenate([np.stack([rd('268-c%dc.c%d' % (i, i)), rd('268-c%dc.c%d' % (i + 1, i + 1))], 1).reshape(-1) for i in (1, 3, 5, 7)])
enc = protecao.gfx(enc, 'kof2000', 0x19)                                # graficos cifrados pelo CMC50; as letras estao no fim deles
gfx = np.zeros(64 * M, 'u1')
for at in range(0, 64 * M, 16 * M):
    sp = enc[at:at + 16 * M].reshape(-1, 4, 8, 4); t = np.zeros((len(sp), 16, 8), 'u1')
    for y0, x0, q in ((0, 2, 0), (1, 2, 1), (0, 0, 2), (1, 0, 3)):
        s = sp[:, q]
        for x in range(8): t[:, y0 * 8:y0 * 8 + 8, x0 * 2 + (x >> 1)] |= ((s[..., 0] >> x & 1) | (s[..., 2] >> x & 1) << 1 | (s[..., 1] >> x & 1) << 2 | (s[..., 3] >> x & 1) << 3) << (4 * (x & 1))
    t = t.reshape(-1); gfx[at:at + len(t)] = t
if len(sys.argv) > 3: enc.tofile(sys.argv[3])
w('c1.bin', gfx)
w('s2.bin', np.concatenate([protecao.fix(enc, 0x20000)] * 4)); w('m1.bin', protecao.som(rd('268-m1.m1')))     # programa do som: CMC50 tambem
v = np.concatenate([rd('268-v1c.v1'), rd('268-v2c.v2')]); a = np.arange(16 * M); o = np.empty_like(v)      # amostras: NEO-PCM2 da Playmore
t = ((a & 0xfefffe) | (a >> 16 & 1) | (a & 1) << 16) ^ 0x4e001
o[t] = v[(a + 0xfe2cf6) & 0xffffff] ^ np.array([0xc3, 0xfd, 0x81, 0xac, 0x6d, 0xe7, 0xbf, 0x9e], 'u1')[t & 7]; w('v1.bin', o)
