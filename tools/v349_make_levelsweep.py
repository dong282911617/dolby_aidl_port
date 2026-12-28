#!/usr/bin/env python3
# 生成 1 kHz 电平扫描测试音：8 档电平，每档 3 s，档间静音 1 s，前后各 2 s 静音。立体声(左右相同) 48 kHz 16 bit。
# EN: # generate a 1 kHz level sweep test tone: 8 levels, 3 s each, 1 s silence between, 2 s silence before and after. Stereo (same left/right) 48 kHz 16 bit.
# 用法: python3 v349_make_levelsweep.py out.wav
# EN: # usage: python3 v349_make_levelsweep.py out.wav
import sys,wave,struct,math
fs=48000; levels=[-36,-30,-24,-18,-12,-9,-6,-3]
def seg(db,sec):
    a=10**(db/20); n=int(fs*sec); w=int(fs*0.01)   # 10 ms 淡入淡出，避免起止爆音
    # EN: # 10 ms fade in/out, to avoid start/stop clicks
    out=[]
    for i in range(n):
        g=min(1,i/w,(n-1-i)/w); out.append(a*g*math.sin(2*math.pi*1000*i/fs))
    return out
x=[0.0]*(fs*2)
for L in levels: x+=seg(L,3)+[0.0]*fs
x+=[0.0]*fs
w=wave.open(sys.argv[1],'wb'); w.setnchannels(2); w.setsampwidth(2); w.setframerate(fs)
w.writeframes(b''.join(struct.pack('<hh',int(round(v*32767)),int(round(v*32767))) for v in x)); w.close()
print("写出",sys.argv[1],"电平(dBFS):",levels)
