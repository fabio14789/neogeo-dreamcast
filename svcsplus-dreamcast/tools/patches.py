# SPDX-License-Identifier: GPL-3.0-only
"""Mudancas no programa do jogo. O SVC tem duas grades de selecao: a do fliperama (0A565E) e a de console (0A553E), com os 12 secretos.
Aqui as duas rotinas da selecao (movimento e lugar do cursor) passam a usar a segunda."""
PATCHES = [(0x00DCF8, '000a565e', '000a553e'), (0x00DEBC, '000a565e', '000a553e')]
# Super Plus em modo console (AES): o logo que pisca na abertura continuava na selecao e na luta; agora some quando a BIOS diz "jogo em andamento" (10FDAF = 2)
PLUS = [(0x0FC9D4, '08390001 0010ab8a 66000008', '4eb9000fd400 4e71 66000008'),
        (0x0FD400, 'ff' * 24, '08390001 0010ab8a 6600000c 10390010fdaf 02000002 4e75'),
        # Practice: a escolha do primeiro lutador (etapa D892) tambem mostra os 12 retratos a mais, como a etapa normal (D8D8)
        (0x0FD420, 'ff' * 26, '0cb90000d8d80010a600 6700000c 0cb90000d8920010a600 4e75'),
        (0x0E9750, '0cb90000d8d80010a600', '4eb9000fd420 4e714e71'), (0x0FB234, '0c800000d8d8', '4eb9000fd420')]
def apply(prog, big=False):
    """prog: bytes do p1.bin (palavras little-endian); big=True se ja estiver em big-endian"""
    b = bytearray(prog); x = 0 if big else 1
    for at, old, new in PLUS if b[0x9e91 ^ x] == 0x0f else PATCHES:          # o Super Plus ja traz os 36 na grade
        for i, (o, n) in enumerate(zip(bytes.fromhex(old), bytes.fromhex(new))):
            if b[(at + i) ^ x] != o: raise SystemExit('programa diferente do esperado em %06X' % (at + i))
            b[(at + i) ^ x] = n
    return bytes(b)
if __name__ == '__main__':                                               # patches.py P1.BIN SAIDA : primeiro MB ja mudado, em big-endian, para o gen68k.py
    import sys
    d = bytearray(apply(open(sys.argv[1], 'rb').read(0x100000))); d[0::2], d[1::2] = d[1::2], d[0::2]; open(sys.argv[2], 'wb').write(d)
