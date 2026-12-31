#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""BIOS originais na pasta rom:  mkbios.py PASTA_DO_NEOGEO_7Z ROM   (o byte 0x400 e a regiao; a AES americana e a de exportacao com regiao 1)"""
import sys, os
B, O = sys.argv[1:3]
open(os.path.join(O, 's1.bin'), 'wb').write(open(os.path.join(B, 'sfix.sfix'), 'rb').read())
for i, n in enumerate(('sp-j2.sp1', 'sp-u2.sp1', 'sp-s3.sp1', 'neo-po.bin', 'neo-epo.bin', 'neo-epo.bin')):
    b = bytearray(open(os.path.join(B, n), 'rb').read()); b[0x400] = i % 3; open(os.path.join(O, 'bios%d.bin' % i), 'wb').write(b)
