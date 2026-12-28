import gen2, numpy as np, csv
R=10.1e3; out=[]
def go(label,name,**kw):
    r,d=gen2.an(name,quiet=True,fbR=R,**kw); out.append(dict(条件=label,**{k:round(float(v),3) for k,v in r.items()})); 
    print(label,f"V={r['V']:.0f}-{r['Vmax']:.0f} chg={r['chg']:.2f}/{r['room']:.2f}ms Iin={r['Iin']:.2f} Vd={r['Vd']:.0f} off={r['off']:.0f}us Q1={r['Pcond']+r['Psw']:.2f}W D3={r['PD3']:.2f}W",flush=True); return r,d
T=dict(Cc='1.6u'); W=dict(Cc='1.4u',L0=80e-6,Vs=.25,rds=1.3,tt='6u')
for v in (8,10,12,14): r=go(f'標準 {v}V 13000回転',f'a{v}',vin=v,rpm=13000,tstop=30e-3,first=9e-3,**T); D12=r[1] if v==12 else (D12 if v>12 else None)
for v in (8,10,12,14): go(f'悪い側 {v}V 13000回転',f'b{v}',vin=v,rpm=13000,tstop=36e-3,first=12e-3,**W)
go('標準 12V 15000回転','c12',vin=12,rpm=15000,tstop=30e-3,first=9e-3,**T)
go('標準 8V 3000回転','c8',vin=8,rpm=3000,tstop=60e-3,first=15e-3,**T)
go('悪い側 8V 3000回転','d8',vin=8,rpm=3000,tstop=60e-3,first=15e-3,**W)
go('標準 12V 1500回転','e12',vin=12,rpm=1500,tstop=100e-3,first=15e-3,**T)
P=gen2.PG('3u')
for v in (8,10,12):
    go(f'【替える前】D2とD3もPG2010 {v}V 13000回転',f'p{v}',vin=v,rpm=13000,tstop=30e-3,first=9e-3,d2=P,d3=P,**T)
with open('昇圧の計算結果.csv','w',encoding='utf-8-sig',newline='') as f:
    w=csv.DictWriter(f,fieldnames=out[0].keys()); w.writeheader(); w.writerows(out)
import matplotlib; matplotlib.use('Agg'); import matplotlib.pyplot as plt
plt.rcParams['font.family']='IPAGothic'; plt.rcParams['axes.unicode_minus']=False
dp=np.loadtxt('n_p12.txt',skiprows=1); d=D12
fig,ax=plt.subplots(2,1,figsize=(9,6),sharex=True)
ax[0].plot(d[:,0]*1e3,d[:,1]-d[:,2],color='#1f6fb2',lw=1.6,label='今の部品（D2・D3がSiC）'); ax[0].plot(dp[:,0]*1e3,dp[:,1]-dp[:,2],color='#c8501e',lw=1.2,ls='--',label='替える前（全部PG2010）: 90V前後で止まる')
ax[0].set_ylabel('コンデンサ電圧 [V]'); ax[0].legend(loc='center right',fontsize=9); ax[0].grid(alpha=.3); ax[0].set_ylim(-10,290); ax[0].set_title('13,000回転・電源12Vの計算結果（点火は4.6msごと）')
ax[1].plot(d[:,0]*1e3,d[:,4],color='#1f6fb2',lw=.5); ax[1].set_ylabel('コイルL1の電流 [A]'); ax[1].set_xlabel('時間 [ms]'); ax[1].grid(alpha=.3); ax[1].set_xlim(0,30); fig.tight_layout(); fig.savefig('charge.png',dpi=130)
