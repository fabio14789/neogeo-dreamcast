#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""Gera o 68000 do port: o interpretador (gen/m68k_ops.c) e, das partes mais usadas do jogo, codigo C convertido (gen/native.c).

  gen68k.py interp SAIDA.c
  gen68k.py native PROGRAMA.bin HISTOGRAMA.txt SAIDA.c [cobertura%]

Uma so descricao das instrucoes (emit) serve aos dois: no interpretador os registradores vem do opcode e as palavras extras do
programa; no codigo convertido tudo isso ja e constante. PROGRAMA.bin: o primeiro MB em ordem big-endian. HISTOGRAMA: "endereco(hex) vezes".
"""
import sys, struct

EAC = {0: [0,0,4,4,6,8,10,8,12,8,10,4], 1: [0,0,4,4,6,8,10,8,12,8,10,4], 2: [0,0,8,8,10,12,14,12,16,12,14,8]}
BITS = [8, 16, 32]
MASK = ['0xffu', '0xffffu', '0xffffffffu']
CC = ['1','0','(!fc&&fz)','(fc||!fz)','!fc','fc','fz','!fz','((s32)fv>=0)','((s32)fv<0)','((s32)fn>=0)','((s32)fn<0)',
      '((s32)(fn^fv)>=0)','((s32)(fn^fv)<0)','(fz&&(s32)(fn^fv)>=0)','(!fz||(s32)(fn^fv)<0)']

def mi(mode, reg): return mode if mode < 7 else 7 + reg

class Bad(Exception): pass

class E:
    """native: self.op real, self.at endereco; senao interpretador com op simbolico"""
    def __init__(s, op, native=False, at=0, rom=None):
        s.op, s.native, s.at, s.rom = op, native, at, rom
        s.pc = at + 2
        s.o = []; s.cyc = 0; s.n = 0; s.end = None       # end: como o fluxo sai (native)
        s.used = set()
        s.mode, s.reg, s.rx = op >> 3 & 7, op & 7, op >> 9 & 7
    def p(s, x): s.o.append(x)
    def t(s, expr, ty='u32'):
        s.n += 1; v = 't%d' % s.n; s.p('%s %s=%s;' % (ty, v, expr)); return v
    def D(s, f):
        n = {'y': s.reg, 'x': s.rx}.get(f, f)
        if s.native: s.used.add('d%d' % n); return 'd%d' % n
        return 'cpu.d[op&7]' if f == 'y' else 'cpu.d[op>>9&7]' if f == 'x' else 'cpu.d[%d]' % f
    def A(s, f):
        n = {'y': s.reg, 'x': s.rx}.get(f, f)
        if s.native: s.used.add('a%d' % n); return 'a%d' % n
        return 'cpu.a[op&7]' if f == 'y' else 'cpu.a[op>>9&7]' if f == 'x' else 'cpu.a[%d]' % f
    def w16(s):
        if s.native:
            v = s.rom[s.pc] << 8 | s.rom[s.pc+1]; s.pc += 2; return v
        return s.t('*pc++')
    def imm(s, size):
        if s.native:
            v = s.w16()
            if size == 2: v = v << 16 | s.w16()
            elif size == 0: v &= 0xff
            return '0x%xu' % v
        if size == 2:
            s.p('pc+=2;'); return s.t('(u32)pc[-2]<<16|pc[-1]')
        return s.t('*pc++&0xff' if size == 0 else '*pc++')
    def disp16(s):
        if s.native:
            v = s.w16(); return v - 65536 if v & 0x8000 else v
        return s.t('(s16)*pc++', 's32')
    def pcaddr(s): return '0x%xu' % s.pc if s.native else 'PCADDR(pc)'
    def ix(s, base):
        if s.native:
            e = s.w16(); r = e >> 12 & 7; d = e & 0xff; d = d - 256 if d & 128 else d
            x = s.A(r) if e & 0x8000 else s.D(r)
            return '%s+%s+(%d)' % (base, x if e & 0x800 else '(u32)(s32)(s16)%s' % x, d)
        e = s.t('*pc++')
        x = s.t('cpu.r[%s>>12]' % e)
        return '%s+(%s&0x800?%s:(u32)(s32)(s16)%s)+(u32)(s32)(s8)%s' % (base, e, x, x, e)
    def ea(s, size, f='y', mode=None, reg=None, quiet=False):
        """endereco efetivo numa variavel"""
        mode = s.mode if mode is None else mode; reg = s.reg if reg is None else reg
        step = [1, 2, 4][size]
        if size == 0 and reg == 7: step = 2
        if mode == 2: return s.t(s.A(f))
        if mode == 3:
            v = s.t(s.A(f)); s.p('%s+=%d;' % (s.A(f), step)); return v
        if mode == 4: s.p('%s-=%d;' % (s.A(f), step)); return s.t(s.A(f))
        if mode == 5: d = s.disp16(); return s.t('%s+(%s)' % (s.A(f), d))
        if mode == 6: return s.t(s.ix(s.A(f)))
        if mode == 7:
            if reg == 0:
                d = s.disp16(); return '0x%xu' % (d & 0xffffffff) if s.native else s.t('(u32)%s' % d)
            if reg == 1: return s.imm(2)
            if reg == 2:
                b = s.pc if s.native else s.t('PCADDR(pc)'); d = s.disp16()
                return '0x%xu' % (b + d & 0xffffffff) if s.native else s.t('%s+%s' % (b, d))
            if reg == 3:
                b = '0x%xu' % s.pc if s.native else s.t('PCADDR(pc)'); return s.t(s.ix(b))
        raise Bad('ea')
    def rd(s, a, size): return s.t('R%d(%s)' % (BITS[size], a))
    def wr(s, a, v, size): s.p('W%d(%s,%s);' % (BITS[size], a, v))
    def load(s, size, f='y'):
        """(valor zero-estendido, lugar)"""
        m = s.mode
        if m == 0:
            return s.t(s.D(f) if size == 2 else '%s&%s' % (s.D(f), MASK[size])), ('d', f)
        if m == 1:
            return s.t(s.A(f) if size == 2 else '%s&0xffffu' % s.A(f)), ('a', f)
        if m == 7 and s.reg == 4: return s.imm(size), None
        a = s.ea(size, f); return s.rd(a, size), ('m', a)
    def store(s, pl, v, size):
        if pl[0] == 'd':
            d = s.D(pl[1])
            s.p('%s=%s;' % (d, v) if size == 2 else '%s=(%s&~%s)|((%s)&%s);' % (d, d, MASK[size], v, MASK[size]))
        else: s.wr(pl[1], v, size)
    def nz(s, v, size): s.p('fn=fz=%s;' % (v if size == 2 else '(u32)(%s)<<%d' % (v, 32 - BITS[size])))
    def logic(s, v, size): s.nz(v, size); s.p('fv=0;fc=0;')
    def add(s, x, y, size, wx=False):
        b = BITS[size]
        r = s.t('%s+%s%s' % (x, y, '+fx' if wx else ''))
        if size == 2:
            s.p('fc=%s;fv=(%s^%s)&(%s^%s);' % (('((%s&%s)|((%s|%s)&~%s))>>31' % (x, y, x, y, r)) if wx else '%s<%s' % (r, x), x, r, y, r))
        else: s.p('fc=%s>>%d;fv=((%s^%s)&(%s^%s))<<%d;' % (r, b, x, r, y, r, 32 - b))
        s.p('fx=fc;')
        if wx: s.p('fn=%s<<%d;fz|=fn;' % (r, 32 - b))
        else: s.nz(r, size)
        return r
    def sub(s, d, v, size, wx=False, setx=True):
        b = BITS[size]
        r = s.t('%s-%s%s' % (d, v, '-fx' if wx else ''))
        if size == 2:
            s.p('fc=%s;fv=(%s^%s)&(%s^%s);' % (('((%s&~%s)|((%s|~%s)&%s))>>31' % (v, d, v, d, r)) if wx else '%s<%s' % (d, v), d, v, d, r))
        else: s.p('fc=%s>>%d&1;fv=((%s^%s)&(%s^%s))<<%d;' % (r, b, d, v, d, r, 32 - b))
        if setx: s.p('fx=fc;')
        if wx: s.p('fn=%s<<%d;fz|=fn;' % (r, 32 - b))
        else: s.nz(r, size)
        return r
    def push(s, v): s.p('%s-=4;' % s.A(7)); s.wr(s.A(7), v, 2)
    def goto(s, addr):                 # addr: inteiro (native) ou expressao
        if s.native and isinstance(addr, int): s.end = ('to', addr); return
        if s.native: s.p('pc=m68k_jump(%s);goto out;' % addr); s.end = ('out',); return
        s.p('pc=m68k_jump(%s);' % addr)

def special(e, why):
    if e.native: raise Bad(why)

def emit(e):
    op, mode, reg, rx = e.op, e.mode, e.reg, e.rx
    size = op >> 6 & 3; top = op >> 12; M = mi(mode, reg)
    if M > 11: raise Bad('modo')
    eac = lambda z: EAC[z][M]
    direct = 2 if mode < 2 or M == 11 else 0
    memalt = 2 <= mode < 7 or (mode == 7 and reg < 2)
    datalt = mode == 0 or memalt
    ctrl = mode in (2, 5, 6) or (mode == 7 and reg < 4)
    qn = (str(rx or 8) if e.native else '((op>>9&7)?(op>>9&7):8u)')
    if top == 0:
        if op & 0x100 and mode == 1:                                             # MOVEP
            a = e.t('%s+(%s)' % (e.A('y'), e.disp16())); n = 4 if op & 0x40 else 2; d = e.D('x')
            if op & 0x80:
                for i in range(n): e.wr('%s+%d' % (a, 2*i), '(%s>>%d)&0xff' % (d, 8*(n-1-i)), 0)
            else:
                v = '|'.join('%s<<%d' % (e.rd('%s+%d' % (a, 2*i), 0), 8*(n-1-i)) for i in range(n))
                e.p('%s=%s;' % (d, v if n == 4 else '(%s&0xffff0000u)|%s' % (d, v)))
            e.cyc += 24 if n == 4 else 16; return
        if not op & 0x100 and op & 0x3f == 0x3c and size < 2 and rx in (0, 1, 5):  # xxxI para CCR/SR
            special(e, 'sr'); v = e.imm(1); o = {0: '|', 1: '&', 5: '^'}[rx]
            if size == 0: e.p('set_ccr(get_sr()%s%s);' % (o, v))
            else: e.p('pc=m68k_set_sr(pc,get_sr()%s%s);' % (o, v))
            e.cyc += 20; return
        if op & 0x100 or rx == 4:                                                # BTST BCHG BCLR BSET
            dyn = bool(op & 0x100); kind = size
            if mode == 1 or (kind and not datalt) or (not dyn and M == 11): raise Bad('bit')
            num = e.D('x') if dyn else e.imm(1)
            if mode == 0:
                b = e.t('1u<<(%s&31)' % num); d = e.D('y'); e.p('fz=%s&%s;' % (d, b))
                if kind: e.p('%s%s;' % (d, ['', '^=%s', '&=~%s', '|=%s'][kind] % b))
                e.cyc += [6, 8, 10, 8][kind] + (0 if dyn else 4) - (2 if kind else 0)
                if kind: e.p('if(%s&0xffff0000u)CYC(2);' % b)
            else:
                b = e.t('1u<<(%s&7)' % num); v, pl = e.load(0); e.p('fz=%s&%s;' % (v, b))
                if kind: e.store(pl, v + ['', '^%s', '&~%s', '|%s'][kind] % b, 0)
                e.cyc += eac(0) + (8 if kind else 4) + (0 if dyn else 4) + (2 if M == 11 else 0)
            return
        if size == 3 or rx == 7 or not datalt: raise Bad('imm')
        i = e.imm(size); v, pl = e.load(size)
        if rx in (0, 1, 5): r = e.t('%s%s%s' % (v, {0: '|', 1: '&', 5: '^'}[rx], i)); e.logic(r, size)
        elif rx == 2: r = e.sub(v, i, size)
        elif rx == 3: r = e.add(v, i, size)
        else: r = e.sub(v, i, size, setx=False)
        if rx != 6:
            e.store(pl, r, size); e.cyc += (16 if size == 2 else 8) if mode == 0 else eac(size) + (20 if size == 2 else 12)
        else: e.cyc += (14 if size == 2 else 8) if mode == 0 else eac(size) + (12 if size == 2 else 8)
        return
    if top in (1, 2, 3):                                                         # MOVE MOVEA
        z = {1: 0, 3: 1, 2: 2}[top]; dm = op >> 6 & 7
        if (z == 0 and (mode == 1 or dm == 1)) or (dm == 7 and rx > 1): raise Bad('move')
        v, _ = e.load(z); e.cyc += 4 + eac(z)
        if dm == 1:
            e.p('%s=%s;' % (e.A('x'), v if z == 2 else '(u32)(s32)(s16)%s' % v)); return
        if dm == 0: e.store(('d', 'x'), v, z)
        else: e.wr(e.ea(z, 'x', dm, rx), v, z)
        e.cyc += EAC[z][mi(dm, rx)] - (2 if dm == 4 else 0); e.logic(v, z); return
    if top == 4:
        if op == 0x4e71: e.cyc += 4; return
        if op == 0x4e75:
            v = e.t('R32(%s)' % e.A(7)); e.p('%s+=4;' % e.A(7)); e.cyc += 16; e.goto(v); return
        if op == 0x4e73:
            special(e, 'rte'); v = e.t('R16(cpu.a[7])'); a = e.t('R32(cpu.a[7]+2)'); e.p('cpu.a[7]+=6;')
            e.p('pc=m68k_jump(%s);pc=m68k_set_sr(pc,%s);' % (a, v)); e.cyc += 20; return
        if op == 0x4e77:
            special(e, 'rtr'); v = e.t('R16(cpu.a[7])'); a = e.t('R32(cpu.a[7]+2)'); e.p('cpu.a[7]+=6;set_ccr(%s);pc=m68k_jump(%s);' % (v, a)); e.cyc += 20; return
        if op == 0x4e70: e.cyc += 132; return
        if op == 0x4e72: special(e, 'stop'); v = e.imm(1); e.p('cpu.stopped=1;pc=m68k_set_sr(pc,%s);if(cpu.stopped)cpu.cyc=0;' % v); e.cyc += 4; return
        if op == 0x4e76: special(e, 'trapv'); e.p('if((s32)fv<0){pc=m68k_exception(pc,7);CYC(30);}'); e.cyc += 4; return
        if op & 0xfff0 == 0x4e40: special(e, 'trap'); e.p('pc=m68k_exception(pc,32+(op&15));'); e.cyc += 34; return
        if op & 0xfff8 == 0x4e50:
            v = e.t(e.A('y')); e.push(v); e.p('%s=%s;' % (e.A('y'), e.A(7))); e.p('%s+=(%s);' % (e.A(7), e.disp16())); e.cyc += 16; return
        if op & 0xfff8 == 0x4e58:
            e.p('%s=%s;' % (e.A(7), e.A('y'))); v = e.t('R32(%s)' % e.A(7)); e.p('%s+=4;%s=%s;' % (e.A(7), e.A('y'), v)); e.cyc += 12; return
        if op & 0xfff0 == 0x4e60:
            special(e, 'usp'); e.p('cpu.a[op&7]=cpu.osp;' if op & 8 else 'cpu.osp=cpu.a[op&7];'); e.cyc += 4; return
        if op & 0xff80 == 0x4e80:
            if not ctrl: raise Bad('jmp')
            a = e.ea(2)
            e.cyc += [0,0,8,0,0,10,14,10,12,10,14,0][M]
            if not op & 0x40: e.push(e.pcaddr()); e.cyc += 8
            if e.native and M in (7, 8, 9):
                if op & 0x40: e.goto(int(a[2:-1], 16)); return
                e.end = ('call', int(a[2:-1], 16)); return
            e.goto(a); return
        if op & 0xf1c0 == 0x41c0:
            if not ctrl: raise Bad('lea')
            a = e.ea(2); e.p('%s=%s;' % (e.A('x'), a)); e.cyc += [0,0,4,0,0,8,12,8,12,8,12,0][M]; return
        if op & 0xf1c0 == 0x4180:
            special(e, 'chk')
            if mode == 1: raise Bad('chk')
            v, _ = e.load(1); d = e.t('(s16)%s' % e.D('x'), 's32')
            e.p('if(%s<0||%s>(s16)%s){fn=%s<0?0x80000000u:0;pc=m68k_exception(pc,6);CYC(28);}' % (d, d, v, d)); e.cyc += 10 + eac(1); return
        h = op & 0xff00
        if h in (0x4000, 0x4200, 0x4400, 0x4600):
            if size == 3:
                if h == 0x4000:
                    special(e, 'sr')
                    if not datalt: raise Bad('sr')
                    if mode == 0: e.store(('d', 'y'), 'get_sr()', 1); e.cyc += 6
                    else: e.wr(e.ea(1), 'get_sr()', 1); e.cyc += 8 + eac(1)
                elif h == 0x4200: raise Bad('clr')
                else:
                    special(e, 'sr')
                    if mode == 1: raise Bad('sr')
                    v, _ = e.load(1); e.p('set_ccr(%s);' % v if h == 0x4400 else 'pc=m68k_set_sr(pc,%s);' % v); e.cyc += 12 + eac(1)
                return
            if not datalt: raise Bad('neg')
            if h == 0x4200:
                if mode == 0: e.store(('d', 'y'), '0', size)
                else: e.wr(e.ea(size), '0', size)
                e.p('fn=fz=fv=fc=0;')
            else:
                v, pl = e.load(size)
                if h == 0x4600: r = e.t('~%s' % v if size == 2 else '~%s&%s' % (v, MASK[size])); e.logic(r, size)
                else: z = e.t('0'); r = e.sub(z, v, size, wx=h == 0x4000)
                e.store(pl, r, size)
            e.cyc += (6 if size == 2 else 4) if mode == 0 else eac(size) + (12 if size == 2 else 8); return
        if h == 0x4800 and size == 0:
            if not datalt: raise Bad('nbcd')
            v, pl = e.load(0); z = e.t('0'); r = e.t('m68k_sbcd(%s,%s,&fx,&fc)' % (v, z)); e.p('fz|=%s;fn=%s<<24;' % (r, r)); e.store(pl, r, 0)
            e.cyc += 6 if mode == 0 else 8 + eac(0); return
        if h == 0x4800 and size == 1:
            if mode == 0: d = e.D('y'); e.p('%s=%s<<16|%s>>16;' % (d, d, d)); e.logic(d, 2); e.cyc += 4
            else:
                if not ctrl: raise Bad('pea')
                a = e.ea(2); e.push(a); e.cyc += [0,0,12,0,0,16,20,16,20,16,20,0][M]
            return
        if h == 0x4800 and mode == 0:
            d = e.D('y')
            if size == 2: e.p('%s=(%s&0xffff0000u)|((u32)(s32)(s8)%s&0xffffu);' % (d, d, d)); e.logic(d, 1)
            else: e.p('%s=(u32)(s32)(s16)%s;' % (d, d)); e.logic(d, 2)
            e.cyc += 4; return
        if h in (0x4800, 0x4c00):                                                # MOVEM
            if size < 2: raise Bad('movem')
            z = size - 1; tor = h == 0x4c00; st = 2 if z == 1 else 4
            if not ((tor and (mode == 3 or ctrl)) or (not tor and (mode == 4 or (ctrl and reg < 2) or mode in (2, 5, 6)))): raise Bad('movem')
            tab = [0,0,12,12,0,16,18,16,20,16,18,0] if tor else [0,0,8,0,8,12,14,12,16,0,0,0]
            l = e.w16(); e.cyc += tab[M]
            regs = lambda i: e.D(i) if i < 8 else e.A(i - 8)
            if not tor and mode == 4:
                a = e.t(e.A('y'))
                if e.native:
                    for i in range(16):
                        if l >> i & 1: e.p('%s-=%d;' % (a, st)); e.wr(a, regs(15 - i), z); e.cyc += 2 * st
                else: e.p('{int i;for(i=15;%s;i--,%s>>=1)if(%s&1){%s-=%d;W%d(%s,cpu.r[i]);CYC(%d);}}' % (l, l, l, a, st, BITS[z], a, 2 * st))
                e.p('%s=%s;' % (e.A('y'), a)); return
            a = e.t(e.A('y')) if mode == 3 else e.ea(2)
            if e.native:
                a = e.t(a)
                for i in range(16):
                    if l >> i & 1:
                        if tor: e.p('%s=%sR%d(%s);' % (regs(i), '(u32)(s32)(s16)' if z == 1 else '', BITS[z], a))
                        else: e.wr(a, regs(i), z)
                        e.p('%s+=%d;' % (a, st)); e.cyc += 2 * st
            elif tor: e.p('{int i;for(i=0;%s;i++,%s>>=1)if(%s&1){cpu.r[i]=%sR%d(%s);%s+=%d;CYC(%d);}}' % (l, l, l, '(u32)(s32)(s16)' if z == 1 else '', BITS[z], a, a, st, 2 * st))
            else: e.p('{int i;for(i=0;%s;i++,%s>>=1)if(%s&1){W%d(%s,cpu.r[i]);%s+=%d;CYC(%d);}}' % (l, l, l, BITS[z], a, a, st, 2 * st))
            if mode == 3: e.p('%s=%s;' % (e.A('y'), a))
            return
        if h == 0x4a00:
            if size == 3:
                if not datalt: raise Bad('tas')
                v, pl = e.load(0); e.logic(v, 0); e.store(pl, '%s|0x80' % v, 0); e.cyc += 4 if mode == 0 else 10 + eac(0)
            else:
                if M == 11 or (mode == 1 and size == 0): raise Bad('tst')
                v, _ = e.load(size); e.logic(v, size); e.cyc += 4 + eac(size)
            return
        raise Bad('4xxx')
    if top == 5:
        cc = op >> 8 & 15
        if size == 3:
            if mode == 1:                                                        # DBcc
                b = e.pc; d = e.D('y')
                if e.native:
                    x = e.disp16(); t = b + x & 0xffffff
                    c = e.t('(%s-1)&0xffffu' % d)
                    if cc == 0: e.cyc += 12; return
                    dec = '%s=(%s&0xffff0000u)|%s;' % (d, d, c)
                    e.cyc += 10
                    e.end = ('br', t, '%s%s!=0xffffu' % ('' if cc == 1 else '(!%s)&&' % CC[cc], c), (dec if cc == 1 else 'if(!%s){%s}' % (CC[cc], dec)), 'CYC(4);' if cc == 1 else 'CYC(%s?2:4);' % CC[cc])
                    return
                e.p('if(%s){pc++;CYC(12);}else{u32 c=(%s-1)&0xffffu;%s=(%s&0xffff0000u)|c;if(c!=0xffffu){pc=(const u16*)((const u8*)pc+(s16)*pc);CYC(10);}else{pc++;CYC(14);}}' % (CC[cc], d, d, d))
                return
            if not datalt: raise Bad('scc')
            v = e.t('%s?0xffu:0' % CC[cc]); 
            if mode == 0: e.store(('d', 'y'), v, 0); e.cyc += 4; e.p('if(%s)CYC(2);' % v)
            else: e.wr(e.ea(0), v, 0); e.cyc += 8 + eac(0)
            return
        if mode == 7 and reg > 1 or (mode == 1 and size == 0): raise Bad('addq')
        if mode == 1: e.p('%s%s=%s;' % (e.A('y'), '-' if op & 0x100 else '+', qn)); e.cyc += 8; return
        v, pl = e.load(size); q = e.t(qn); r = (e.sub if op & 0x100 else e.add)(v, q, size); e.store(pl, r, size)
        e.cyc += (8 if size == 2 else 4) if mode == 0 else eac(size) + (12 if size == 2 else 8); return
    if top == 6:
        cc = op >> 8 & 15; wide = op & 0xff == 0
        if e.native:
            b = e.pc; x = e.disp16() if wide else (op & 0xff) - (256 if op & 0x80 else 0); t = b + x & 0xffffff
            if cc == 1: e.push(e.pcaddr()); e.cyc += 18; e.end = ('call', t); return
            e.cyc += 10
            e.end = ('to', t) if cc == 0 else ('br', t, CC[cc], '', 'CYC(2);' if wide else 'CYC(-2);')
            return
        tgt = '(const u16*)((const u8*)pc+%s)' % ('(s16)*pc' if wide else '(s8)op')
        if cc == 1:
            e.p('{const u16*to=%s;%scpu.a[7]-=4;W32(cpu.a[7],PCADDR(pc));pc=to;}' % (tgt, 'pc++;' if wide else '')); e.cyc += 18
        elif cc == 0: e.p('pc=%s;' % tgt); e.cyc += 10
        else: e.p('if(%s){pc=%s;CYC(10);}else{%sCYC(%d);}' % (CC[cc], tgt, 'pc++;' if wide else '', 12 if wide else 8))
        return
    if top == 7:
        if op & 0x100: raise Bad('moveq')
        v = op & 0xff; v = v - 256 if v & 128 else v
        e.p('%s=%s;' % (e.D('x'), '(u32)(%d)' % v if e.native else '(u32)(s32)(s8)op')); e.logic(e.D('x'), 2); e.cyc += 4; return
    if top in (8, 12):
        an = top == 12
        if size == 3:
            if mode == 1: raise Bad('mul')
            v, _ = e.load(1); d = e.D('x')
            if an:
                if op & 0x100: e.p('%s=(u32)((s32)(s16)%s*(s32)(s16)%s);CYC(38+2*POP16((%s^(%s<<1))&0xffffu));' % (d, d, v, v, v))
                else: e.p('%s=(%s&0xffffu)*%s;CYC(38+2*POP16(%s));' % (d, d, v, v))
                e.logic(d, 2); e.cyc += eac(1); return
            special(e, 'div') if False else None
            if e.native:
                raise Bad('div')
            e.p('if(!%s){fn=fz=0;fz=1;fv=fc=0;pc=m68k_exception(pc,5);CYC(38);}else{%s=m68k_div%s(%s,%s);CYC(%d);}' % (v, d, 's' if op & 0x100 else 'u', d, v, 150 if op & 0x100 else 130))
            e.cyc += eac(1); return
        if op & 0x1f0 == 0x100:
            mem = op & 8
            if mem: e.mode = 4; x = e.rd(e.ea(0, 'y', 4, reg), 0); a = e.ea(0, 'x', 4, rx); y = e.rd(a, 0); pl = ('m', a)
            else: x = e.t('%s&0xffu' % e.D('y')); y = e.t('%s&0xffu' % e.D('x')); pl = ('d', 'x')
            r = e.t('m68k_%sbcd(%s,%s,&fx,&fc)' % ('a' if an else 's', x, y)); e.p('fz|=%s;fn=%s<<24;' % (r, r)); e.store(pl, r, 0); e.cyc += 18 if mem else 6; return
        if an and op & 0x100 and mode < 2:
            a, b = {1: (e.D, e.D) if mode == 0 else (e.A, e.A), 2: (None, None) if mode == 0 else (e.D, e.A)}[size]
            if not a: raise Bad('exg')
            v = e.t(a('x')); e.p('%s=%s;%s=%s;' % (a('x'), b('y'), b('y'), v)); e.cyc += 6; return
        if mode == 1 or (op & 0x100 and not memalt): raise Bad('and')
        v, pl = e.load(size); d = e.D('x'); r = e.t('%s%s%s' % (v, '&' if an else '|', d if size == 2 else '(%s&%s)' % (d, MASK[size]))); e.logic(r, size)
        if op & 0x100: e.store(pl, r, size); e.cyc += eac(size) + (12 if size == 2 else 8)
        else: e.store(('d', 'x'), r, size); e.cyc += eac(size) + (6 + direct if size == 2 else 4)
        return
    if top in (9, 13):
        ad = top == 13
        if size == 3:
            z = 2 if op & 0x100 else 1; v, _ = e.load(z)
            e.p('%s%s=%s;' % (e.A('x'), '+' if ad else '-', v if z == 2 else '(u32)(s32)(s16)%s' % v)); e.cyc += eac(z) + (6 + direct if z == 2 else 8); return
        if op & 0x130 == 0x100:
            if op & 8: x = e.rd(e.ea(size, 'y', 4, reg), size); a = e.ea(size, 'x', 4, rx); y = e.rd(a, size); pl = ('m', a); e.cyc += 30 if size == 2 else 18
            else:
                x = e.t(e.D('y') if size == 2 else '%s&%s' % (e.D('y'), MASK[size])); y = e.t(e.D('x') if size == 2 else '%s&%s' % (e.D('x'), MASK[size])); pl = ('d', 'x'); e.cyc += 8 if size == 2 else 4
            r = (e.add if ad else e.sub)(y, x, size, True); e.store(pl, r, size); return
        if (mode == 1 and size == 0) or (op & 0x100 and not memalt): raise Bad('add')
        v, pl = e.load(size); d = e.t(e.D('x') if size == 2 else '%s&%s' % (e.D('x'), MASK[size]))
        if op & 0x100: r = e.add(v, d, size) if ad else e.sub(v, d, size); e.store(pl, r, size); e.cyc += eac(size) + (12 if size == 2 else 8)
        else: r = e.add(d, v, size) if ad else e.sub(d, v, size); e.store(('d', 'x'), r, size); e.cyc += eac(size) + (6 + direct if size == 2 else 4)
        return
    if top == 11:
        if size == 3:
            z = 2 if op & 0x100 else 1; v, _ = e.load(z)
            if z == 1: v = e.t('(u32)(s32)(s16)%s' % v)
            a = e.t(e.A('x')); e.sub(a, v, 2, setx=False); e.cyc += 6 + eac(z); return
        if not op & 0x100:
            if mode == 1 and size == 0: raise Bad('cmp')
            v, _ = e.load(size); d = e.t(e.D('x') if size == 2 else '%s&%s' % (e.D('x'), MASK[size])); e.sub(d, v, size, setx=False); e.cyc += eac(size) + (6 if size == 2 else 4); return
        if mode == 1:
            x = e.rd(e.ea(size, 'y', 3, reg), size); y = e.rd(e.ea(size, 'x', 3, rx), size); e.sub(y, x, size, setx=False); e.cyc += 20 if size == 2 else 12; return
        if not datalt: raise Bad('eor')
        v, pl = e.load(size); r = e.t('%s^%s' % (v, e.D('x') if size == 2 else '(%s&%s)' % (e.D('x'), MASK[size]))); e.logic(r, size); e.store(pl, r, size)
        e.cyc += (8 if size == 2 else 4) if mode == 0 else eac(size) + (12 if size == 2 else 8); return
    if top == 14:
        L = op & 0x100
        nm = ['AS', 'LS', 'ROX', 'RO']
        if size == 3:
            if rx > 3 or not memalt: raise Bad('sh')
            v, pl = e.load(1); r = e.t('0'); e.p('%s%s(%s,%s,1,16);' % (nm[rx], 'L' if L else 'R', r, v)); e.store(pl, r, 1); e.cyc += 8 + eac(1); return
        k = op >> 3 & 3
        d = e.t(e.D('y') if size == 2 else '%s&%s' % (e.D('y'), MASK[size]))
        reg_count = op & 0x20
        c = e.t('%s&63' % e.D('x')) if reg_count else (qn if e.native else e.t(qn))
        r = e.t('0'); e.p('%s%s(%s,%s,%s,%d);' % (nm[k], 'L' if L else 'R', r, d, c, BITS[size])); e.store(('d', 'y'), r, size)
        e.cyc += 8 if size == 2 else 6
        if e.native and not reg_count: e.cyc += 2 * int(c)
        else: e.p('CYC(2*%s);' % c)
        return
    raise Bad('linha')

def interp(out):
    hs, idx, tab = [], {}, []
    for op in range(0x10000):
        k = canon(op)
        if k not in idx:
            e = E(k)
            try: emit(e); body = ''.join(e.o); idx[k] = len(hs) + 1; hs.append((k, body, e.cyc))
            except Bad: idx[k] = 0
        tab.append(idx[k])
    f = open(out, 'w', newline='\n')
    f.write('/* gerado por tools/gen68k.py: nao editar */\n#include "m68k_int.h"\n#define fn cpu.n\n#define fz cpu.z\n#define fv cpu.v\n#define fc cpu.c\n#define fx cpu.x\n')
    for k, b, c in hs: f.write('static const u16*o%04x(const u16*pc,u32 op){(void)op;%s%sreturn pc;}\n' % (k, b, 'CYC(%d);' % c if c else ''))
    f.write('static const u16*bad(const u16*pc,u32 op){return m68k_illegal(pc,op);}\n')
    f.write('const m68k_fn m68k_handlers[%d]={bad,%s};\n' % (len(hs) + 1, ','.join('o%04x' % k for k, _, _ in hs)))
    # tabela opcode -> handler, comprimida por repeticao
    rl = []
    for v in tab:
        if rl and rl[-1][0] == v and rl[-1][1] < 65535: rl[-1][1] += 1
        else: rl.append([v, 1])
    f.write('const u16 m68k_rle[]={%s};\nconst unsigned m68k_rle_n=%d;\n' % (','.join('%d,%d' % (a, n) for a, n in rl), len(rl)))
    print('interpretador: %d rotinas, tabela %d pares' % (len(hs), len(rl)))

def canon(op):
    """o mesmo opcode com os registradores que o handler le do proprio opcode zerados (menos os que mudam o codigo)"""
    top, mode, reg, rx = op >> 12, op >> 3 & 7, op & 7, op >> 9 & 7
    k = op
    sz = op >> 6 & 3
    if op & 0xfff0 == 0x4e40: return 0x4e40
    if op & 0xff80 == 0x4e00 and not (0x4e50 <= op < 0x4e70): return op
    if top == 6: return op & 0xff00 | (0 if op & 0xff == 0 else 2)
    if top == 7: return op & 0xf100
    byte = {1: True, 2: False, 3: False}.get(top, sz == 0)
    if (top == 5 and sz == 3) or op & 0xffc0 == 0x4ac0 or (top == 0 and (op & 0x100 or rx == 4)): byte = True
    if top == 14 and sz != 3: k &= ~7
    elif mode < 7 and not (byte and mode in (3, 4) and reg == 7): k &= ~7
    if top in (8, 12) and op & 0x1f0 == 0x100 and op & 8:             # ABCD/SBCD -(A),-(A)
        return op & 0xf1f8 | (7 if reg == 7 else 0) | (7 << 9 if rx == 7 else 0)
    if top in (9, 13) and op & 0x1f8 == 0x108: return op & 0xf1f8 | (7 if reg == 7 else 0) | (7 << 9 if rx == 7 else 0)
    if top == 11 and op & 0x1f8 == 0x108: return op & 0xf1f8 | (7 if reg == 7 else 0) | (7 << 9 if rx == 7 else 0)
    if top in (1, 2, 3):
        dm = op >> 6 & 7
        if dm < 7 and not (byte and dm in (3, 4) and rx == 7): k &= ~0xe00
    elif top == 0: k = k & ~0xe00 if op & 0x100 else k
    elif top == 4: k = k & ~0xe00 if op & 0x1c0 in (0x1c0, 0x180) and op & 0x100 else k
    elif top == 5: k = k if sz == 3 else k & ~0xe00
    elif top == 14: k = k if sz == 3 else k & ~0xe00
    elif top in (8, 9, 11, 12, 13): k &= ~0xe00
    return k

# ---------------------------------------------------------------- codigo convertido
IDLES = (0x39068, 0x390ee, 0x39470, 0x394ac, 0x394e0)      # lacos de espera deste jogo

def native(prog, hist, out, cover):
    rom = open(prog, 'rb').read()
    H = {}
    for l in open(hist):
        a, n = l.split(); H[int(a, 16)] = int(n)
    H = {a: n for a, n in H.items() if a >= 0x200 and a >> 20 != 1}     # (100000-1FFFFF e a memoria)
    total = sum(H.values()); acc = 0; hot = set()
    for a, n in sorted(H.items(), key=lambda x: -x[1]):
        if acc >= total * cover / 100: break
        acc += n; hot.add(a)
    ins = {}                                                  # endereco -> E emitido
    def dec(a):
        if a in ins: return ins[a]
        e = E(rom[a] << 8 | rom[a+1], True, a, rom)
        try: emit(e)
        except (Bad, IndexError): e = None
        ins[a] = e; return e
    good = {a for a in hot if dec(a)}
    leaders = {int(x, 16) for x in open(hist + '.seeds').read().split()} & good
    after = set()
    for a in hot:
        e = ins[a]
        if e is None: after.add(a + ilen(rom, a)); continue
        if e.end:
            if e.end[0] in ('to', 'br', 'call'): leaders.add(e.end[1])
            leaders.add(e.pc)
        else: after.add(e.pc) if e.pc not in good else None
    seq = {ins[a].pc for a in good if not ins[a].end}
    leaders |= {a for a in good if a not in seq} | after
    leaders = {a for a in leaders if a in good and a not in IDLES}
    # blocos
    blocks = {}
    for l in leaders:
        a = l; b = []
        while True:
            b.append(a); e = ins[a]; n = e.pc
            if e.end: break
            if n in leaders or n not in good or n in IDLES: break
            a = n
        blocks[l] = b
    # componentes por desvio/queda (nao por chamada)
    par = {l: l for l in blocks}
    def find(x):
        while par[x] != x: par[x] = par[par[x]]; x = par[x]
        return x
    for l, b in blocks.items():
        e = ins[b[-1]]
        for t in ([e.end[1]] if e.end and e.end[0] in ('to', 'br') else []) + ([e.pc] if not e.end or e.end[0] == 'br' else []):
            if t in blocks and t >> 20 == l >> 20: par[find(l)] = find(t)
    comp = {}
    for l in blocks: comp.setdefault(find(l), []).append(l)
    ids = {}; L = []
    for ls in comp.values():
        for l in sorted(ls):
            ids[l] = len(L); L.append(l)
    code = lambda i: 0xf000 + i if i < 0x1000 else 0xa000 + i - 0x1000
    if len(L) >= 0x1fff: sys.exit('blocos demais: %d' % len(L))
    f = open(out, 'w', newline='\n')
    f.write('/* gerado por tools/gen68k.py do programa do jogo: nao distribuir, nao editar */\n#include "m68k_int.h"\n#define PROM(a) ((const u16*)(m68k_prom+(a)))\n#define EXTRA(a) ((const u16*)(m68k_prom+(a)-0x700000))\n#define BANK(a) ((const u16*)(m68k_prom+(a)-0x100000))      /* 200000-2FFFFF: o segundo mega, fixo neste cartucho */\n')
    fnof = {}
    nin = 0
    for k, ls in enumerate(sorted(comp.values(), key=min)):
        ls = sorted(ls); used = set(); flat = [a for l in ls for a in blocks[l]]
        nin += len(flat)
        for a in flat: used |= ins[a].used
        body = []
        def leave(a):
            return 'pc=%s(0x%x);goto out;' % ('m68k_jump' if a >> 20 != ls[0] >> 20 else 'BANK' if a >> 20 == 2 else 'EXTRA' if a >> 20 == 9 else 'PROM', a)
        for i, l in enumerate(ls):
            b = blocks[l]; body.append(' L%x:' % l)
            cyc = sum(ins[a].cyc for a in b)
            if cyc: body.append('CYC(%d);' % cyc)
            for a in b: body.append('{%s}' % ''.join(ins[a].o) if ins[a].o else '')
            e = ins[b[-1]]; nxt = ls[i+1] if i + 1 < len(ls) else None
            def go(t):
                if t in blocks and t in ls:
                    if t <= l: return 'if(cpu.cyc<=0){%s}goto L%x;' % (leave(t), t)
                    return 'goto L%x;' % t
                return leave(t)
            if e.end:
                if e.end[0] == 'to': body.append(go(e.end[1]))
                elif e.end[0] == 'call': body.append(leave(e.end[1]))
                elif e.end[0] == 'br':
                    # (a condicao usa os temporarios da instrucao: refaz dentro do mesmo escopo)
                    body.pop(); body.append('{%s{int k=%s;%s if(k){%s}%s}}' % (''.join(e.o), e.end[2], e.end[3], go(e.end[1]), e.end[4]))
                    if e.pc != nxt: body.append(go(e.pc))
            else:
                if e.pc != nxt: body.append(go(e.pc))
        name = 'n%x' % ls[0]
        rs = sorted(used)
        f.write('static const u16*%s(const u16*pc,u32 op){\n' % name)
        if rs: f.write(' u32 %s;\n' % ','.join('%s=cpu.%s[%s]' % (r, r[0], r[1]) for r in rs))
        f.write(' u32 fn=cpu.n,fz=cpu.z,fv=cpu.v,fc=cpu.c,fx=cpu.x;\n switch(op){%sdefault:goto L%x;}\n' % (''.join('case 0x%x:goto L%x;' % (code(ids[l]), l) for l in ls), ls[0]))
        f.write('\n'.join(x for x in body if x))
        f.write('\n out:%scpu.n=fn;cpu.z=fz;cpu.v=fv;cpu.c=fc;cpu.x=fx;return pc;\n}\n' % ''.join('cpu.%s[%s]=%s;' % (r[0], r[1], r) for r in rs))
        for l in ls: fnof[l] = name
    f.write('static const u16*nidle(const u16*pc,u32 op){(void)op;return m68k_idle(pc);}\n')
    ent = [(l, code(ids[l]), fnof[l]) for l in L] + [(l, code(len(L) + i), 'nidle') for i, l in enumerate(IDLES)]
    f.write('const m68k_native_t m68k_native[]={\n%s};\nconst unsigned m68k_native_n=%d,m68k_idles=%d;\n' % (
        ',\n'.join('{0x%x,0x%x,0x%x,%s}' % (l, rom[l] << 8 | rom[l+1], c, f_) for l, c, f_ in ent), len(ent), len(IDLES)))
    print('convertido: %d rotinas, %d blocos, %d instrucoes (%.1f%% das palavras executadas)' % (len(comp), len(L), nin, 100 * acc / total))

def ilen(rom, a):
    op = rom[a] << 8 | rom[a+1]; e = E(canon(op)); e.op = op
    e2 = E(op, True, a, rom)
    # comprimento pela versao do interpretador: conta as palavras lidas
    try: emit(E(op))
    except Bad: return 2
    x = E(op); emit(x); s = ''.join(x.o)
    return 2 + 2 * (s.count('*pc++') + (2 * s.count('pc+=2;')))

if __name__ == '__main__':
    if sys.argv[1] == 'interp': interp(sys.argv[2])
    else: native(sys.argv[2], sys.argv[3], sys.argv[4], float(sys.argv[5]) if len(sys.argv) > 5 else 99.5)
