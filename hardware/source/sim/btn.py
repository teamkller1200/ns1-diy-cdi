# 手動の点火ボタン(SW2)の時間関係。ゲート電流とFB電圧を見る
import subprocess,numpy as np,itertools
def net(C,fbR,R40,two,vgk,isd,bf):
    return f"""* btn
V5 v5 0 4.9
SWB v5 s ctl 0 SW
Vc ctl 0 PWL(0 0 1m 0 1.001m 1 40m 1 40.001m 0)
R40 s f {R40}
C17 f 0 {C}
R41 f 0 10k
D10 f fb DP
R6 v5 ho 10k
Rsw ho 0 0.001
D5 ho fb DP
Rfb fb 0 {fbR}
Cfb fb 0 1n
Ifb 0 fb 0
* 分圧の上側(2M)はHV=250で流れ込む
Vhv hv 0 {250 if fbR<15e3 else 126}
Rtop hv fb 2meg
D11 f {'m1' if two else 'g9'} DP
{'D11b m1 g9 DP' if two else ''}
R10 g9 0 10k
R9 g9 b 1k
Q3 v5 b e QN
R7 e gt 100
R8 gt 0 1k
C10 gt 0 100n
Dg gt k DG
Vg k 0 0
.model SW SW(vt=.5 ron=.1 roff=1e9)
.model DP D(is={isd} n=1.8 rs=.1)
.model DG D(is={10e-3/np.exp(vgk/(1.5*.02585)):.3e} n=1.5 rs=5)
.model QN NPN(is=1e-14 bf={bf})
.tran 5u 80m
.control
run
set wr_singlescale
wrdata b.txt v(f) v(fb) i(Vg) v(ho)
quit
.endc
.end
"""
for two,C in ((0,'1u'),(0,'2u'),(0,'3u'),(1,'1u'),(1,'2u')):
  w=[9,9];mi=99;pre=9
  for fbR,vgk,isd,bf in itertools.product((10e3,20e3),(.65,.9),(1e-9,2e-8),(120,300)):
    open('b.cir','w').write(net(C,fbR,100,two,vgk,isd,bf)); subprocess.run(['ngspice','-b','b.cir'],capture_output=True)
    d=np.loadtxt('b.txt'); t,f,fb,ig=d[:,0],d[:,1],d[:,2],d[:,3]
    m=t>1e-3; t_off=t[m][np.argmax(fb[m]>1.35)]; t_g=t[m][np.argmax(ig[m]>1e-3)]
    pre=min(pre,(t_g-t_off)*1e3); mi=min(mi,ig.max()*1e3)
    m=t>40e-3; g_end=t[m][np.argmax(ig[m]<.5e-3)]; r=t[m][np.argmax(fb[m]<1.28)]
    w[0]=min(w[0],(r-g_end)*1e3)
  print('diode x',two+1,'C',C,'press: boost off leads gate by ms',round(pre,3),' min gate mA',round(mi*1000 if mi<.1 else mi,1),' release: gate off -> boost on ms',round(w[0],2))
