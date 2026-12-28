import sys,subprocess,re
L='../a17/mod/libs/libhidlbdlb.so'
u=[l.strip() for l in open('/tmp/u122.txt')]
dm=subprocess.run(['c++filt'],input='\n'.join(u),capture_output=True,text=True).stdout.split('\n')
sz={}
for l in subprocess.run(['nm','-D','-S','--defined-only',L],capture_output=True,text=True).stdout.splitlines():
    p=l.split()
    if len(p)==4: sz[p[3]]=(int(p[0],16),int(p[1],16),p[2])
def dis(m):
    a,s,_=sz[m]
    out=subprocess.run(['llvm-objdump','-d','--no-show-raw-insn','--start-address=%d'%a,'--stop-address=%d'%(a+s),L],capture_output=True,text=True).stdout
    return '\n'.join(re.sub(r'\s+',' ',x.split('>:',1)[-1]) if '>:' in x else re.sub(r'\s+',' ',x) for x in out.splitlines()[5:] if x.strip())
if __name__=='__main__':
    for pat in sys.argv[1:]:
        for m,d in zip(u,dm):
            if pat in d:
                print('=== %s [%s size=%d]\n    %s'%(d[:130],sz[m][2],sz[m][1],m)); print(dis(m))
