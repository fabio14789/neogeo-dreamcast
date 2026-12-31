#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""Logo do VMU (48x32, 1 bit), so letras:  mkvmu.py SAIDA.h [PREVIA.png]"""
import sys, struct, zlib
W, H = 48, 32; g = [[0] * W for _ in range(H)]
B = {'R': '####.|#...#|####.|#..#.|#...#', 'E': '#####|#....|####.|#....|#####', 'A': '.###.|#...#|#####|#...#|#...#', 'L': '#....|#....|#....|#....|#####', 'B': '####.|#...#|####.|#...#|####.', 'O': '.###.|#...#|#...#|#...#|.###.', 'U': '#...#|#...#|#...#|#...#|.###.', 'T': '#####|..#..|..#..|..#..|..#..'}
S = {'S': '.###|#...|#...|.##.|...#|...#|###.', 'P': '###.|#..#|#..#|###.|#...|#...|#...', 'E': '####|#...|#...|###.|#...|#...|####', 'C': '.###|#...|#...|#...|#...|#...|.###', 'I': '.##.|.##.|.##.|.##.|.##.|.##.|.##.', 'F': '####|#...|#...|###.|#...|#...|#...', 'A': '.##.|#..#|#..#|####|#..#|#..#|#..#', 'T': '####|.##.|.##.|.##.|.##.|.##.|.##.', 'L': '#...|#...|#...|#...|#...|#...|####', 'U': '#..#|#..#|#..#|#..#|#..#|#..#|.##.', 'R': '###.|#..#|#..#|###.|#.#.|#..#|#..#', 'Y': '#..#|#..#|#..#|.##.|.##.|.##.|.##.'}
def big(t, y):
    for i, k in enumerate(t):
        for r, s in enumerate(B[k].split('|')):
            for c, v in enumerate(s):
                if v == '#':
                    for q in range(4): g[y + r * 2 + (q >> 1)][1 + i * 12 + c * 2 + (q & 1)] = 1
big('REAL', 0); big('BOUT', 12)
for y in range(23, 32):
    for x in range(W): g[y][x] = 1
x = 7
for k in 'SPECIAL':
    if k == ' ': x += 3; continue
    for r, s in enumerate(S[k].split('|')):
        for c, v in enumerate(s):
            if v == '#': g[24 + r][x + c] = 0
    x += 5
open(sys.argv[1], 'w').write('/* gerado por tools/mkvmu.py: "." e ponto aceso */\nstatic const char vmu_logo[] =\n' + '\n'.join('    "%s"' % ''.join('.' if v else ' ' for v in r) for r in g) + ';\n')
if len(sys.argv) > 2:
    Z = 12; on, off = b'\x20\x28\x48', b'\xa8\xc8\xb0'
    raw = b''.join((b'\0' + b''.join((on if v else off) * (Z - 1) + off for v in r)) * 1 for r in g for _ in range(Z))
    c = lambda t, d: struct.pack('>I', len(d)) + t + d + struct.pack('>I', zlib.crc32(t + d))
    open(sys.argv[2], 'wb').write(b'\x89PNG\r\n\x1a\n' + c(b'IHDR', struct.pack('>IIBBBBB', W * Z, H * Z, 8, 2, 0, 0, 0)) + c(b'IDAT', zlib.compress(raw)) + c(b'IEND', b''))
