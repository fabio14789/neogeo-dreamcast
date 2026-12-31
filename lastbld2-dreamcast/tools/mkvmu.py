#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""Logo do VMU (48x32, 1 bit), so letras:  mkvmu.py SAIDA.h [PREVIA.png]"""
import sys, struct, zlib
W, H = 48, 32; g = [[0] * W for _ in range(H)]
L = {'T': '#####|..#..|..#..|..#..|..#..|..#..|..#..', 'H': '#...#|#...#|#...#|#####|#...#|#...#|#...#', 'E': '#####|#....|#....|####.|#....|#....|#####', 'L': '#....|#....|#....|#....|#....|#....|#####', 'A': '.###.|#...#|#...#|#####|#...#|#...#|#...#', 'S': '.####|#....|#....|.###.|....#|....#|####.'}
S = {'B': '###.|#..#|#..#|###.|#..#|#..#|###.', 'L': '#...|#...|#...|#...|#...|#...|####', 'A': '.##.|#..#|#..#|####|#..#|#..#|#..#', 'D': '###.|#..#|#..#|#..#|#..#|#..#|###.', 'E': '####|#...|#...|###.|#...|#...|####'}
def put(rows, x, y, wx, on):                  # wx: largura de cada ponto; a altura e sempre dobrada
    for r, s in enumerate(rows.split('|')):
        for c, v in enumerate(s):
            if v == '#':
                for q in range(wx): g[y + r * 2][x + c * wx + q] = g[y + r * 2 + 1][x + c * wx + q] = on
x = 2
for k in 'THE LAST':
    if k == ' ': x += 3; continue
    put(L[k], x, 1, 1, 1); x += 6
for y in range(16, 32):
    for x in range(W): g[y][x] = 1
for i, k in enumerate('BLADE'): put(S[k], 2 + i * 6, 17, 1, 0)
put('.###.|#...#|....#|...#.|..#..|.#...|#####', 35, 17, 2, 0)
open(sys.argv[1], 'w').write('/* gerado por tools/mkvmu.py: "." e ponto aceso */\nstatic const char vmu_logo[] =\n' + '\n'.join('    "%s"' % ''.join('.' if v else ' ' for v in r) for r in g) + ';\n')
if len(sys.argv) > 2:
    Z = 12; on, off = b'\x20\x28\x48', b'\xa8\xc8\xb0'
    raw = b''.join((b'\0' + b''.join((on if v else off) * (Z - 1) + off for v in r)) * 1 for r in g for _ in range(Z))
    c = lambda t, d: struct.pack('>I', len(d)) + t + d + struct.pack('>I', zlib.crc32(t + d))
    open(sys.argv[2], 'wb').write(b'\x89PNG\r\n\x1a\n' + c(b'IHDR', struct.pack('>IIBBBBB', W * Z, H * Z, 8, 2, 0, 0, 0)) + c(b'IDAT', zlib.compress(raw)) + c(b'IEND', b''))
