#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""Logo do VMU (48x32, 1 bit), so letras:  mkvmu.py SAIDA.h [PREVIA.png]"""
import sys, struct, zlib
W, H = 48, 32; g = [[0] * W for _ in range(H)]
L = {' ': '.....|.....|.....|.....|.....|.....|.....', 'A': '.###.|#...#|#...#|#####|#...#|#...#|#...#', 'R': '####.|#...#|#...#|####.|#.#..|#..#.|#...#', 'T': '#####|..#..|..#..|..#..|..#..|..#..|..#..', 'F': '#####|#....|#....|####.|#....|#....|#....', 'L': '#....|#....|#....|#....|#....|#....|#####', 'U': '#...#|#...#|#...#|#...#|#...#|#...#|.###.', 'Y': '#...#|#...#|.#.#.|..#..|..#..|..#..|..#..', 'S': '.####|#....|#....|.###.|....#|....#|####.', 'P': '####.|#...#|#...#|####.|#....|#....|#....', '1': '..#..|.##..|..#..|..#..|..#..|..#..|.###.', '2': '.###.|#...#|....#|..##.|.#...|#....|#####', '3': '####.|....#|....#|.###.|....#|....#|####.'}
def line(t, x0, y, step, wx, on):             # wx: largura de cada ponto; a altura e sempre dobrada
    for i, k in enumerate(t):
        for r, s in enumerate(L[k].split('|')):
            for c, v in enumerate(s):
                if v == '#':
                    for q in range(wx): g[y + r * 2][x0 + i * step + c * wx + q] = g[y + r * 2 + 1][x0 + i * step + c * wx + q] = on
line('FATAL', 3, 1, 9, 1, 1)
for y in range(16, 32):
    for x in range(W): g[y][x] = 1
line('FURY', 3, 17, 7, 1, 0); line('2', 35, 17, 12, 2, 0)
open(sys.argv[1], 'w').write('/* gerado por tools/mkvmu.py: "." e ponto aceso */\nstatic const char vmu_logo[] =\n' + '\n'.join('    "%s"' % ''.join('.' if v else ' ' for v in r) for r in g) + ';\n')
if len(sys.argv) > 2:
    Z = 12; on, off = b'\x20\x28\x48', b'\xa8\xc8\xb0'
    raw = b''.join((b'\0' + b''.join((on if v else off) * (Z - 1) + off for v in r)) * 1 for r in g for _ in range(Z))
    c = lambda t, d: struct.pack('>I', len(d)) + t + d + struct.pack('>I', zlib.crc32(t + d))
    open(sys.argv[2], 'wb').write(b'\x89PNG\r\n\x1a\n' + c(b'IHDR', struct.pack('>IIBBBBB', W * Z, H * Z, 8, 2, 0, 0, 0)) + c(b'IDAT', zlib.compress(raw)) + c(b'IEND', b''))
