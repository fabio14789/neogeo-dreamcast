#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""Pasta de dados do KOF 2003 a partir das pecas ja abertas (271-*d) e do p1.bin decifrado:  mkrom.py PASTA_271 PASTA_BIOS SAIDA
PASTA_BIOS: o neogeo.7z aberto (sp-j2, sp-u2, sp-s3, neo-po, neo-epo e sfix)."""
import sys, os, shutil
import numpy as np
D, STEAM, O = sys.argv[1:4]; rd = lambda n: np.fromfile(os.path.join(D, n), 'u1'); out = []
for i in (1, 3, 5, 7):
    sp = np.stack([rd('271-c%dd.c%d' % (i, i)), rd('271-c%dd.c%d' % (i + 1, i + 1))], 1).reshape(-1, 4, 8, 4); t = np.zeros((len(sp), 16, 8), 'u1')
    for y0, x0, q in ((0, 2, 0), (1, 2, 1), (0, 0, 2), (1, 0, 3)):
        b = sp[:, q]
        for x in range(8): t[:, y0 * 8:y0 * 8 + 8, x0 * 2 + (x >> 1)] |= ((b[..., 0] >> x & 1) | (b[..., 2] >> x & 1) << 1 | (b[..., 1] >> x & 1) << 2 | (b[..., 3] >> x & 1) << 3) << (4 * (x & 1))
    out.append(t.reshape(-1))
np.concatenate(out).tofile(O + '/c1.bin'); np.concatenate([rd('271-v1d.v1'), rd('271-v2d.v2')]).tofile(O + '/v1.bin')
shutil.copy(D + '/271-m1d.m1', O + '/m1.bin'); shutil.copy(D + '/271-s1d.s1', O + '/s2.bin')
for n, m in (('s1.bin', 'sfix.sfix'),):
    shutil.copy(os.path.join(STEAM, m), os.path.join(O, n))
# BIOS originais; o byte 0x400 e a regiao (a AES de exportacao e uma so: a americana e ela com regiao 1)
for i, n in enumerate(('sp-j2.sp1', 'sp-u2.sp1', 'sp-s3.sp1', 'neo-po.bin', 'neo-epo.bin', 'neo-epo.bin')):
    b = bytearray(open(os.path.join(STEAM, n), 'rb').read()); b[0x400] = i % 3; open(os.path.join(O, 'bios%d.bin' % i), 'wb').write(b)
