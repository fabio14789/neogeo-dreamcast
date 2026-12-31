# SPDX-License-Identifier: GPL-3.0-only
"""Leitor de .7z so com o Python (LZMA e LZMA2), para nao precisar instalar nada."""
import lzma,struct,os
def abre(path):
    """devolve (nome, dados) de cada arquivo"""
    b=open(path,'rb').read();o,s,_=struct.unpack('<QQI',b[12:32]);h=b[32+o:32+o+s]
    class R:
        def __init__(s,d): s.d=d;s.p=0
        def by(s): s.p+=1;return s.d[s.p-1]
        def rd(s,n): s.p+=n;return s.d[s.p-n:s.p]
        def num(s):
            f=s.by();m=0x80;v=0
            for i in range(8):
                if not f&m: return v|((f&(m-1))<<(8*i))
                v|=s.by()<<(8*i);m>>=1
            return v
        def bits(s,n):
            r=[];c=m=0
            for i in range(n):
                if not m: c=s.by();m=128
                r.append(bool(c&m));m>>=1
            return r
        def abits(s,n): return [True]*n if s.by() else s.bits(n)
    def streams(r):
        F=[];ps=[];pp=0;sub=None;t=r.by()
        while t:
            if t==6:
                pp=r.num();n=r.num();u=r.by()
                while u:
                    if u==9: ps=[r.num() for _ in range(n)]
                    elif u==10:
                        for d in r.abits(n):
                            if d:r.rd(4)
                    u=r.by()
            elif t==7:
                assert r.by()==11;n=r.num();assert r.by()==0
                for _ in range(n):
                    C=[];ni=no=0
                    for _ in range(r.num()):
                        f=r.by();i=r.rd(f&15);a=c=1
                        if f&16:a=r.num();c=r.num()
                        C.append((i,r.rd(r.num()) if f&32 else b'',a,c));ni+=a;no+=c
                    bp=[(r.num(),r.num()) for _ in range(no-1)];np=ni-len(bp)
                    if np>1:[r.num() for _ in range(np)]
                    F.append(dict(C=C,no=no,bp=bp,np=np))
                assert r.by()==12
                for f in F:f['us']=[r.num() for _ in range(f['no'])]
                u=r.by()
                while u:
                    if u==10:
                        for d in r.abits(n):
                            if d:r.rd(4)
                    u=r.by()
            elif t==8:
                cnt=[1]*len(F);u=r.by();sz=None
                if u==13:cnt=[r.num() for _ in F];u=r.by()
                sz=[]
                for f,k in zip(F,cnt):
                    tot=f['us'][-1] if len(f['C'])==1 else max(f['us']);l=[]
                    if k:
                        l=[r.num() for _ in range(k-1)] if u==9 else [];l.append(tot-sum(l))
                    sz.append(l)
                if u==9:u=r.by()
                while u:
                    if u==10:
                        m=sum(cnt)
                        for d in r.abits(m):
                            if d:r.rd(4)
                    u=r.by()
                sub=sz
            t=r.by()
        return pp,ps,F,sub
    def dec(f,raw):
        assert f['np']==1,'bcj2'
        flt=[]
        for i,p,_,_ in f['C']:
            if i==b'\x21':
                flt.append(dict(id=lzma.FILTER_LZMA2,dict_size=min(0xffffffff,(2|(p[0]&1))<<(p[0]//2+11))))
            elif i==b'\x03\x01\x01':
                d=p[0];flt.append(dict(id=lzma.FILTER_LZMA1,lc=d%9,lp=d//9%5,pb=d//45,dict_size=struct.unpack('<I',p[1:5])[0]))
            elif i==b'\x03\x03\x01\x03':flt.append(dict(id=lzma.FILTER_X86))
            elif i==b'\x03':flt.append(dict(id=lzma.FILTER_DELTA,dist=p[0]+1))
            elif i==b'\0':return raw
            else: raise Exception(i.hex())
        flt.sort(key=lambda x:x['id'] in(lzma.FILTER_LZMA1,lzma.FILTER_LZMA2))
        return lzma.LZMADecompressor(lzma.FORMAT_RAW,filters=flt).decompress(raw,max(f['us']))
    r=R(h);t=r.by()
    while t==0x17:
        pp,ps,F,_=streams(r);h=dec(F[0],b[32+pp:32+pp+ps[0]]);r=R(h);t=r.by()
    t=r.by()
    if t==2: raise Exception('props')
    pp,ps,F,sub=streams(r);sub=sub or [[max(f['us'])] for f in F]
    assert r.by()==5;n=r.num();names=[];emp=[False]*n;t=r.by()
    while t:
        d=R(r.rd(r.num()))
        if t==17:d.by();names=d.d[1:].decode('utf-16le').split('\0')[:n]
        elif t==14:emp=d.bits(n)
        t=r.by()
    full=[x for x,e in zip(names,emp) if not e];k=0;at=32+pp
    for f,p,l in zip(F,ps,sub):
        x=dec(f,b[at:at+p]);at+=p;q=0
        for z in l:
            nm=os.path.basename(full[k]);k+=1;d=x[q:q+z];q+=z
            yield nm,d
