#!/usr/bin/env python3
# 生成压力/边界测试音（立体声 16 bit wav）。用法: python3 v335_make_tests.py <输出目录>     依赖 numpy
# EN: # generate stress/boundary test tones (stereo 16 bit wav). usage: python3 v335_make_tests.py <out dir>     requires numpy
import sys, os, wave, numpy as np
O=sys.argv[1] if len(sys.argv)>1 else "v335_tests"; os.makedirs(O,exist_ok=True)
rng=np.random.default_rng(20261224)
def db(x): return 10**(x/20)
def wr(name,fs,x):
    x=np.clip(x,-1,1); 
    if x.ndim==1: x=np.stack([x,x],1)
    s=np.zeros((fs,2)); x=np.concatenate([s,x,s])
    with wave.open(os.path.join(O,name),"wb") as f:
        f.setnchannels(2); f.setsampwidth(2); f.setframerate(fs); f.writeframes((x*32767).astype("<i2").tobytes())
    print(name,"fs=%d 峰值=%.1f dBFS"%(fs,20*np.log10(np.abs(x).max()+1e-12)))
def pink(n,fs):
    f=np.fft.rfftfreq(n,1/fs); f[0]=f[1]
    x=np.fft.irfft((rng.standard_normal(len(f))+1j*rng.standard_normal(len(f)))/np.sqrt(f),n); return x/np.sqrt(np.mean(x**2))
def fade(x,fs):
    g=int(fs*.05); w=np.ones(len(x)); w[:g]=np.linspace(0,1,g); w[-g:]=np.linspace(1,0,g); return x*(w[:,None] if x.ndim>1 else w)
fs=48000; n=20*fs; t=np.arange(n)/fs
# C1/C2 脉冲串：每 0.25 s 一个 2 ms 半正弦脉冲，峰值 -6 / -1 dBFS，叠 -40 dBFS 粉红底噪
# EN: # C1/C2 pulse trains: one 2 ms half-sine pulse every 0.25 s, peak -6 / -1 dBFS, over -40 dBFS pink noise floor
def clicks(peak_db):
    x=pink(n,fs)*db(-40); L=int(.002*fs); p=np.sin(np.linspace(0,np.pi,L))*db(peak_db)
    for k in range(int(.25*fs),n-L,int(.25*fs)): x[k:k+L]+=p
    return x
wr("C1_clicks_m6.wav",fs,fade(clicks(-6),fs)); wr("C2_clicks_m1.wav",fs,fade(clicks(-1),fs))
wr("C3_tone1k_m3.wav",fs,fade(np.sin(2*np.pi*1000*t)*db(-3),fs))
sw=np.sin(2*np.pi*20*20*(1000**(t/20)-1)/np.log(1000)) # 20 Hz→20 kHz 对数扫频 20 s
# EN: # 20 Hz->20 kHz log sweep 20 s
wr("C4_sweep_m12.wav",fs,fade(sw*db(-12),fs))
b=np.zeros(n); L=int(.15*fs)
for k in range(int(.5*fs),n-L,int(.5*fs)): b[k:k+L]=np.sin(2*np.pi*60*np.arange(L)/fs)*np.hanning(L)*db(-3)
wr("C5_bass60_m3.wav",fs,fade(b,fs))
# 采样率：同一粉红噪声 -20 dBFS(每声道)，30 s
# EN: # sample rates: same pink noise -20 dBFS (per channel), 30 s
for name,f in (("S0_pink_48k.wav",48000),("S1_pink_44k1.wav",44100),("S3_pink_96k.wav",96000)):
    m=int(30*f); x=np.stack([pink(m,f),pink(m,f)],1)*db(-20); wr(name,f,fade(x,f))
t2=np.arange(int(20*44100))/44100; wr("S2_tone1k_44k1_m12.wav",44100,fade(np.sin(2*np.pi*1000*t2)*db(-12),44100))
print("完成。把整个目录拷到手机并核对 md5（md5sum *.wav > MD5.txt）")
