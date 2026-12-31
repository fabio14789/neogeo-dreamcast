#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""Converte o GDI de um port de Neo Geo deste projeto em CDI, para USB-GDROM:  gdi2cdi.py PASTA_DO_GDI [SAIDA.cdi]
O CDI tem duas sessoes, como os do cdi4dc (SiZiOUS, GPL-3.0): uma faixa de audio vazia e a de dados no setor 11702.
Mudam: o programa vai embaralhado, como o console espera de um CD; os enderecos de leitura do disco; e o indice dos arquivos."""
import sys, os, re, struct
import numpy as np
BASE, VELHO = 11702, 451000                                               # setor da segunda sessao; setor dos dados no GDI
class Erro(Exception): pass
u32 = lambda b, p: struct.unpack_from('<I', b, p)[0]
both = lambda v: struct.pack('<I', v) + struct.pack('>I', v)

def faixas(pasta):
    """le o .gdi e devolve uma funcao que le setores de 2048 bytes pelo numero"""
    g = [f for f in sorted(os.listdir(pasta)) if f.lower().endswith('.gdi')]
    if not g: raise Erro('nao ha arquivo .gdi nesta pasta')
    t = []
    for l in open(os.path.join(pasta, g[0]), encoding='latin-1').read().splitlines()[1:]:
        m = re.match(r'\s*(\d+)\s+(\d+)\s+(\d+)\s+(\d+)\s+(?:"([^"]+)"|(\S+))\s+(\d+)', l)
        if m and m[3] == '4': t.append((int(m[2]), int(m[4]), os.path.join(pasta, m[5] or m[6]), int(m[7])))
    t = [x for x in t if x[0] >= 45000]
    if not t: raise Erro('o .gdi nao tem a faixa de dados do jogo')
    def le(lba, n):
        for ini, tam, arq, off in reversed(t):
            if lba >= ini:
                with open(arq, 'rb') as f:
                    f.seek(off + (lba - ini) * tam); b = f.read(n * tam)
                if tam == 2048: return b
                a = np.frombuffer(b, 'u1'); a = a[:len(a) // tam * tam].reshape(-1, tam)
                return a[:, 16:2064].tobytes() if tam == 2352 else a[:, 8:2056].tobytes()
        raise Erro('setor %d fora das faixas' % lba)
    return le

def embaralha(d):
    """a ordem que o console desfaz ao ligar por CD (como o scramble do KallistiOS)"""
    o = bytearray(); s = len(d) & 0xffff; at = 0; n = len(d); t = 2048 * 1024
    while t >= 32:
        while n >= t:
            k = t // 32; idx = list(range(k))
            for i in range(k - 1, -1, -1):
                s = (s * 2109 + 9273) & 0x7fff; x = ((s + 0xc000 & 0xffff) * i) >> 16
                idx[i], idx[x] = idx[x], idx[i]; p = at + 32 * idx[i]; o += d[p:p + 32]
            n -= t; at += t
        t >>= 1
    return bytes(o) + d[at:]

def monta_iso(pasta):
    """imagem de 2048 bytes por setor da segunda sessao, com o nome do jogo"""
    le = faixas(pasta); cab = bytearray(le(45000, 21 + 4))
    if cab[:16] != b'SEGA SEGAKATANA ': raise Erro('a faixa 3 nao e de um disco de Dreamcast')
    nome = bytes(cab[0x80:0x100]).decode('latin-1').strip()
    pvd = 16 * 2048
    if cab[pvd:pvd + 6] != b'\1CD001': raise Erro('nao achei o indice do disco')
    raiz = u32(cab, pvd + 158) - 45000
    if raiz != 20: raise Erro('este disco nao e um port individual de Neo Geo deste projeto')
    arq = {}; p = raiz * 2048
    while cab[p]:
        n = bytes(cab[p + 33:p + 33 + cab[p + 32]])
        if len(n) > 1: arq[n.decode('latin-1').split(';')[0]] = (p, u32(cab, p + 2), u32(cab, p + 10))
        p += cab[p]
    dat = [n for n, a in arq.items() if n.endswith('.DAT') and a[1] == VELHO]
    if len(arq) > 2 and any(re.match(r'J\d+\.DAT', n) for n in arq): raise Erro('coletaneas nao cabem em um CDI; converta os jogos separados')
    if len(arq) != 2 or '1ST_READ.BIN' not in arq or not dat: raise Erro('este disco nao e um port individual de Neo Geo deste projeto')
    (pr, lb, tb), (dr, ld, td) = arq['1ST_READ.BIN'], arq[dat[0]]
    prog = bytearray(le(lb, (tb + 2047) // 2048)[:tb]); dados = le(ld, (td + 2047) // 2048)
    if len(prog) != tb or len(dados) < td: raise Erro('a faixa 4 esta incompleta: copie o GDI de novo')
    a_prog = BASE + 24; a_dat = (a_prog + (tb + 2047) // 2048 + 31) // 32 * 32
    pal = np.frombuffer(prog[:tb & ~3], '<u4'); onde = np.nonzero(pal == VELHO + 150)[0].tolist()
    if not 1 <= len(onde) <= 8: raise Erro('programa diferente do esperado (%d enderecos)' % len(onde))
    for i in onde: struct.pack_into('<I', prog, i * 4, a_dat + 150)
    cab = cab[:24 * 2048]; cab[21 * 2048:] = bytes(3 * 2048)
    cab[0x20:0x30] = bytes(cab[0x20:0x30]).replace(b'GD-ROM', b'CD-ROM')
    dados = dados.ljust((td + 2047) // 2048 * 2048, b'\0'); fim = a_dat + len(dados) // 2048 + 300
    cab[pvd + 80:pvd + 88] = both(fim - BASE)
    struct.pack_into('<I', cab, pvd + 140, u32(cab, pvd + 140) - 45000 + BASE); struct.pack_into('>I', cab, pvd + 148, struct.unpack_from('>I', cab, pvd + 148)[0] - 45000 + BASE)
    struct.pack_into('<I', cab, 18 * 2048 + 2, BASE + raiz); struct.pack_into('>I', cab, 19 * 2048 + 2, BASE + raiz)
    r = raiz * 2048
    for q, l in ((pvd + 156, BASE + raiz), (r, BASE + raiz), (r + cab[r], BASE + raiz), (pr, a_prog), (dr, a_dat)): cab[q + 2:q + 10] = both(l)
    iso = bytes(cab) + embaralha(prog); iso = iso.ljust((a_dat - BASE) * 2048, b'\0') + dados + bytes(300 * 2048)
    return nome, iso

def tabelas():
    f = np.zeros(256, 'u1'); b = np.zeros(256, 'u1'); e = np.zeros(256, 'u4')
    for i in range(256):
        j = (i << 1) ^ (0x11d if i & 128 else 0); f[i] = j; b[i ^ j] = i; x = i
        for _ in range(8): x = x >> 1 ^ (0xd8018001 if x & 1 else 0)
        e[i] = x
    return f, b, e
F, B, E = tabelas()
def setores(dados):
    """Mode 2 Form 1, 2336 bytes: subcabecalho zerado (como no cdi4dc), dados, EDC e ECC"""
    n = len(dados) // 2048; s = np.zeros((n, 2340), 'u1')                 # 4 bytes de cabecalho zerados + 2336
    s[:, 12:2060] = np.frombuffer(dados, 'u1').reshape(n, 2048)
    c = np.zeros(n, 'u4')
    for i in range(4, 2060): c = c >> 8 ^ E[(c ^ s[:, i]) & 255]
    s[:, 2060:2064] = c.astype('<u4').view('u1').reshape(n, 4)
    for maj, mi, mm, inc, at in ((86, 24, 2, 86, 2064), (52, 43, 86, 88, 2236)):
        m = np.arange(maj); ix = (m >> 1) * mm + (m & 1); tam = maj * mi; a = np.zeros((n, maj), 'u1'); b = a.copy()
        for _ in range(mi): t = s[:, ix]; a ^= t; b ^= t; a = F[a]; ix = (ix + inc) % tam
        a = B[F[a] ^ b]; s[:, at:at + maj] = a; s[:, at + maj:at + 2 * maj] = a ^ b
    return s[:, 4:].tobytes()

def rodape(n, volume):
    """o indice do CDI (versao 3.5), igual ao do cdi4dc. n: setores da faixa de dados"""
    marca = bytes((0, 0, 1, 0, 0, 0, 255, 255, 255, 255)) * 2; arq = b'disc.cdi'
    def bloco(tam, *v):
        b = bytearray(tam)
        for at, x in v: b[at:at + len(x)] = x
        return bytes(b)
    d = lambda v: struct.pack('<I', v)
    ini = marca + b'\xab\0\x10\2' + bytes((len(arq),)) + arq + bloco(31, (11, b'\2'), (22, b'\x80\x40\x7e\5'), (29, b'\x98'))
    comum = ((0, b'\2'), (2, b'\x96'), (0x5a, b'\xff' * 8), (0x62, b'\1'), (0x66, b'\x80'), (0x6a, b'\2'), (0x6e, b'\x10'), (0x72, b'\x44\xac'), (0xa0, b'\xff' * 4))
    som = bloco(195, *comum, (6, d(302)), (0x24, d(452)), (0x38, b'\2'), (0x41, d(452)), (0xbd, b'\1'))
    dado = bloco(195, *comum, (6, d(n)), (0x10, b'\2'), (0x18, b'\1'), (0x20, d(BASE)), (0x24, d(n + 150)), (0x38, b'\1'), (0x3c, b'\4'), (0x41, d(n + 150)), (0xb0, b'\2'), (0xb8, d(BASE)))
    r = b'\2\0\1\0\0\0\0\0' + ini + som + ini + dado + ini + d(301 + BASE + n - 1 - 150) + bytes((len(volume),)) + volume
    r += bloco(42, (1, b'\1'), (5, b'\1'), (0x26, b'\6'), (0x29, b'\x80'))
    return r + d(len(r) + 4)
G1 = bytearray(2336); G1[2] = G1[6] = 0x20; G1[0x91c:0x920] = b'\x3f\x13\xb0\xbe'
G2 = setores(b'TDI\1P\1\2\2\2\x80\xff\xff\xff'.ljust(2048, b'\0'))                                             # setor de emenda entre as faixas

def grava(iso, saida, aviso=lambda p: None):
    n = len(iso) // 2048 + 2; vol = iso[0x8028:0x8048]
    with open(saida, 'wb') as f:
        f.write(bytes(352800 + 710304)); f.write(bytes(G1) * 75 + G2 * 75)
        for i in range(0, len(iso), 2048 * 1024): f.write(setores(iso[i:i + 2048 * 1024])); aviso(min(100, (i + 2048 * 1024) * 100 // len(iso)))
        f.write(bytes(G1) * 2); f.write(rodape(n, vol))

if __name__ == '__main__':
    if len(sys.argv) < 2: sys.exit(__doc__)
    try:
        nome, iso = monta_iso(sys.argv[1]); saida = sys.argv[2] if len(sys.argv) > 2 else re.sub(r'[^\w .-]', '', nome) + '.cdi'
        print(nome); grava(iso, saida, lambda p: print('\r%d%%' % p, end='', flush=True)); print('\nPRONTO:', saida, '(%d MB)' % (os.path.getsize(saida) >> 20))
    except Erro as e: sys.exit('ERRO: %s' % e)
