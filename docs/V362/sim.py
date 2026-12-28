#!/usr/bin/env python3
# 输入文件（ds1_setparam.txt / dax3_setparam.txt、ds1_full.txt / dax3_full.txt）仓库不提供；
# 需自行用 objdump 从你自己设备上的库生成。
# EN: input files (ds1_setparam.txt / dax3_setparam.txt, ds1_full.txt / dax3_full.txt) are NOT provided by this repository;
# EN: generate them yourself with objdump from the library on your own device.
# read-only static dispatch simulator: walks the comparison tree of Dap2Process::setParam to decide whether a 4CC parameter ID
# lands on a concrete handler branch (accepted) or on the default error path (rejected).
import re, sys, struct

def load_elf(path):
    data = open(path,'rb').read()
    e_phoff = struct.unpack_from('<Q', data, 0x20)[0]
    e_phentsize = struct.unpack_from('<H', data, 0x36)[0]
    e_phnum = struct.unpack_from('<H', data, 0x38)[0]
    segs=[]
    for i in range(e_phnum):
        off=e_phoff+i*e_phentsize
        p_type, p_flags, p_offset, p_vaddr, p_paddr, p_filesz, p_memsz, p_align = struct.unpack_from('<IIQQQQQQ', data, off)
        if p_type==1 and p_filesz>0:
            segs.append((p_vaddr, p_vaddr+p_filesz, p_offset))
    return data, segs

def vread(data, segs, addr, n):
    for a,b,o in segs:
        if a<=addr and addr+n<=b:
            return data[o+(addr-a):o+(addr-a)+n]
    return None

INSN_RE = re.compile(r'^\s*([0-9a-f]+):\s+(\S+)\s*(.*)$')

def parse(path):
    ins={}; order=[]
    for line in open(path, errors='ignore'):
        m=INSN_RE.match(line)
        if not m: continue
        addr=int(m.group(1),16); mn=m.group(2); ops=m.group(3)
        ops=ops.split('//')[0].strip()
        ops=re.sub(r'\s*<[^>]*>','',ops).strip()
        if mn.startswith('0x'): continue
        ins[addr]=(mn,ops); order.append(addr)
    return ins

def reg(r):
    r=r.strip()
    if r in ('wzr','xzr'): return None,0
    if r=='sp': return 'sp',64
    if r=='wsp': return 'sp',32
    if r and r[0] in 'wx' and r[1:].isdigit():
        return r[1:], (32 if r[0]=='w' else 64)
    return None,0

def simm(s):
    s=s.strip()
    neg=s.startswith('#-') or s.startswith('-')
    s=s.lstrip('#')
    if s.startswith('-'): neg=True; s=s[1:]
    if s.startswith('0x'): v=int(s,16)
    elif s.startswith('0b'): v=int(s,2)
    else: v=int(s)
    return -v if neg else v

class Machine:
    def __init__(self, ins, data, segs):
        self.ins=ins; self.data=data; self.segs=segs
    def run(self, start, x1val, maxsteps=2000):
        X=[0]*31; X[0]=0x1000000; X[1]=x1val; X[2]=0x2000000; X[3]=4; X[30]=0xdead0000
        flags={'N':0,'Z':0,'C':0,'V':0}
        mem={}
        self.X=X
        pc=start; steps=0; started=False
        def get(r):
            n,bits=reg(r)
            if n is None: return 0,32
            v=X[int(n)] if n!='sp' else 0x7fff0000
            return ((v & 0xffffffff) if bits==32 else v), bits
        def setr(r,v):
            n,bits=reg(r)
            if n is None or n=='sp': return
            i=int(n)
            if bits==32: X[i]=(X[i]&0xffffffff00000000)|(v&0xffffffff)
            else: X[i]=v&0xffffffffffffffff
        def cond(c):
            N,Z,C,V=flags['N'],flags['Z'],flags['C'],flags['V']
            return {'eq':Z==1,'ne':Z==0,'cs':C==1,'hs':C==1,'cc':C==0,'lo':C==0,
                    'mi':N==1,'pl':N==0,'vs':V==1,'vc':V==0,
                    'hi':C==1 and Z==0,'ls':C==0 or Z==1,
                    'ge':N==V,'lt':N!=V,'gt':Z==0 and N==V,'le':Z==1 or N!=V,'al':True}[c]
        def setflags_sub(a,b,r,bits):
            mask=(1<<bits)-1
            a&=mask; b&=mask; r&=mask
            flags['N']=1 if (r>>(bits-1))&1 else 0
            flags['Z']=1 if r==0 else 0
            flags['C']=1 if a>=b else 0
            sa=(a>>(bits-1))&1; sb=(b>>(bits-1))&1; sr=(r>>(bits-1))&1
            flags['V']=1 if ((sa!=sb) and (sr!=sa)) else 0
        while True:
            steps+=1
            if steps>maxsteps: return ('timeout', pc, None)
            if pc not in self.ins: return ('nopc', pc, None)
            mn,ops=self.ins[pc]
            if __import__('os').environ.get('TRACE'): print(hex(pc),mn,ops)
            # an instruction outside the dispatch set = reached a case branch body (leaf)
            disp = mn in ('mov','movk','movz','movn','cmp','cmn','add','sub','adrp','adr','b','br','ldrh','cbz','cbnz','tbz','tbnz') or mn.startswith('b.')
            if mn=='ldrb' and '[x19' in ops: disp=True
            if mn in ('cmp','cmn'): started=True
            if False and started and not disp:
                return ('leaf', pc, mn+' '+ops)
            nxt=pc+4
            if mn in ('mov','movz','movn'):
                parts=[p.strip() for p in ops.split(',')]
                d=parts[0]
                if len(parts)>1:
                    src=parts[1]
                    if src.startswith('#'):
                        v=simm(src)
                        if mn=='movn': v=~v
                        setr(d, v)
                    elif src in ('sp','wsp'):
                        setr(d, 0x7fff0000)
                    else:
                        sn,_=reg(src)
                        if sn is not None and sn!='sp':
                            setr(d, X[int(sn)])
                pc=nxt; continue
            if mn=='movk':
                parts=[p.strip() for p in ops.split(',')]
                d=parts[0]; v=simm(parts[1]); sh=0
                if len(parts)>2: sh=simm(parts[2].split()[-1])
                cur,sb=get(d)
                mask=0xffff<<sh
                setr(d,(cur & ~mask)|((v<<sh)&mask))
                pc=nxt; continue
            if mn in ('cmp','cmn'):
                parts=[p.strip() for p in ops.split(',')]
                a,ab=get(parts[0])
                if parts[1].startswith('#'): b= simm(parts[1])
                else: b=get(parts[1])[0]
                if len(parts)>2:
                    sh=int(parts[2].split()[-1]); b=(b<<sh)&((1<<ab)-1)
                mask=(1<<ab)-1
                if __import__('os').environ.get('TRACE'): print('   CMP', parts, hex(a), hex(b), ab)
                if mn=='cmp': setflags_sub(a,b,(a-b)&mask,ab)
                else: setflags_sub(a,(-b)&mask,(a+b)&mask,ab)
                pc=nxt; continue
            if mn in ('add','sub','adds','subs'):
                parts=[p.strip() for p in ops.split(',')]
                d=parts[0]; a,ab=get(parts[1])
                op_eff='sub' if mn.startswith('sub') else 'add'
                if parts[2].startswith('#'):
                    b=simm(parts[2])
                    if b<0: b=-b; op_eff='sub' if op_eff=='add' else 'add'
                else:
                    b,bb=get(parts[2])
                    if len(parts)>3:
                        ext=parts[3].split()
                        if ext[0]=='lsl': b=(b<<simm(ext[1]))
                        elif ext[0]=='uxtw': b=b&0xffffffff
                    if ab==64 and bb==32: b=b&0xffffffff
                mask=(1<<ab)-1; b&=mask
                res=((a+b) if op_eff=='add' else (a-b))&mask
                if mn in ('adds','subs'): setflags_sub(a,b,res,ab)
                setr(d,res); pc=nxt; continue
            if mn in ('lsl','lsr','asr','ror'):
                parts=[p.strip() for p in ops.split(',')]
                d=parts[0]; a,ab=get(parts[1])
                sh=simm(parts[2]) if parts[2].startswith('#') else get(parts[2])[0]
                mask=(1<<ab)-1; a&=mask
                if mn=='lsl': res=(a<<sh)&mask
                elif mn=='lsr': res=(a>>sh) if sh<ab else 0
                elif mn=='asr':
                    sa=a-(1<<ab) if a>>(ab-1) else a; res=(sa>>sh)&mask
                else:
                    sh%=ab; res=((a>>sh)|(a<<(ab-sh)))&mask if sh else a
                setr(d,res); pc=nxt; continue
            if mn in ('and','orr','eor','bic'):
                parts=[p.strip() for p in ops.split(',')]
                d=parts[0]; a,ab=get(parts[1])
                b=simm(parts[2]) if parts[2].startswith('#') else get(parts[2])[0]
                mask=(1<<ab)-1
                res={'and':a&b,'orr':a|b,'eor':a^b,'bic':a&~b}[mn]
                setr(d,res&mask); pc=nxt; continue
            if mn=='mvn':
                parts=[p.strip() for p in ops.split(',')]
                d=parts[0]; a,ab=get(parts[1]); mask=(1<<ab)-1
                setr(d,(~a)&mask); pc=nxt; continue
            if mn=='bfi':
                parts=[p.strip() for p in ops.split(',')]
                d=parts[0]; s,_=get(parts[1]); lsb=simm(parts[2]); width=simm(parts[3])
                mask=((1<<width)-1)<<lsb; cur,_=get(d)
                setr(d,(cur&~mask)|((s<<lsb)&mask)); pc=nxt; continue
            if mn=='csel':
                parts=[p.strip() for p in ops.split(',')]
                d=parts[0]; a=get(parts[1])[0]; b=get(parts[2])[0]
                setr(d, a if cond(parts[3]) else b); pc=nxt; continue
            if mn=='b':
                pc=int(ops.split()[0],16); continue
            if mn.startswith('b.'):
                if cond(mn[2:]): pc=int(ops.split()[0],16)
                else: pc=nxt
                continue
            if mn in ('cbz','cbnz'):
                parts=[p.strip() for p in ops.split(',')]
                v,_=get(parts[0]); t=int(parts[1],16)
                pc=t if ((v==0)==(mn=='cbz')) else nxt
                continue
            if mn in ('tbz','tbnz'):
                parts=[p.strip() for p in ops.split(',')]
                v,_=get(parts[0]); bit=simm(parts[1]); t=int(parts[2],16)
                val=(v>>bit)&1
                pc=t if ((val==0)==(mn=='tbz')) else nxt
                continue
            if mn in ('adr','adrp'):
                parts=[p.strip() for p in ops.split(',')]
                setr(parts[0], int(parts[1],16)); pc=nxt; continue
            if mn in ('ldrh','ldrb','ldr','ldur','ldp','str','stur','strb','sturb','stp'):
                parts=[p.strip() for p in ops.split(',')]
                d=parts[0]
                if mn in ('ldp','stp'): pc=nxt; continue
                m=re.match(r'(\S+),\s*\[([^\]]+)\](?:,\s*(.*))?$', ops)
                if not m:
                    if mn in ('str','stur','strb','sturb'): pc=nxt; continue
                    setr(d,0x1000); pc=nxt; continue
                d=m.group(1); inner=[x.strip() for x in m.group(2).split(',')]
                base=inner[0]; bv,_=get(base); off=0
                if len(inner)>1 and re.match(r'^[xw]\d+$', inner[1]):
                    iv,_=get(inner[1]); sh=0
                    if len(inner)>2 and 'lsl' in inner[2]: sh=simm(inner[2].split()[-1])
                    addr=(bv+(iv<<sh))&0xffffffffffffffff
                else:
                    if len(inner)>1 and inner[1].startswith('#'): off=simm(inner[1])
                    elif m.group(3):
                        mm=re.match(r'#?(-?0x[0-9a-f]+|-?\d+)', m.group(3).strip())
                        if mm: off=simm(mm.group(1))
                    addr=(bv+off)&0xffffffffffffffff
                if mn in ('str','stur','strb','sturb'):
                    if mn in ('strb','sturb'):
                        v,_=get(d); mem[addr]=v&0xff
                    else:
                        v,_=get(d); mem[addr]=v
                    pc=nxt; continue
                if mn in ('ldur','ldr') and addr in mem:
                    setr(d, mem[addr]); pc=nxt; continue
                if mn in ('ldrh','ldrb','ldr'):
                    sz={'ldrh':2,'ldrb':1,'ldr':4 if d.startswith('w') else 8}[mn]
                    raw=vread(self.data,self.segs,addr,sz)
                    if raw is not None: setr(d,int.from_bytes(raw,'little'))
                    else: setr(d, 0x1000 if sz>=4 else 0)
                    pc=nxt; continue
                setr(d,0x1000); pc=nxt; continue
            if mn=='bl':
                t=int(ops.split()[0],16)
                return ('call', t, ops)
            if mn=='blr': return ('blr', pc, ops)
            if mn=='br':
                v,_=get(ops.split(',')[0]); pc=v; continue
            if mn=='ret': return ('ret', pc, None)
            if mn.startswith(('str','stp','stur','sturb','movi','st1')) or mn in ('mrs','msr','dmb','isb','nop'):
                pc=nxt; continue
            return ('unknown_insn:'+mn, pc, ops)

def sym_of(ops):
    m=re.search(r'<([^>]+)>', ops or '')
    return m.group(1) if m else ''

if __name__=='__main__':
    path, listing, start = sys.argv[1], sys.argv[2], int(sys.argv[3],16)
    data,segs=load_elf(path); ins=parse(listing); m=Machine(ins,data,segs)
    for c in sys.argv[4:]:
        v=int.from_bytes(c.encode('latin1'),'little')
        r=m.run(start, v)
        w23=m.X[23]; w23 = w23-0x100000000 if w23>=0x80000000 else w23
        print(c, '->', r[0], hex(r[1]) if isinstance(r[1],int) else r[1], sym_of(r[2]) if r[2] else '', 'w23=',w23)
