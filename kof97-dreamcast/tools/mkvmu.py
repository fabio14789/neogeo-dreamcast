#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""Logo do VMU (48x32, 1 bit), so letras:  mkvmu.py SAIDA.h [PREVIA.png]"""
import sys, struct, zlib
W, H = 48, 32; g = [[0] * W for _ in range(H)]
def put(rows, x, y, v=1, lean=0):
    for r, s in enumerate(rows):
        for c, k in enumerate(s):
            if k == '#': g[y + r][x + c + (len(rows) - 1 - r) * lean // len(rows)] = v
G = {'K': '##..#|##.#.|###..|##...|###..|##.#.|##..#', 'I': '##|##|##|##|##|##|##', 'N': '##..#|###.#|#####|##.##|##..#|##..#|##..#', 'G': '.####|##...|##...|##.##|##..#|##..#|.####', 'O': '.###.|##..#|##..#|##..#|##..#|##..#|.###.', 'F': '#####|##...|##...|####.|##...|##...|##...', 'H': '##..#|##..#|##..#|#####|##..#|##..#|##..#', 'T': '#####|#####|.##..|.##..|.##..|.##..|.##..', 'E': '#####|##...|##...|####.|##...|##...|#####', 'R': '####.|##..#|##..#|####.|###..|##.#.|##..#', 'S': '.####|##...|##...|.###.|...##|...##|####.'}
N = {'7': '##########|##########|###....###|......###.|.....###..|.....###..|....###...|....###...|....###...|....###...', '6': '.########.|##########|###....###|###.......|#########.|##########|###....###|###....###|##########|.########.', '5': '##########|##########|###.......|#########.|##########|.......###|.......###|###....###|##########|.########.', '9': '.########.|##########|###....###|###....###|##########|.#########|.......###|###....###|##########|.########.', '4': '......###.|.....####.|....#####.|...##.###.|..##..###.|.##...###.|##########|##########|......###.|......###.'}
def line(t, y):
    w = sum({'I': 3, ' ': 4}.get(k, 6) for k in t) - 1; x = (W - w) // 2
    for k in t:
        if k != ' ': put(G[k].split('|'), x, y)
        x += {'I': 3, ' ': 4}.get(k, 6)
line('KING OF', 1); line('FIGHTERS', 10)
for y in range(19, 32):
    for x in range(W): g[y][x] = 1
for i, k in enumerate('97'): put(N[k].split('|'), 13 + i * 12, 20, 0)
open(sys.argv[1], 'w').write('/* gerado por tools/mkvmu.py: "." e ponto aceso */\nstatic const char vmu_logo[] =\n' + '\n'.join('    "%s"' % ''.join('.' if v else ' ' for v in r) for r in g) + ';\n')
if len(sys.argv) > 2:
    Z = 12; on, off = b'\x20\x28\x48', b'\xa8\xc8\xb0'
    raw = b''.join((b'\0' + b''.join((on if v else off) * (Z - 1) + off for v in r)) * 1 for r in g for _ in range(Z))
    c = lambda t, d: struct.pack('>I', len(d)) + t + d + struct.pack('>I', zlib.crc32(t + d))
    open(sys.argv[2], 'wb').write(b'\x89PNG\r\n\x1a\n' + c(b'IHDR', struct.pack('>IIBBBBB', W * Z, H * Z, 8, 2, 0, 0, 0)) + c(b'IDAT', zlib.compress(raw)) + c(b'IEND', b''))
