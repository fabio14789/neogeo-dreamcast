#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""Programa do KOF 2003 (NGM-2710) em ordem, palavras little-endian:  k3prog.py PASTA_271 SAIDA. Regras como no MAME (prot_pvc.cpp, BSD-3-Clause)."""
import sys, os
import numpy as np
D, O = sys.argv[1:3]; rd = lambda n, t='u1': np.fromfile(os.path.join(D, n), t); M = 0x100000
p = np.concatenate([np.stack([rd('271-p1c.p1', '<u2'), rd('271-p2c.p2', '<u2')], 1).reshape(-1).view('u1'), rd('271-p3c.p3')]).copy()
i = np.arange(M)
p[:M] ^= ~p[0xfffe0 + (i & 31)]
p[8 * M:] ^= p[0x100002 | i]
j = np.arange(M, 8 * M); p[j] ^= ~p[0x7fffe0 + (j & 31)]
q = p[M:8 * M].reshape(-1, 4); w = q[:, 1].astype(np.uint32) | q[:, 2].astype(np.uint32) << 8; r = np.zeros_like(w)
for b in (15, 14, 13, 12, 5, 4, 7, 6, 9, 8, 11, 10, 3, 2, 1, 0): r = r << 1 | (w >> b & 1)
q[:, 1] = r & 255; q[:, 2] = r >> 8
s = p.copy(); rev = lambda v, bits: sum((v >> b & 1) << (len(bits) - 1 - k) for k, b in enumerate(bits))
for k in range(16): p[k << 16:(k + 1) << 16] = s[rev(k, (0, 1, 2, 3)) << 16:][:65536]
for a in range(M, 9 * M, 256):
    f = (a & 0xf00000) | ((a & 0xf00) ^ 0x800) | rev(a >> 12 & 255, (4, 5, 6, 7, 1, 0, 3, 2)) << 12
    t = a - 7 * M if a >= 8 * M else a + M
    p[t:t + 256] = s[f:f + 256]
h = bytes(p[0x100:0x108].reshape(-1, 2)[:, ::-1].reshape(-1)); print(h); assert h[:7] == b'NEO-GEO'
p.tofile(O)
