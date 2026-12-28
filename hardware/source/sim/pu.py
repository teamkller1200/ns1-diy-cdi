import subprocess,numpy as np
def net(A,rpm,w=15):
    T=60/rpm; tw=T*w/360
    # +half sine then -half sine, each w degrees, start at t0
    t0=T*0.3
    return f"""*pu
Bp s 0 V=(time>{t0} && time<{t0+tw}) ? {A}*sin(3.14159265*(time-{t0})/{tw}) : ((time>={t0+tw} && time<{t0+2*tw}) ? -{A}*sin(3.14159265*(time-{t0+tw})/{tw}) : 0)
Rs s n 200
Ra n ba 5k
Ca ba 0 1n
Dca 0 ba D48
Rbe ba 0 1meg
Q1 ca ba 0 Q18
Rc1 v5 ca 10k
Rb n bb 5k
Cb bb 0 1n
Dcb 0 bb D48
Rbias v5 bb 20k
Q2 cb bb 0 Q18
Rc2 v5 cb 10k
V5 v5 0 4.7
.model D48 D(is=2.5e-9 n=1.75 rs=0.6 tt=4n)
.model Q18 NPN(is=2e-14 bf=200 cje=10p cjc=3p tf=0.5n tr=50n)
.tran {T/20000} {T} 0 {T/20000}
.control
run
set wr_singlescale
wrdata pu.txt v(ca) v(cb) v(s)
quit
.endc
.end
"""
for A,rpm in [(0.6,300),(0.8,300),(1.5,500),(5,1500),(20,6000),(40,13000),(80,13000)]:
    open('pu.cir','w').write(net(A,rpm)); subprocess.run(['ngspice','-b','pu.cir'],capture_output=True)
    d=np.loadtxt('pu.txt'); t,a,b,s=d.T; T=60/rpm; t0=.3*T; deg=lambda x:(x-t0)/T*360
    ia=np.where(a<1)[0]; ib=np.where(b>3.0)[0]; ib=ib[t[ib]>t0]
    print(A,rpm,'A low from',deg(t[ia[0]]).round(2) if len(ia) else None,'to',deg(t[ia[-1]]).round(2) if len(ia) else None,'| B high from',deg(t[ib[0]]).round(2) if len(ib) else None,'to',deg(t[ib[-1]]).round(2) if len(ib) else None, 'idle',a[10].round(2),b[10].round(2))
