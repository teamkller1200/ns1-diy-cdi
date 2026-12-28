"""実際の部品の値を入れた計算。
D1=PG2010(整流用, 蓄積時間tt), D2/D3=PCDP05120G1(SiC, 逆回復なし), L1=T80-26鉄粉(電流で減る), C7=X7Rの目減り"""
import numpy as np, subprocess, sys, gen
MU=lambda H: np.sqrt((10090+13.1*H+2.12e-2*H*H)/(1+5.05e-3*H+1.17e-3*H*H))/100
def Lcurve(L0,N=44.5,le=5.14):
    i=np.linspace(0,14,1401); H=.4*np.pi*N*i/le; L=L0*np.minimum(1,MU(H)/MU(0)); lam=np.concatenate([[0],np.cumsum((L[1:]+L[:-1])/2*np.diff(i))]); 
    x=lam*1e4; A=np.vstack([x,x**3,x**5]).T; c,*_=np.linalg.lstsq(A[:900],i[:900],rcond=None); return c,i,L,A@c
PG=lambda tt:f'D(is=1e-9 n=1.8 rs=0.05 bv=1000 cjo=60p tt={tt})'
SIC='D(is=1e-14 n=1.05 rs=0.1 bv=1200 cjo=290p vj=1.1 m=0.45 tt=0)'
def net2(L0=100e-6,tt='3u',d1=None,d2=SIC,d3=SIC,out='o.txt',Vs=.33,**kw):
    c,*_=Lcurve(L0); s=gen.net(out=out,**kw)
    s=s.replace(f"L1 sw l1 {kw.get('L','100u')}",f"Bfl 0 fl I=V(sw,l1)*1e4\nCfl fl 0 1 IC=0\nRfl fl 0 1e9\nBL1 sw lx I={c[0]:.6g}*V(fl)+{c[1]:.6g}*V(fl)^3+{c[2]:.6g}*V(fl)^5\nVL1 lx l1 0")
    s=s.replace('i(L1)','i(VL1)').replace('V(vp,sw)>0.33',f'V(vp,sw)>{Vs}')
    s=s.replace('D1 0 x DF','Vd1 0 z1 0\nD1 z1 x DA').replace('D2 x a DF','Vd2 x z2 0\nD2 z2 a DC').replace('Dcoil b 0 DF','Vd3 b z3 0\nDcoil z3 0 DE').replace('Cm a b','Vc9 a z9 0\nCm z9 b').replace('Cin vp ci','Vci vp z8 0\nCin z8 ci').replace('S1 d 0 g','Vq d zq 0\nS1 zq 0 g')
    s=s.replace('.model DB ',f'.model DA {d1 or PG(tt)}\n.model DC {d2}\n.model DE {d3}\n.model DB ')
    return s.replace('v(s) v(fb)\nquit','v(s) v(fb) i(Vd1) i(Vd2) i(Vd3) i(Vc9) i(Vci) i(Vq) v(d) v(ct) v(b)\nquit')
def run2(name,**kw):
    out=f'n_{name}.txt'; open(f'n_{name}.cir','w').write(net2(out=out,**kw))
    p=subprocess.run(['ngspice','-b',f'n_{name}.cir'],capture_output=True,text=True,timeout=1500)
    try: return np.loadtxt(out,skiprows=1)
    except Exception: print(p.stdout[-800:],p.stderr[-800:]); raise
def an(name,quiet=False,**kw):
    d=run2(name,**kw); t=d[:,0]; rpm=kw.get('rpm',13000); T=60/rpm; first=kw.get('first',6e-3); inh=kw.get('inh',800e-6); rds=kw.get('rds',.7)
    a=d[:,1]; b=d[:,2]; vd=d[:,3]; iL=d[:,4]; isc=d[:,5]; vcc=d[:,6]; hv=d[:,7]; ib=d[:,8]; vp=d[:,9]; g=d[:,10]
    fires=[first+i*T for i in range(50) if first+i*T<t[-1]-.2e-3]; vb=np.array([np.interp(f-2e-6,t,a) for f in fires])
    f0,f1=fires[-2],fires[-1]; m=(t>=f0)&(t<=f1); dt=np.gradient(t)
    av=lambda x:(x*dt)[m].sum()/dt[m].sum(); rms=lambda x:np.sqrt(av(x*x))
    idx=np.where(m&(isc>.01))[0]; off=(t[idx[-1]]-f0)*1e6
    q=(t>f0+inh)&(t<f1); v=a[q]; i=np.argmax(v>=.95*vb[-1]); chg=(t[q][i]-f0-inh)*1e3 if v.max()>=.95*vb[-1] else np.nan
    gm=g[m]>.5; tm=t[m]; ups=np.where(np.diff(gm.astype(int))==1)[0]; dn=np.where(np.diff(gm.astype(int))==-1)[0]
    per=np.diff(tm[ups]); fmax=1/np.percentile(per,10) if len(per)>3 else np.nan; nsw=len(ups)/(tm[-1]-tm[0])
    iq=d[:,18]; pq=av(iq**2*rds*(g>.5))
    psw=.5*np.sum([np.interp(tm[k]+2e-7,t,vd)*iL[m][k] for k in dn])*60e-9/(tm[-1]-tm[0])   # 切れる時60nsと仮定
    vf=lambda i,rs,v0:np.where(i>0,i*(v0+rs*i),0)
    r=dict(V=vb.min(),Vmax=vb.max(),Vd=vd.max(),chg=chg,room=(T-inh)*1e3,off=off,Iin=av(-ib),ILpk=iL[m].max(),IL_abs=iL.max(),Vc7=np.abs(vcc).max(),
      Q1rms=rms(iq),Q1pk=iq[m].max(),Pcond=pq,Psw=psw,D1av=av(d[:,13]),D1pk=d[m,13].max(),D1rr=d[m,13].min(),D2av=av(d[:,14]),D2pk=d[m,14].max(),D3av=av(d[:,15]),D3pk=d[m,15].max(),D3rms=rms(d[:,15]),
      PD3=av(vf(d[:,15],.1,.95)),C9rms=rms(d[:,16]),C9pk=np.abs(d[m,16]).max(),Cinrms=rms(d[:,17]),C7rms=np.sqrt(rms(d[:,13])**2+rms(d[:,14])**2),SCRpk=isc[m].max(),SCRav=av(isc),didt=np.max(np.gradient(isc[m],t[m]))/1e6 if 0 else np.nan,fsw=nsw,fmax=fmax,hv=hv.min()/1e3,PR1=rms(iL)**2*.1)
    # SCRの立ち上がり: 点火後2us
    k=(t>f0)&(t<f0+20e-6); r['didt']=(isc[k].max()-0)/max((t[k][np.argmax(isc[k]>=.9*isc[k].max())]-f0)*1e6,.01)
    if not quiet: print(name,' '.join(f'{k}={v:.3g}' for k,v in r.items()),flush=True)
    return r,d
if __name__=='__main__':
    c,i,L,fit=Lcurve(100e-6); 
    for x in (1,2,3.3,3.9): print('L at',x,'A =',round(np.interp(x,i,L)*1e6,1),'uH  fit err',round(np.interp(x,i,fit)-x,3))
    R=10.1e3
    for v in (8,10,12,14.5):
        an(f'typ{v}',vin=v,rpm=13000,fbR=R,tstop=30e-3,Cc='1.6u',first=9e-3)
    for v in (8,10,12,14.5):
        an(f'worst{v}',vin=v,rpm=13000,fbR=R,tstop=36e-3,Cc='1.4u',first=12e-3,L0=80e-6,Vs=.25,rds=1.3,tt='6u')
