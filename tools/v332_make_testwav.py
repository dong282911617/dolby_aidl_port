#!/usr/bin/env python3
# 生成 A/B 用测试音：双声道互不相关粉红噪声，30 s，48 kHz，16 bit，RMS=-20 dBFS（每声道），前后各 1 s 静音。
# EN: # generate an A/B test tone: two uncorrelated channels of pink noise, 30 s, 48 kHz, 16 bit, RMS=-20 dBFS (per channel), 1 s silence before and after.
# 用法: python3 v332_make_testwav.py [输出路径]      依赖: numpy
# EN: # usage: python3 v332_make_testwav.py [output path]      requires: numpy
import sys, wave, numpy as np
fs=48000; n=30*fs
rng=np.random.default_rng(20261224)
def pink(n):
    f=np.fft.rfftfreq(n,1/fs); f[0]=f[1]
    x=np.fft.irfft((rng.standard_normal(len(f))+1j*rng.standard_normal(len(f)))/np.sqrt(f),n)
    return x/np.sqrt(np.mean(x**2))
t=np.stack([pink(n),pink(n)],1)*10**(-20/20)
g=int(fs*0.05); w=np.ones(n); w[:g]=np.linspace(0,1,g); w[-g:]=np.linspace(1,0,g); t*=w[:,None]
pk=np.abs(t).max(); assert pk<0.95, pk
sil=np.zeros((fs,2)); t=np.concatenate([sil,t,sil])
out=sys.argv[1] if len(sys.argv)>1 else "ab_pink_30s.wav"
with wave.open(out,"wb") as f:
    f.setnchannels(2); f.setsampwidth(2); f.setframerate(fs); f.writeframes((t*32767).astype("<i2").tobytes())
print(out, "峰值=%.1f dBFS"%(20*np.log10(pk)))
