#!/usr/bin/env python3
# 分析 v335_watch 的输出目录。用法: python3 v335_analyze.py <目录1> [目录2 ...]   (每个是 v335_<标签> 目录，含 meta.txt/pids.txt/log.txt)
# EN: # analyse the output dirs of v335_watch. usage: python3 v335_analyze.py <dir1> [dir2 ...]   (each is a v335_<label> dir with meta.txt/pids.txt/log.txt)
import sys,re,os,statistics as st
K=["pkIn","pkOut","rmsIn","rmsOut","blk","dsp","broken"]
def num(s,k):
    m=re.search(r"\b%s=(-?\d+)"%k,s); return int(m.group(1)) if m else None
print("%-10s %4s %7s %7s %7s %7s %6s %6s %5s %5s %s"%("标签","hb数","pkOut↑","pkOut中","rmsIn中","rmsOut中","增益×","削波窗","dsp最小","broken最大","进程/崩溃"))
for d in sys.argv[1:]:
    tag=os.path.basename(d.rstrip("/")).replace("v335_","")
    meta=open(d+"/meta.txt").read(); log=open(d+"/log.txt",errors="ignore").read().splitlines()
    hb=[l for l in log if "DolbyDapAidl: hb" in l]; R={k:[x for x in (num(l,k) for l in hb) if x is not None] for k in K}
    # 只统计有信号的窗口(rmsIn>=5)
    # EN: # count only windows with signal (rmsIn>=5)
    idx=[i for i,v in enumerate(R["rmsIn"]) if v>=5]
    f=lambda k:[R[k][i] for i in idx] if idx else []
    po,ri,ro=f("pkOut"),f("rmsIn"),f("rmsOut")
    gain=(st.median(ro)/st.median(ri)) if ri and st.median(ri)>0 else float("nan")
    clip=sum(1 for v in po if v>=32767)
    mm=dict(re.findall(r"(\w+)=(\S+)",meta.splitlines()[0])); 
    end=dict(re.findall(r"(\w+)=(\S+)",[l for l in meta.splitlines() if l.startswith("end:")][0] if any(l.startswith("end:") for l in meta.splitlines()) else ""))
    hal=(mm.get("hal_pid"),end.get("hal_pid")); dax=(mm.get("dax_pid"),end.get("dax_pid"))
    pids=set(re.findall(r"hal=(\d*)",open(d+"/pids.txt").read()) ) if os.path.exists(d+"/pids.txt") else set()
    flag=("HAL变化!" if len(pids)>1 or hal[0]!=hal[1] else "HAL稳")+("/dax变化!" if dax[0]!=dax[1] else "/dax稳")+"/崩溃%s→%s"%(mm.get("daxcrash"),end.get("daxcrash"))+"/墓碑%s→%s"%(mm.get("tombstones"),end.get("tombstones"))
    print("%-10s %4d %7s %7s %7s %7s %6.1f %6d %5s %5s %s"%(tag,len(hb),max(po) if po else "-",int(st.median(po)) if po else "-",int(st.median(ri)) if ri else "-",int(st.median(ro)) if ro else "-",gain,clip,min(R["dsp"]) if R["dsp"] else "-",max(R["broken"]) if R["broken"] else "-",flag))
    err=[l for l in log if re.search(r"FATAL|AndroidRuntime|Fatal|underrun|died|dead",l)]
    if err: print("   ⚠ 异常日志 %d 条，前 3 条:"%len(err)); [print("     ",e[:200]) for e in err[:3]]
    blk=R["blk"]
    if blk and any(b<a for a,b in zip(blk,blk[1:])): print("   ⚠ blk 非单调（可能重建了引擎实例）")
