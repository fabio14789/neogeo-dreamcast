#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""Logo do VMU (48x32, 1 bit), so letras:  mkvmu.py SAIDA.h [PREVIA.png]"""
import sys, struct, zlib
W, H = 48, 32; g = [[0] * W for _ in range(H)]
def put(rows, x, y, v=1, lean=0):
    for r, s in enumerate(rows):
        for c, k in enumerate(s):
            if k == '#': g[y + r][x + c + (len(rows) - 1 - r) * lean // len(rows)] = v
G = {'R': '#####.|##..##|##..##|##..##|#####.|##.##.|##..##|##..##', 'A': '.####.|##..##|##..##|######|##..##|##..##|##..##|##..##', 'G': '.####.|##..##|##....|##.###|##..##|##..##|##..##|.####.', 'E': '######|##....|##....|#####.|##....|##....|##....|######', 'D': '#####.|##..##|##..##|##..##|##..##|##..##|##..##|#####.', 'O': '.####.|##..##|##..##|##..##|##..##|##..##|##..##|.####.', 'N': '##..##|###.##|###.##|######|##.###|##.###|##..##|##..##', 'S': '.####.|##..##|##....|.####.|....##|....##|##..##|.####.'}
P = {'O': '###|#.#|#.#|#.#|###', 'F': '###|#..|##.|#..|#..', 'T': '###|.#.|.#.|.#.|.#.', 'H': '#.#|#.#|###|#.#|#.#', 'E': '###|#..|##.|#..|###'}
for i, k in enumerate('RAGE'): put(G[k].split('|'), 10 + i * 7, 2)
for i, k in enumerate('OFTHE'): put(P[k].split('|'), 13 + i * 4 + (i > 1) * 3, 12)
for y in range(19, 31):
    for x in range(W): g[y][x] = 1
for i, k in enumerate('DRAGONS'): put(G[k].split('|'), i * 7, 21, 0)
open(sys.argv[1], 'w').write('/* gerado por tools/mkvmu.py: "." e ponto aceso */\nstatic const char vmu_logo[] =\n' + '\n'.join('    "%s"' % ''.join('.' if v else ' ' for v in r) for r in g) + ';\n')
if len(sys.argv) > 2:
    Z = 12; on, off = b'\x20\x28\x48', b'\xa8\xc8\xb0'
    raw = b''.join((b'\0' + b''.join((on if v else off) * (Z - 1) + off for v in r)) * 1 for r in g for _ in range(Z))
    c = lambda t, d: struct.pack('>I', len(d)) + t + d + struct.pack('>I', zlib.crc32(t + d))
    open(sys.argv[2], 'wb').write(b'\x89PNG\r\n\x1a\n' + c(b'IHDR', struct.pack('>IIBBBBB', W * Z, H * Z, 8, 2, 0, 0, 0)) + c(b'IDAT', zlib.compress(raw)) + c(b'IEND', b''))
