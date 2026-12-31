#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""Dados do disco a partir da pasta rom do Blazing Star:  mkdata.py PASTA_ROM SAIDA/BLAZSTAR.DAT"""
import sys, os, struct
R, out = sys.argv[1:3]
rd = lambda n: open(os.path.join(R, n), 'rb').read()
tw = lambda v: sum((v >> i & 1) << 2 * i for i in range(8))
def order(n):
    """posicao na textura -> (x, y): textura "twiddled" de 4 bits, dois pontos por byte, o de baixo primeiro"""
    m = {tw(y) | tw(x) << 1: (x, y) for y in range(n) for x in range(n)}
    return [m[i] for i in range(n * n)]
def convert(src, tile, n, pix):
    """troca a ordem dos nibbles de todos os ladrilhos de uma vez, byte a byte de saida"""
    cnt = len(src) // tile; o = bytearray(len(src)); lo = bytes(i & 15 for i in range(256)); hi = bytes(i >> 4 for i in range(256))
    up = bytes((i & 15) << 4 for i in range(256)); od = order(n)
    for b in range(n * n // 2):
        (o0, h0), (o1, h1) = pix(*od[2 * b]), pix(*od[2 * b + 1])
        a = src[o0::tile].translate(hi if h0 else lo); c = src[o1::tile].translate(hi if h1 else lo).translate(up)
        o[b::tile] = (int.from_bytes(a, 'little') | int.from_bytes(c, 'little')).to_bytes(cnt, 'little')
    return bytes(o)
prog, bios = rd('p1.bin'), b''.join(rd('bios%d.bin' % i) for i in range(6))     # MVS Japao, EUA, Europa; AES Japao, EUA, Europa
if len(prog) != 0x300000 or prog[0x100:0x107] != b'EN-OEG\x10' and prog[0x100:0x106] != b'EN-OEG': sys.exit('p1.bin inesperado')
if len(bios) != 6 * 0x20000: sys.exit('bios inesperada')
COL = (16, 24, 0, 8)
fix = convert(rd('s2.bin') + rd('s1.bin'), 32, 8, lambda x, y: (COL[x >> 1] + y, x & 1))
c1 = rd('c1.bin'); z = bytes(128); bl = bytearray(65536)
for t in range(len(c1) // 128):
    if c1[t * 128:t * 128 + 128] == z: bl[t >> 3] |= 1 << (t & 7)
gfx = convert(c1, 128, 16, lambda x, y: (y * 8 + (x >> 1), x & 1))
m1, v1 = rd('m1.bin'), rd('v1.bin')
if len(m1) != 0x80000: sys.exit('m1.bin inesperado')
# roteiro: que blocos cada fase usa, na ordem em que aparecem (tirado de partidas jogadas no PC), e uma copia deles nessa ordem
rot = open(os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', 'gen', 'roteiro.bin'), 'rb').read()
h = struct.unpack('<%dH' % (len(rot) // 2), rot); lb = h[10 + h[9]:]
if len(rot) > 32768 or h[0] != 7 or len(lb) != h[8]: sys.exit('roteiro.bin')
strm = b''.join(gfx[b * 2048:b * 2048 + 2048] for b in lb)
parts, sec, pos = [prog, bios, fix, gfx, m1, v1, bytes(bl), strm, rot.ljust(32768, b'\0')], [], 1
for p in parts: assert len(p) % 2048 == 0; sec.append(pos); pos += len(p) // 2048
os.makedirs(os.path.dirname(out) or '.', exist_ok=True)
with open(out, 'wb') as f:
    f.write(struct.pack('<8s12I', b'BLZDC1', *sec[:4], len(gfx) // 2048, *sec[4:6], len(v1) >> 13, sec[6], pos, sec[7], sec[8]).ljust(2048, b'\0'))
    for p in parts: f.write(p)
print('BLAZSTAR.DAT: %d MB' % (pos * 2048 >> 20))
