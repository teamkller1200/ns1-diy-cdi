# D4の入力（10k//10k = 5kΩ、C13、2SC1815、R19 10k）に、短いノイズと本物の波を入れて、D4がLOWになる長さと遅れを計算する。
# 簡略化: ベースは指数の電流（25℃）、hFE=200、蓄積時間は無視。ノイズと波の大きさは仮定で、実測ではない
import math
IS=1e-14; VT=.02585; HFE=200; RIN=5e3; RC=10e3
def run(vin,T,C,dt=2e-8):
    v=0.0; t=0.0; on=off=None
    while t<T:
        x=vin(t); x=max(x,-.7); ib=IS/HFE*(math.exp(min(v,.9)/VT)-1)
        for _ in range(1): v+=dt/C*((x-v)/RIN-ib)
        low=5-RC*IS*math.exp(min(v,.9)/VT)<1.5
        if low and on is None: on=t
        if low: off=t+dt
        t+=dt
    return on,(off-on if on is not None else 0)
print('短いノイズ（四角い波）でD4がLOWになる長さ us')
print('C13      '+''.join(f'{a}V/{w}us'.rjust(11) for a in(2,10,50) for w in(1,5,20)))
for C in(1e-9,3e-9,1e-8,1e-7):
    print(f'{C*1e9:5.0f}nF  '+''.join(f'{run(lambda t:a if t<w*1e-6 else 0,w*1e-6+C*3e4+2e-5,C,5e-8 if C>5e-9 else 2e-8)[1]*1e6:11.1f}' for a in(2,10,50) for w in(1,5,20)))
print('\n本物の波（幅10度の半波、高さは回転に比例と仮定）で、波の始まりからD4が反応するまでの角度')
print('C13      '+''.join(f'{r}rpm/{a:.0f}V'.rjust(14) for r,a in((500,2),(3000,8),(6000,15),(12000,30))))
for C in(1e-9,3e-9,1e-8,1e-7):
    s=''
    for r,a in((500,2),(3000,8),(6000,15),(12000,30)):
        w=10/6/r; on,_=run(lambda t:a*math.sin(math.pi*t/w) if t<w else 0,w,C,max(5e-8,w/20000)); s+=(f'{on*6*r:11.2f}度  ' if on else '   反応しない  ')
    print(f'{C*1e9:5.0f}nF  '+s)
