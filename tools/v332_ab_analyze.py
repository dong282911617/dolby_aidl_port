#!/usr/bin/env python3
# A/B 分析：同一录音设备、同一位置，G75/G100 各录 Dolby 关 / 开 两段。比较"开−关"的整体电平差与 1/3 倍频程差，抵消两机喇叭与麦克风差异。
# EN: # A/B analysis: same recording device, same position, G75/G100 each record Dolby off/on. Compare the "on-off" overall level difference and 1/3 octave difference, cancelling the two devices' speaker and mic differences.
# 用法: python3 v332_ab_analyze.py g75_off.wav g75_on.wav g100_off.wav g100_on.wav     (非 wav 先用 ffmpeg -i x.m4a -ac 1 x.wav 转)
# EN: # usage: python3 v332_ab_analyze.py g75_off.wav g75_on.wav g100_off.wav g100_on.wav     (non-wav: first ffmpeg -i x.m4a -ac 1 x.wav)
import sys, wave, numpy as np
def load(p):
    with wave.open(p) as f:
        ch=f.getnchannels(); fs=f.getframerate(); sw=f.getsampwidth(); raw=f.readframes(f.getnframes())
    if sw==2: x=np.frombuffer(raw,"<i2")/32768.0
    elif sw==4: x=np.frombuffer(raw,"<i4")/2147483648.0
    else: raise SystemExit("只支持 16/32 bit wav: "+p)
    x=x.reshape(-1,ch).mean(1); return x,fs
def active(x,fs):
    # 取能量最高的连续 15 s 窗口（避开首尾静音/起停）
    # EN: # take the highest-energy contiguous 15 s window (avoiding leading/trailing silence and start/stop)
    w=int(fs*15); 
    if len(x)<w+fs: raise SystemExit("录音太短(需≥16 s)")
    e=np.convolve(x*x,np.ones(fs),"valid")[::fs//4]; k=int(np.argmax(np.convolve(e,np.ones(w//(fs//4)),"valid")))*(fs//4)
    return x[k:k+w]
BANDS=[63,80,100,125,160,200,250,315,400,500,630,800,1000,1250,1600,2000,2500,3150,4000,5000,6300,8000]
def spec(x,fs):
    X=np.abs(np.fft.rfft(x*np.hanning(len(x))))**2; f=np.fft.rfftfreq(len(x),1/fs); r={}
    for c in BANDS:
        m=(f>=c/2**(1/6))&(f<c*2**(1/6)); r[c]=10*np.log10(X[m].sum()+1e-20)
    return r
def lvl(p):
    x,fs=load(p); a=active(x,fs); rms=20*np.log10(np.sqrt(np.mean(a*a))+1e-12); pk=20*np.log10(np.abs(a).max()+1e-12)
    return rms,pk,spec(a,fs),fs
if len(sys.argv)!=5: raise SystemExit(__doc__)
P=dict(zip(["g75_off","g75_on","g100_off","g100_on"],sys.argv[1:]))
R={k:lvl(v) for k,v in P.items()}
for k,v in R.items(): print("%-9s RMS=%.1f dBFS  峰值=%.1f dBFS  fs=%d"%(k,v[0],v[1],v[3]))
d75=R["g75_on"][0]-R["g75_off"][0]; d100=R["g100_on"][0]-R["g100_off"][0]
print("\n整体 开−关 : G75=%+.1f dB   G100=%+.1f dB   差(G100−G75)=%+.1f dB"%(d75,d100,d100-d75))
print("峰值 开−关 : G75=%+.1f dB   G100=%+.1f dB"%(R["g75_on"][1]-R["g75_off"][1],R["g100_on"][1]-R["g100_off"][1]))
print("\n1/3 倍频程 开−关 (dB)       G75    G100   差")
mx=0
for c in BANDS:
    a=R["g75_on"][2][c]-R["g75_off"][2][c]; b=R["g100_on"][2][c]-R["g100_off"][2][c]; mx=max(mx,abs(b-a))
    print("%6d Hz               %+6.1f %+6.1f %+6.1f"%(c,a,b,b-a))
print("\n各频段差的最大绝对值 = %.1f dB"%mx)
print("提示: 只陈述数字，不作'更好/更差'结论；录音若带自动增益(AGC)，开−关会被压缩，数据作废。")
