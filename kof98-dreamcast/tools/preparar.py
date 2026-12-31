#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""Acha a ROM e a BIOS, confere cada arquivo e monta a pasta rom:  preparar.py ROM
Procura em roms/, na pasta do jogo, em ../roms/ e na pasta do jogo original (clones): .zip, .7z ou arquivos soltos. O que vale e o conteudo (CRC-32), nao o nome."""
import sys, os, glob, zlib, zipfile, shutil, subprocess
AQUI = os.path.dirname(os.path.abspath(__file__)); RAIZ = os.path.dirname(AQUI); sys.path.insert(0, AQUI)
import un7z
O = os.path.abspath(sys.argv[1]); TMP = os.path.join(RAIZ, 'build', 'aberta')
lista = {'jogo': [], 'bios': []}; conj = '?'
for l in open(os.path.join(AQUI, 'arquivos.txt')):
    c = l.split()
    if not c or c[0][0] == '#': continue
    if c[0] == 'conjunto': conj = c[1]
    else: lista[c[0]].append((c[1], int(c[2]), int(c[3], 16)) if c[3:] else (c[1], c[1].lower(), None))      # sem CRC: vale o nome
falta = {}
for g, v in lista.items():
    for n, t, c in v: falta.setdefault((t, c), []).append((g, n))
for g in lista: shutil.rmtree(os.path.join(TMP, g), True); os.makedirs(os.path.join(TMP, g))
def tenta(d, nome):
    for k in ((len(d), zlib.crc32(d)), (os.path.basename(nome).lower(), None)):
        for g, n in falta.pop(k, ()): open(os.path.join(TMP, g, n), 'wb').write(d)
def pacote(p):
    if p.lower().endswith('.zip'):
        with zipfile.ZipFile(p) as z:
            for i in z.infolist():
                if (i.file_size, i.CRC) in falta or (os.path.basename(i.filename).lower(), None) in falta: tenta(z.read(i), i.filename)
    else:
        for n, d in un7z.abre(p): tenta(d, n)
vistos = []; ruins = []
nomes = conj.split('/') + ['neogeo']
def ordem(p): b = os.path.basename(p).lower().rsplit('.', 1)[0]; return (nomes.index(b) if b in nomes else 99, p)
PASTAS = [os.path.join(RAIZ, 'roms'), RAIZ, os.path.join(RAIZ, '..', 'roms')] + [os.path.join(RAIZ, '..', c + '-dreamcast') for c in nomes]
for d in PASTAS:
    ps = [p for p in glob.glob(os.path.join(d, '**', '*') if d.endswith('roms') else os.path.join(d, '*'), recursive=True) if os.path.isfile(p)]
    comum = os.path.realpath(d) == os.path.realpath(os.path.join(RAIZ, '..', 'roms'))
    for p in sorted(ps, key=ordem):
        if not falta: break
        e = p.lower().rsplit('.', 1)[-1]
        if e in ('zip', '7z'):
            if comum and ordem(p)[0] == 99: continue                     # na pasta comum so abre os pacotes deste jogo
            print('abrindo', os.path.relpath(p, RAIZ), flush=True); vistos.append(p)
            try: pacote(p)
            except Exception as x: ruins.append((p, x))
        elif os.path.getsize(p) in {t for t, _ in falta} or os.path.basename(p).lower() in {t for t, _ in falta}: tenta(open(p, 'rb').read(), p)
if falta:
    print('\nFALTAM ARQUIVOS:')
    for g, t in (('jogo', 'ROM do jogo (%s)' % ' + '.join('%s.zip ou %s.7z' % (c, c) for c in conj.split('/'))), ('bios', 'BIOS (neogeo.zip ou neogeo.7z)')):
        f = sorted(((n, k) for k, v in falta.items() for h, n in v if h == g), key=lambda x: x[0])
        if f: print(' ', t); [print('    %-18s %9d bytes  CRC %08x' % (n, *k) if k[1] is not None else '    ' + n) for n, k in f]
    for p, x in ruins: print('  nao consegui abrir %s (%s): abra com o 7-Zip e ponha os arquivos soltos em roms/' % (os.path.basename(p), x))
    sys.exit('Ponha os pacotes na pasta roms/ e rode de novo. Se a ROM esta la, ela e de outra versao: confira os CRC acima.')
os.makedirs(O, exist_ok=True); J, B = os.path.join(TMP, 'jogo'), os.path.join(TMP, 'bios')
def py(*a):
    if subprocess.call([sys.executable, os.path.join(AQUI, a[0])] + list(a[1:])): sys.exit('falhou: ' + a[0])
print('montando a pasta rom', flush=True)
if os.path.exists(os.path.join(AQUI, 'k3prog.py')): py('k3prog.py', J, os.path.join(O, 'p1.bin')); py('mkrom.py', J, B, O)
else: py('mkrom.py', J, O); py('mkbios.py', B, O)
shutil.rmtree(TMP, True); open(os.path.join(O, 'pronta'), 'w').write(conj + '\n')
