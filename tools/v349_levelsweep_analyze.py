#!/usr/bin/env python3
# 用法: python3 v349_levelsweep_analyze.py g75_off.wav g75_on.wav g100_off.wav g100_on.wav   (录音先转 wav 单声道)
# EN: # usage: python3 v349_levelsweep_analyze.py g75_off.wav g75_on.wav g100_off.wav g100_on.wav   (convert recordings to mono wav first)
# 自动按能量切出 8 个音段（不要求录音起点对齐），输出每档: 录到的电平、ON−OFF、谐波失真(2–5 次谐波/基波)。
# EN: # automatically slice out the 8 tone segments by energy (no need for the recording start to align), output per level: recorded level, ON-OFF, harmonic distortion (2-5 harmonics / fundamental).
import sys,wave,numpy as np
LV=[-36,-30,-24,-18,-12,-9,-6,-3]
def load(f):
    w=wave.open(f); x=np.frombuffer(w.readframes(w.getnframes()),dtype=np.int16).astype(float)/32768
    if w.getnchannels()==2: x=x.reshape(-1,2).mean(1)
    return x,w.getframerate()
def segs(x,fs):
    hop=int(fs*0.1); n=len(x)//hop; lv=[]
    t=np.arange(hop)/fs; ref=np.exp(-2j*np.pi*1000*t)
    for i in range(n):
        s=x[i*hop:(i+1)*hop]; lv.append(20*np.log10(abs((s*ref).sum())*2/hop+1e-9))
    lv=np.array(lv); nf=np.percentile(lv,10); on=lv>nf+12
    runs=[];i=0
    while i<n:
        if on[i]:
            j=i
            while j<n and on[j]: j+=1
            if j-i>=20: runs.append((i,j))   # ≥2 s
            i=j
        else: i+=1
    return runs,hop
def meas(f):
    x,fs=load(f); runs,hop=segs(x,fs)
    if len(runs)!=8: raise SystemExit("%s: 切出 %d 段，应为 8 段（录音是否完整/环境噪声过大？）"%(f,len(runs)))
    out=[]
    for a,b in runs:
        s=x[int((a+5)*hop):int((b-5)*hop)]           # 去掉首尾 0.5 s
        # EN: # drop the first and last 0.5 s
        N=1<<16; s=s[:N] if len(s)>=N else np.pad(s,(0,N-len(s)))
        sp=np.abs(np.fft.rfft(s*np.hanning(N)))**2; fr=np.fft.rfftfreq(N,1/fs)
        def pk(f0,w=40):
            m=(fr>f0-w)&(fr<f0+w); return sp[m].sum() if m.any() else 0
        p1=pk(1000); har=sum(pk(1000*k) for k in (2,3,4,5))
        rms=20*np.log10(np.sqrt((x[int((a+5)*hop):int((b-5)*hop)]**2).mean())+1e-12)
        out.append((rms,10*np.log10(har/p1+1e-15)))
    return out
if len(sys.argv)!=5: raise SystemExit(__doc__)
n=dict(zip(["g75_off","g75_on","g100_off","g100_on"],sys.argv[1:])); R={k:meas(v) for k,v in n.items()}
print("输入电平 | G75: ON−OFF(dB)  THD_off THD_on(dB) | G100: ON−OFF(dB)  THD_off THD_on(dB)   (THD=2–5次谐波相对基波, 越小越好；负得越多越干净)")
for i,L in enumerate(LV):
    r=lambda p:(R[p+"_on"][i][0]-R[p+"_off"][i][0],R[p+"_off"][i][1],R[p+"_on"][i][1])
    a=r("g75");b=r("g100")
    print("%5d dBFS |      %+6.1f      %6.1f %6.1f |       %+6.1f      %6.1f %6.1f"%(L,*a,*b))
print("读法: ON−OFF 随输入升高而不再增加/反而下降 = 限幅或饱和；THD_on 在高档明显高于 THD_off = 产生失真。只陈述数字，不下好坏结论；失真含扬声器自身，用 OFF 作基线。")
