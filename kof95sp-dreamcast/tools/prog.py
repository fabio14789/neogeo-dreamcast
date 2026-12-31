#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""Programa nos enderecos do 68000 (000000, 200000 e 900000), na ordem dele:  prog.py p1.bin SAIDA"""
import sys
d = bytearray(open(sys.argv[1], 'rb').read()); d[0::2], d[1::2] = d[1::2], d[0::2]
open(sys.argv[2], 'wb').write(d[:0x100000] + bytes(0x100000) + d[0x100000:0x200000] + bytes(0x600000) + d[0x200000:])
