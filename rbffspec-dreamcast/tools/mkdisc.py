#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""GDI de 4 faixas, como o do KOF XI (a 3 com o IP.BIN e o diretorio, a 4 com os arquivos):  mkdisc.py 1ST_READ.BIN MAT.DAT IP.BIN PASTA_COM_TRACK01_02 SAIDA
O diretorio raiz vai sem extensoes (com os campos SP/NM o console real reinicia no boot; visto no KOF 2002 UM)."""
import sys, os, struct, shutil
B, D, I, T, O = sys.argv[1:6]
BASE, PRG, DAT = 45000, 450000, 451000
b, d, ip = open(B, 'rb').read(), open(D, 'rb').read(), bytearray(open(I, 'rb').read())
if len(ip) != 0x8000: sys.exit('IP.BIN')
ip[0x40:0x4a] = b'RBS-DC    '; ip[0x80:0x100] = b'REAL BOUT FATAL FURY SPECIAL'.ljust(128)
def crc(x):
    n = 0xffff
    for c in x:
        n ^= c << 8
        for _ in range(8): n = (n << 1 ^ 4129 if n & 0x8000 else n << 1) & 0xffff
    return n
ip[0x20:0x24] = b'%04X' % crc(ip[0x40:0x50])
both = lambda v: struct.pack('<I', v) + struct.pack('>I', v)
b16 = lambda v: struct.pack('<H', v) + struct.pack('>H', v)
date = bytes((126, 12, 25, 12, 0, 0, 0))
def rec(name, lba, size, fl):
    n = 33 + len(name); n += n & 1
    return (bytes((n, 0)) + both(lba) + both(size) + date + bytes((fl, 0, 0)) + b16(1) + bytes((len(name),)) + name).ljust(n, b'\0')
s = lambda t, n: t.encode().ljust(n)
total = DAT - PRG + (len(d) + 2047) // 2048
root = rec(b'\0', BASE + 20, 2048, 2) + rec(b'\1', BASE + 20, 2048, 2) + rec(b'1ST_READ.BIN;1', PRG, len(b), 0) + rec(b'MAT.DAT;1', DAT, len(d), 0)
pt = lambda e: bytes((1, 0)) + struct.pack(e + 'I', BASE + 20) + struct.pack(e + 'H', 1) + b'\0\0'
pvd = b'\1CD001\1\0' + s('SEGAKATANA', 32) + s('REAL_BOUT_FATAL_FURY_SPECIAL', 32) + bytes(8) + both(PRG + total) + bytes(32) + b16(1) + b16(1) + b16(2048) + both(10)
pvd += struct.pack('<II', BASE + 18, 0) + struct.pack('>II', BASE + 19, 0) + rec(b'\0', BASE + 20, 2048, 2)
pvd += b' ' * (813 - len(pvd)) + (b'2026122512000000\0' * 2) + b'0' * 16 + b'\0' + b'0' * 16 + b'\0' + b'\1\0'
if len(b) > (DAT - PRG - 16) * 2048: sys.exit('programa grande demais')
os.makedirs(O, exist_ok=True)
with open(os.path.join(O, 'track03.iso'), 'wb') as f:
    f.write(ip)
    for x in (pvd, b'\xffCD001\1', pt('<'), pt('>'), root): f.write(x.ljust(2048, b'\0'))
    f.seek(600 * 2048 - 1); f.write(b'\0')
with open(os.path.join(O, 'track04.iso'), 'wb') as f:
    f.write(b); f.seek((DAT - PRG) * 2048); f.write(d)
    f.write(bytes(2048 * (300 + -total % 32)))         # sobra: ler ate o ultimo setor da faixa falha no GDEMU
for t in ('track01.iso', 'track02.raw'): shutil.copyfile(os.path.join(T, t), os.path.join(O, t))
open(os.path.join(O, 'disc.gdi'), 'w', newline='\n').write('4\n1 0 4 2048 track01.iso 0\n2 450 0 2352 track02.raw 0\n3 45000 4 2048 track03.iso 0\n4 450000 4 2048 track04.iso 0\n')
print('disco em', O)
