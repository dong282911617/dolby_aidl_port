#!/usr/bin/env python3
# 输入文件（ds1_setparam.txt / dax3_setparam.txt、ds1_full.txt / dax3_full.txt）仓库不提供；
# 需自行用 objdump 从你自己设备上的库生成。
# EN: input files (ds1_setparam.txt / dax3_setparam.txt, ds1_full.txt / dax3_full.txt) are NOT provided by this repository;
# EN: generate them yourself with objdump from the library on your own device.
# enumerate where candidate 4CC parameter IDs land in Dap2Process::setParam of the two engines
import re, sys, itertools, json
import importlib.util
spec=importlib.util.spec_from_file_location('sim','/workspace/work_param/sim.py')
sim=importlib.util.module_from_spec(spec); spec.loader.exec_module(sim)

import subprocess
def symmap(full_dump_path):
    m={}; names=[]
    for line in open(full_dump_path, errors='ignore'):
        mm=re.match(r'^([0-9a-f]+) <([^>]+)>:\s*$', line)
        if mm:
            m[int(mm.group(1),16)]=mm.group(2); names.append(mm.group(2))
    try:
        out=subprocess.run(['c++filt'],input='\n'.join(names),capture_output=True,text=True).stdout.splitlines()
        for (a,n),d in zip(list(m.items()),out): m[a]=d
    except Exception as e: pass
    return m

def load(path, listing, start, full):
    data,segs=sim.load_elf(path)
    ins=sim.parse(listing)
    mach=sim.Machine(ins,data,segs)
    return mach, symmap(full), start

def classify(mach, start, syms, code):
    v=int.from_bytes(code.encode('latin1'),'little')
    r=mach.run(start, v)
    kind=r[0]; tgt=r[1]
    name=syms.get(tgt, '') if kind=='call' else ''
    if kind=='call' and name and not name.startswith(('__android_log_print','__stack_chk_fail')):
        return ('yes', name)
    if kind=='ret':
        return ('no', 'w23=%d' % (mach.X[23]-0x100000000 if mach.X[23]>=0x80000000 else mach.X[23]))
    return (kind, name or str(tgt))

if __name__=='__main__':
    mode=sys.argv[1] if len(sys.argv)>1 else 'union'
    ds1=load('/workspace/libswdap.so','/workspace/work_param/ds1_setparam.txt',0xb010c,'/workspace/work_param/ds1_full.txt')
    dax=load('/workspace/pix_libswdapaidl.so','/workspace/work_param/dax3_setparam.txt',0x27db88,'/workspace/work_param/dax3_full.txt')
    if mode=='union':
        chars='abcdefghijklmnopqrstuvwxyz0123456789'
        cands=[''.join(p) for p in itertools.product(chars, repeat=4)]
    else:
        cands=[c.strip() for c in open(sys.argv[2]) if c.strip()]
    out=open('/workspace/work_param/scan_%s.tsv'%mode,'w')
    n=0
    for c in cands:
        a=classify(ds1[0],ds1[2],ds1[1],c)
        out.write('%s\t%s\t%s\n'%(c,a[0],a[1]))
    out.close()
    print('done', len(cands))
