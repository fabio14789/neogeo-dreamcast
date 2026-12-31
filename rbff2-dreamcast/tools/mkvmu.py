#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""Logo do VMU (48x32, 1 bit), so letras:  mkvmu.py SAIDA.h [PREVIA.png]"""
import sys, struct, zlib
W, H = 48, 32; g = [[0] * W for _ in range(H)]
B = {'R': '####.|#...#|####.|#..#.|#...#', 'B': '####.|#...#|####.|#...#|####.', '2': '####.|....#|.###.|#....|#####'}
S = {'F': '####|#...|#...|###.|#...|#...|#...', 'A': '.##.|#..#|#..#|####|#..#|#..#|#..#', 'T': '####|.##.|.##.|.##.|.##.|.##.|.##.', 'L': '#...|#...|#...|#...|#...|#...|####', 'U': '#..#|#..#|#..#|#..#|#..#|#..#|.##.', 'R': '###.|#..#|#..#|###.|#.#.|#..#|#..#', 'Y': '#..#|#..#|#..#|.##.|.##.|.##.|.##.', 'E': '####|#...|#...|###.|#...|#...|####', 'B': '###.|#..#|#..#|###.|#..#|#..#|###.', 'O': '.##.|#..#|#..#|#..#|#..#|#..#|.##.'}
for i, k in enumerate('RB2'):                   # letras de 15x15, como o titulo do jogo
    for r, s in enumerate(B[k].split('|')):
        for c, v in enumerate(s):
            if v == '#':
                for q in range(9): g[r * 3 + q // 3][1 + i * 16 + c * 3 + q % 3] = 1
def small(t, x, y, on):
    for k in t:
        if k == ' ': x += 3; continue
        for r, s in enumerate(S[k].split('|')):
            for c, v in enumerate(s):
                if v == '#': g[y + r][x + c] = on
        x += 5
small('REAL BOUT', 3, 16, 1)
small('FATAL FURY', 0, 25, 1)
open(sys.argv[1], 'w').write('/* gerado por tools/mkvmu.py: "." e ponto aceso */\nstatic const char vmu_logo[] =\n' + '\n'.join('    "%s"' % ''.join('.' if v else ' ' for v in r) for r in g) + ';\n')
if len(sys.argv) > 2:
    Z = 12; on, off = b'\x20\x28\x48', b'\xa8\xc8\xb0'
    raw = b''.join((b'\0' + b''.join((on if v else off) * (Z - 1) + off for v in r)) * 1 for r in g for _ in range(Z))
    c = lambda t, d: struct.pack('>I', len(d)) + t + d + struct.pack('>I', zlib.crc32(t + d))
    open(sys.argv[2], 'wb').write(b'\x89PNG\r\n\x1a\n' + c(b'IHDR', struct.pack('>IIBBBBB', W * Z, H * Z, 8, 2, 0, 0, 0)) + c(b'IDAT', zlib.compress(raw)) + c(b'IEND', b''))
