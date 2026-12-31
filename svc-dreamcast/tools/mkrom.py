#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""Pasta rom do SVC Chaos (NGM-2690, o original do fliperama) a partir do svc.7z aberto:  mkrom.py PASTA_DO_JOGO ROM
A abertura do programa segue o MAME (prot_pvc.cpp, BSD-3-Clause)."""
import sys, os
import numpy as np
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import protecao
D, O = sys.argv[1:3]; rd = lambda n, t='u1': np.fromfile(os.path.join(D, n), t); w = lambda n, x: x.tofile(os.path.join(O, n)); M = 1 << 20
# programa cifrado pelo NEO-PVC: as duas chaves estao no fim de cada parte
p = np.stack([rd('269-p1.p1', '<u2'), rd('269-p2.p2', '<u2')], 1).reshape(-1).view('u1').copy()
p[:M] ^= np.tile(~p[M - 32:M], M // 32); p[M:] ^= np.tile(~p[8 * M - 32:], 7 * M // 32)
q = p[M:].reshape(-1, 4); v = protecao.bits(q[:, 1].astype('u4') | q[:, 2].astype('u4') << 8, (15, 14, 13, 12, 10, 11, 8, 9, 6, 7, 4, 5, 3, 2, 1, 0))
q[:, 1] = v & 255; q[:, 2] = v >> 8
b = np.arange(M >> 8, 8 * M >> 8)                                            # blocos de 256 bytes
de = (b & 0xf000) | ((b & 15) ^ 10) | protecao.bits(b >> 4 & 255, (4, 5, 6, 7, 1, 0, 3, 2)) << 4
s = p.reshape(-1, 256).copy(); p.reshape(-1, 256)[np.where(b < 7 * M >> 8, b + (M >> 8), b - (6 * M >> 8))] = s[de]     # e o ultimo MB passa para a frente dos bancos
k = protecao.bits(np.arange(16), (2, 3, 0, 1)); p[:M] = s[:M >> 8].reshape(16, -1)[k].reshape(-1)
w('p1.bin', p)
enc = np.concatenate([np.stack([rd('269-c%dr.c%d' % (i, i)), rd('269-c%dr.c%d' % (i + 1, i + 1))], 1).reshape(-1) for i in (1, 3, 5, 7)])
enc = protecao.gfx(enc, 'kof2000', 0x57)                                     # graficos cifrados pelo CMC50; as letras estao no fim deles
gfx = np.zeros(64 * M, 'u1')
for at in range(0, 64 * M, 16 * M):
    sp = enc[at:at + 16 * M].reshape(-1, 4, 8, 4); t = np.zeros((len(sp), 16, 8), 'u1')
    for y0, x0, q in ((0, 2, 0), (1, 2, 1), (0, 0, 2), (1, 0, 3)):
        c = sp[:, q]
        for x in range(8): t[:, y0 * 8:y0 * 8 + 8, x0 * 2 + (x >> 1)] |= ((c[..., 0] >> x & 1) | (c[..., 2] >> x & 1) << 1 | (c[..., 1] >> x & 1) << 2 | (c[..., 3] >> x & 1) << 3) << (4 * (x & 1))
    t = t.reshape(-1); gfx[at:at + len(t)] = t
w('c1.bin', gfx); w('s2.bin', protecao.fix(enc, 0x80000)); w('m1.bin', protecao.som(rd('269-m1.m1')))
w('v1.bin', protecao.amostras(np.concatenate([rd('269-v1.v1'), rd('269-v2.v2')]), 0xffac28, 0xc2000, (0xc3, 0xfd, 0x81, 0xac, 0x6d, 0xe7, 0xbf, 0x9e)))
