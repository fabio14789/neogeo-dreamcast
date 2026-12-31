#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""Logo do VMU (48x32, 1 bit), so letras:  mkvmu.py SAIDA.h [PREVIA.png]"""
import sys, struct, zlib
W, H = 48, 32; g = [[0] * W for _ in range(H)]
L = {'S': '.####|#....|#....|.###.|....#|....#|####.', 'A': '.###.|#...#|#...#|#####|#...#|#...#|#...#', 'M': '#...#|##.##|#.#.#|#.#.#|#...#|#...#|#...#', 'U': '#...#|#...#|#...#|#...#|#...#|#...#|.###.', 'R': '####.|#...#|#...#|####.|#.#..|#..#.|#...#', 'I': '.###.|..#..|..#..|..#..|..#..|..#..|.###.', 'H': '#...#|#...#|#...#|#####|#...#|#...#|#...#', 'O': '.###.|#...#|#...#|#...#|#...#|#...#|.###.', 'D': '###..|#..#.|#...#|#...#|#...#|#..#.|###..', 'W': '#...#|#...#|#...#|#.#.#|#.#.#|##.##|#...#', 'N': '#...#|##..#|##..#|#.#.#|#..##|#..##|#...#'}
def line(t, y, on):                            # letras de 5x7, traco fino, com a altura dobrada: 7 letras por linha
    for i, k in enumerate(t):
        for r, s in enumerate(L[k].split('|')):
            for c, v in enumerate(s):
                if v == '#': g[y + r * 2][i * 6 + c] = g[y + r * 2 + 1][i * 6 + c] = on
line('SAMURAI', 1, 1)
for y in range(16, 32):
    for x in range(W): g[y][x] = 1
line('SHODOWN', 17, 0)
for y in range(17, 31):                         # V
    if y < 27: g[y][43] = g[y][47] = 0
    elif y < 29: g[y][44] = g[y][46] = 0
    else: g[y][45] = 0
open(sys.argv[1], 'w').write('/* gerado por tools/mkvmu.py: "." e ponto aceso */\nstatic const char vmu_logo[] =\n' + '\n'.join('    "%s"' % ''.join('.' if v else ' ' for v in r) for r in g) + ';\n')
if len(sys.argv) > 2:
    Z = 12; on, off = b'\x20\x28\x48', b'\xa8\xc8\xb0'
    raw = b''.join((b'\0' + b''.join((on if v else off) * (Z - 1) + off for v in r)) * 1 for r in g for _ in range(Z))
    c = lambda t, d: struct.pack('>I', len(d)) + t + d + struct.pack('>I', zlib.crc32(t + d))
    open(sys.argv[2], 'wb').write(b'\x89PNG\r\n\x1a\n' + c(b'IHDR', struct.pack('>IIBBBBB', W * Z, H * Z, 8, 2, 0, 0, 0)) + c(b'IDAT', zlib.compress(raw)) + c(b'IEND', b''))
