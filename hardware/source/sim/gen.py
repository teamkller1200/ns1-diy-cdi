import sys
def net(vin=12.0,rpm=13000,L='100u',Rsc=0.1,Ct='2n',Cc='2u',Cm='1u',inh=800e-6,tstop=20e-3,out='o.txt',Lp='0.5m',k=0.92,save=True,first=6e-3,gap=12e3,fbR=13.2e3+0,rds=0.7,step='0.2u'):
    T=60/rpm
    return f"""* NS-1 DC-CDI
.param vin={vin}
Vb bat 0 {vin}
Rb bat b1 0.15
Dpol b1 vp DS
Cin vp ci 470u
Rcin ci 0 0.06
* sense + inductor
Rsc vp sw {Rsc}
L1 sw l1 {L}
RL l1 d 0.03
* mosfet as switch + body diode
S1 d 0 g 0 MSW
Dbody 0 d DB
Cds d 0 150p
* coupling cap
Rcc d cx 0.02
Cc cx x {Cc}
D1 0 x DF
D2 x a DF
* main cap, SCR, coil
Cm a b {Cm}
Rfb1 a fb 2meg
Rfb2 fb 0 {fbR}
Rvs a vs 2meg
Rvs2 vs 0 10k
Dcoil b 0 DF
* SCR (behavioural): state node s
Bscr a k0 I=V(s)>0.5 ? V(a,k0)/0.03 : V(a,k0)/5e7
Dscr k0 k1 DSCR
Vscr k1 0 0
Bs s 0 I= (V(gt)>0.5 || i(Vscr)>10m) ? (V(s)-1)/20 : (V(s)-0)/50
Cs s 0 1u IC=0
Vgt gt 0 PULSE(0 1 {first} 1u 1u 100u {T})
Vinh inh 0 PULSE(0 1 {first-20e-6} 1u 1u {inh+20e-6} {T})
* ignition coil (assumed values)
Rp b p1 0.3
Lp p1 0 {Lp}
Ls hv 0 {float(Lp[:-1])*1e-3*80*80}
K1 Lp Ls {k}
Rs hv h2 4k
Cplug h2 0 40p
Sg h2 g2 h2 0 GAP
Sg2 h2 g2 0 h2 GAP
Bg g2 0 I=V(g2)/(1000)*1/(1+0) - 0.6*tanh(V(g2)/50)*0
* MC34063 behavioural
Bct 0 ct I= V(dis)>0.5 ? -220u : (V(vp,sw)>0.33 ? 3m : 35u)
Cct ct 0 {Ct} IC=0.8
Sdis v5 dis ct 0 OSC
Rdis dis 0 10k
V5 v5 0 1
Bq q 0 I= V(dis)>0.5 ? V(q)/10 : ((V(fb)<1.25 && V(inh)<0.5) ? (V(q)-1)/10 : 0)
Cq q 0 10n IC=0
Bg1 g 0 V=V(q)>0.5 ? 1:0
.model OSC SW(vt=1.0 vh=0.25 ron=1 roff=1e9)
.model MSW SW(vt=0.5 vh=0.1 ron={rds} roff=1e7)
.model GAP SW(vt={gap*0.55} vh={gap*0.45} ron=10 roff=1e10)
.model DS D(is=1e-6 n=1.05 rs=0.03 bv=60)
.model DF D(is=1e-9 n=1.8 rs=0.05 bv=1000 cjo=30p tt=30n)
.model DB D(is=1e-9 n=1.5 rs=0.05)
.model DSCR D(is=1e-8 n=1.8 rs=0.03)
.options method=gear reltol=2e-3 abstol=1e-9 vntol=1e-5 itl4=200 
.tran {step} {tstop} 0 {step} uic
.control
run
set wr_singlescale
set wr_vecnames
wrdata {out} v(a) v(b) v(d) i(L1) i(Vscr) v(cx,x) v(hv) i(Vb) v(vp) v(g) v(s) v(fb)
quit
.endc
.end
"""
