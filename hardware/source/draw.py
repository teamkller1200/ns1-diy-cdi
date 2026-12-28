import schemdraw, schemdraw.elements as e, matplotlib
matplotlib.use('Agg')
matplotlib.rcParams['font.family']='IPAGothic'
schemdraw.use('matplotlib')
import matplotlib.pyplot as plt
F='IPAGothic'
def D(): 
    d=schemdraw.Drawing(show=False); d.config(unit=2.4,fontsize=11,font=F,lw=1.4); return d
def net(d,at,txt,direction='right',color='#1f6fb2'):
    return d.add(e.Tag(width=max(1.5,.27*len(txt)*(1.0 if txt.isascii() else 1.5)+.5),height=.6).at(at).theta({'right':0,'left':180,'up':90,'down':270}[direction]).label(txt,fontsize=10,color=color) )
def gnd(d,at): return d.add(e.Ground().at(at))
def cap(d,at,l,loc='bottom',**k): return d.add(e.Capacitor().down().at(at).label(l,loc=loc,**k))
figs=[]
# ---------- 1 power
d=D()
d.add(e.Dot(open=True)); st=d.here
d.add(e.Label().at((st[0]-.2,st[1])).label('J1 +12V\n(キーON)',halign='right',fontsize=11))
f=d.add(e.Fuse().right().at(st).label('F1 2A'))
n0=f.end
d.add(e.Dot().at(n0))
z=d.add(e.Zener().down().at(n0).reverse().label('Z1 P4KE15A',loc='bottom',fontsize=9)); 
z2=d.add(e.Zener().down().reverse().label('Z2 P4KE6.8A',loc='bottom',fontsize=9)); gnd(d,z2.end)
s=d.add(e.Schottky().right().at(n0).length(3).label('D8 SB340LS'))
n1=s.end; d.add(e.Dot().at(n1)); 
d.add(e.Line().up(1.0).at(n1)); net(d,d.here,'VP','up')
c=cap(d,n1,'C1\n470μ35V'); gnd(d,c.end)
l=d.add(e.Line().right(2.2).at(n1)); n2=l.end; d.add(e.Dot().at(n2)); c=cap(d,n2,'C2\n100μ35V'); gnd(d,c.end)
l=d.add(e.Line().right(1.3).at(n2))
u=d.add(e.Ic(pins=[e.IcPin('IN',side='left'),e.IcPin('OUT',side='right'),e.IcPin('GND',side='bottom')],size=(2.6,1.6)).at(l.end).anchor('IN').label('U2 L7805CV',loc='top'))
gnd(d,u.GND)
l=d.add(e.Line().right(1.0).at(u.OUT)); n3=l.end; d.add(e.Dot().at(n3)); c=cap(d,n3,'C3\n100μ35V'); gnd(d,c.end)
l=d.add(e.Line().right(1.9).at(n3)); n4=l.end; d.add(e.Dot().at(n4)); c=cap(d,n4,'C4\n0.1μ'); gnd(d,c.end)
d.add(e.Line().up(1.0).at(n4)); net(d,d.here,'+5V','up')
s=d.add(e.Schottky().right().at(n4).length(2.8).label('D9 1S4')); net(d,s.end,'VCC')
d.add(e.Label().at((n4[0]+3.6,n4[1]-1.2)).label('VCC = Pro MicroのVCCピン(約4.7V)\nRAWピンは使わない',fontsize=9))
figs.append(('① 電源（Z1・Z2・F1は車体に付ける前に追加。机上はなしでOK）',d))
# ---------- 2 boost
d=D()
u=d.add(e.Ic(pins=[e.IcPin('V+',pin='6',side='left',slot='4/4'),e.IcPin('CT',pin='3',side='left',slot='2/4'),e.IcPin('GND',pin='4',side='left',slot='1/4'),
  e.IcPin('Ipk',pin='7',side='right',slot='4/4'),e.IcPin('CS+CD',pin='1,8',side='top'),e.IcPin('ES',pin='2',side='right',slot='3/4'),e.IcPin('FB',pin='5',side='right',slot='1/4',anchorname='FB')],
  size=(4.2,5.2),pinspacing=1.3).label('U1\nNJM2360AD',loc='center'))
vp=u['V+']
l=d.add(e.Line().left(1.2).at(vp)); a=l.end; d.add(e.Dot().at(a))
l=d.add(e.Line().up(3.6).at(a)); top=l.end; d.add(e.Dot().at(top)); net(d,(top[0]-.0,top[1]),'VP','left')
l=d.add(e.Line().left(1.4).at(a)); c=cap(d,l.end,'C5\n1μ',loc='top'); gnd(d,c.end)
cs=u['CS+CD']; l=d.add(e.Line().toy(top[1]).at(cs)); d.add(e.Dot().at(l.end)); 
c=d.add(e.Capacitor().left().at(u.CT).length(1.8).label('C6 1000p×2並列',fontsize=9)); d.add(e.Line().down(1.3).at(c.end)); gnd(d,d.here)
l=d.add(e.Line().left(.5).at(u.GND)); gnd(d,l.end)
l=d.add(e.Line().at(top).tox(u.Ipk[0]+1.0)); rs0=l.end; 
r=d.add(e.Resistor().right().at(rs0).label('R1 0.1Ω 3W')); n=r.end; d.add(e.Dot().at(n))
l=d.add(e.Line().down().at(n).toy(u.Ipk[1])); d.add(e.Line().left().tox(u.Ipk[0]))
ind=d.add(e.Inductor2(loops=4).right().at(n).length(3.2).label('L1 100μH 9A')); dr=ind.end; d.add(e.Dot().at(dr))
# fet
q=d.add(e.NFet(bulk=False).at((dr[0],u.ES[1]+.0)).anchor('drain').theta(0).reverse()) if False else None
fet=d.add(e.NFet().theta(0).at((dr[0],u.ES[1]+0.6)).anchor('drain').reverse().label('Q1 TK10A60D',loc='right',fontsize=10))
d.add(e.Line().at(dr).toy(fet.drain[1]))
d.add(e.Line().down(.5).at(fet.source)); gnd(d,d.here)
g=fet.gate
gx=u.ES[0]+1.0
es=d.add(e.Line().right(1.0).at(u.ES)); esn=es.end; d.add(e.Dot().at(esn))
# diode ES->gate
dg=d.add(e.Diode().right().at(esn).length(2.2).label('D4',loc='top')); gn=dg.end; d.add(e.Dot().at(gn))
d.add(e.Wire('|-').at(gn).to(g))
pn=d.add(e.BjtPnp(circle=True).theta(0).at((gn[0],gn[1]-.5)).anchor('emitter').label('Q2\n2SA1015',loc='right',fontsize=9))
d.add(e.Line().at(gn).to(pn.emitter))
jb=(esn[0],pn.base[1]); d.add(e.Wire('-').at(pn.base).to(jb)); d.add(e.Wire('-').at(esn).to(jb)); d.add(e.Dot().at(jb)); r2=d.add(e.Resistor().down().at(jb).length(2.0).label('R2 1k',loc='top',fontsize=10))
gnd(d,r2.end); d.add(e.Line().down(.35).at(pn.collector)); gnd(d,d.here)
# coupling
cc=d.add(e.Capacitor().right().at(dr).length(2.6).label('C7 1μ50V×2並列')); x=cc.end; d.add(e.Dot().at(x))
d1=d.add(e.Diode().up().at((x[0],x[1]-2.4)).length(2.4).label('D1',loc='bottom')); gnd(d,d1.start)
d2=d.add(e.Diode().right().at(x).length(2.4).label('D2')); hv=d2.end; d.add(e.Dot().at(hv)); net(d,(hv[0]+1.2,hv[1]),'HV 250V',color='#c0281e'); d.add(e.Line().at(hv).right(1.2))
# feedback
r3=d.add(e.Resistor().down().at(hv).length(1.9).label('R3 1M',loc='bottom')); r4=d.add(e.Resistor().down().length(1.9).label('R4 1M',loc='bottom')); fb=r4.end; d.add(e.Dot().at(fb))
r5=d.add(e.Resistor().down().at(fb).length(1.9).label('R5 10k',loc='bottom')); vr=d.add(e.ResistorVar().down().length(1.9).label('VR1 10k\n可変抵抗接続',loc='top',fontsize=9,ofst=.25)); gnd(d,vr.end)
yb=u.GND[1]-2.6
xr=hv[0]+1.7
d.add(e.Line().right(.6).at(u.FB)); k=d.here
d.add(e.Wire('-').at(k).to((k[0],yb))); d.add(e.Wire('-').at((k[0],yb)).to((xr,yb))); d.add(e.Wire('-').at((xr,yb)).to((xr,fb[1]))); d.add(e.Wire('-').at((xr,fb[1])).to(fb)); d.add(e.Dot().at((xr,fb[1])))
d.add(e.Wire('-').at((xr,fb[1])).to((xr+3.6,fb[1])))
c=d.add(e.Capacitor().down().at((xr+1.7,fb[1])).length(2.0).label('C8 1000p',loc='bottom',fontsize=9)); d.add(e.Dot().at((xr+1.7,fb[1]))); gnd(d,c.end)
d5=d.add(e.Diode().left().at((xr+6.0,fb[1])).length(2.4).label('D5',loc='bottom')); an=(xr+6.0,fb[1]); d.add(e.Dot().at(an))
r6=d.add(e.Resistor().up().at(an).length(2.0).label('R6 10k',loc='bottom')); net(d,r6.end,'+5V','up')
net(d,(xr+3.6,fb[1]+.0),'FB','up',color='#2a7d3c'); d.add(e.Dot().at((xr+3.6,fb[1])))
net(d,an,'HV_OFF (D10)','right',color='#2a7d3c')
figs.append(('② 昇圧 12V→250V（D1・D4・D5はPG2010、D2はSiCのPCDP05120G1）',d))
# ---------- 3 spark
d=D()
t=net(d,(0,0),'HV 250V','left',color='#c0281e'); l=d.add(e.Line().right(1.4).at((0,0))); a=l.end; d.add(e.Dot().at(a))
scr=d.add(e.SCR().down().at(a).length(2.8).label('SCR1\n8P4SMA',loc='bottom')); gnd(d,scr.end)
g=scr.gate; 
l=d.add(e.Line().at(g).tox(a[0]-1.6) if g[0]<a[0] else e.Line().at(g).tox(a[0]+1.6)); 
gate=l.end
c=d.add(e.Capacitor().right().at(a).length(3.4).label('C9 1μF 450V')); b=c.end; d.add(e.Dot().at(b))
d3=d.add(e.Diode().down().at(b).length(2.8).label('D3 SiC\nPCDP05120G1',loc='top',fontsize=10)); gnd(d,d3.end)
l=d.add(e.Line().right(1.5).at(b)); bb=l.end; d.add(e.Dot().at(bb)); r=d.add(e.Resistor().down().at(bb).length(2.8).label('R32 1M',loc='bottom',fontsize=10)); gnd(d,r.end); b=bb
l=d.add(e.Line().right(2.4).at(b)); 
d.add(e.Dot(open=True).at(l.end)); p=l.end; d.add(e.Label().at((p[0]-.1,p[1]+.45)).label('J2',fontsize=10))
tr=d.add(e.Transformer(t1=4,t2=8).at((p[0]+.6,p[1])).anchor('p1').label('点火コイル',loc='top'))
d.add(e.Line().at(p).to(tr.p1)); d.add(e.Line().down(.5).at(tr.p2)); gnd(d,d.here); d.add(e.Line().down(.3).at(tr.s2)); gnd(d,d.here)
l=d.add(e.Line().right(1.2).at(tr.s1)); sg=d.add(e.SparkGap().down().length(2.4).label('プラグ',loc='bottom')); gnd(d,sg.end)
# sensing
xs=a[0]
figs.append(('③ 点火と電圧の読み取り（HVとコイルの線は250V）',d))
d.push()
# gate drive to the left below
gx=gate[0]; 
d.add(e.Line().at(gate).down(3.2)); n=d.here; d.add(e.Dot().at(n))
c=cap(d,n,'C10 0.1μ',loc='bottom',fontsize=9); gnd(d,c.end)
l=d.add(e.Line().right(1.8).at(n)) ; d.add(e.Dot().at(l.end)); r=d.add(e.Resistor().down().at(l.end).label('R8 1k',loc='bottom')); gnd(d,r.end)
r=d.add(e.Resistor().left().at(n).length(3.0).label('R7 100Ω',loc='bottom')); em=r.end
q=d.add(e.BjtNpn(circle=True).theta(0).at(em).anchor('emitter').label('Q3\n2SC1815',loc='right',fontsize=9))
d.add(e.Line().up(.5).at(q.collector)); net(d,d.here,'+5V','up')
r=d.add(e.Resistor().left().at(q.base).length(2.2).label('R9 1k')); bn=r.end; d.add(e.Dot().at(bn)); net(d,bn,'SCR_GATE (D9)','left',color='#2a7d3c')
r=d.add(e.Resistor().down().at(bn).label('R10 10k',loc='bottom')); gnd(d,r.end)
# vcap sense at the right-lower
o=(9.5,n[1]-.6)
net(d,o,'HV 250V','left',color='#c0281e'); r=d.add(e.Resistor().right().at(o).label('R11 1M')); r=d.add(e.Resistor().right().label('R12 1M')); m=r.end; d.add(e.Dot().at(m))
r=d.add(e.Resistor().down().at(m).label('R13 10k',loc='bottom')); gnd(d,r.end)
l=d.add(e.Line().right(1.9).at(m)); d.add(e.Dot().at(l.end)); c=cap(d,l.end,'C11 1000p',fontsize=9); gnd(d,c.end); l=d.add(e.Line().right(1.2).at(l.end)); net(d,l.end,'VCAP (A0)',color='#2a7d3c')
o=(9.5,n[1]-5.0)
net(d,o,'VP','left'); r=d.add(e.Resistor().right().at(o).label('R14 10k')); m=r.end; d.add(e.Dot().at(m)); r=d.add(e.Resistor().down().at(m).label('R15 1k',loc='bottom')); gnd(d,r.end)
l=d.add(e.Line().right(1.9).at(m)); d.add(e.Dot().at(l.end)); c=cap(d,l.end,'C12 0.1μ',fontsize=9); gnd(d,c.end); l=d.add(e.Line().right(1.2).at(l.end)); net(d,l.end,'VBAT (A1)',color='#2a7d3c')
# ---------- 4 pickup
d=D()
d.add(e.Dot(open=True)); s=d.here; d.add(e.Label().at((s[0]-.2,s[1])).label('J3 ピックアップ\n信号線',halign='right',fontsize=11))
l=d.add(e.Line().right(1.0).at(s)); a=l.end; d.add(e.Dot().at(a))
def ch(y,rn,q,c,dn,rc,out,extra):
    p=(a[0],a[1]+y); d.add(e.Line().at(a).to(p)) if y else None
    r=d.add(e.Resistor().right().at(p).length(3).label(rn,fontsize=10)); b=r.end; d.add(e.Dot().at(b))
    di=d.add(e.Diode().up().at((b[0],b[1]-2.2)).length(2.2).label(dn,loc='top',fontsize=9)); gnd(d,di.start)
    l=d.add(e.Line().right(1.3).at(b)); d.add(e.Dot().at(l.end)); cc=d.add(e.Capacitor().down().at(l.end).length(2.2).label(c,loc='bottom',fontsize=9)); gnd(d,cc.end)
    l2=d.add(e.Line().right(1.7).at(l.end)); d.add(e.Dot().at(l2.end)); 
    extra(l2.end)
    l3=d.add(e.Line().right(1.2).at(l2.end))
    qq=d.add(e.BjtNpn(circle=True).theta(0).at(l3.end).anchor('base').label(q,loc='right',fontsize=9)); d.add(e.Line().at(qq.emitter).toy(b[1]-2.2)); gnd(d,d.here)
    d.add(e.Line().up(.4).at(qq.collector)); k=d.here; d.add(e.Dot().at(k)); rr=d.add(e.Resistor().up().at(k).length(2).label(rc,loc='top',fontsize=10)); net(d,rr.end,'VCC','up')
    l=d.add(e.Line().right(2.0).at(k)); net(d,l.end,out,color='#2a7d3c')
def exA(p):
    r=d.add(e.Resistor().down().at(p).length(2.2).label('R18 1M',loc='bottom',fontsize=9)); gnd(d,r.end)
def exB(p):
    r=d.add(e.Resistor().up().at(p).length(2.6).label('R22+R23\n10k×2直列',loc='top',fontsize=9)); net(d,r.end,'VCC','up')
ch(0,'R16∥R17 10k×2並列','Q4 2SC1815','C13\n1000p','D6','R19 10k','A: 正の波',exA)
ch(-9.0,'R20∥R21 10k×2並列','Q5 2SC1815','C14\n1000p','D7','R24 10k','B: 負の波',exB)
d.add(e.Label().at((a[0]+5,a[1]-12.4)).label('J6でAとBをD4(先に来る波)とD7(後の波)へジャンパーで振り分ける。D6・D7はPG2010',fontsize=10))
figs.append(('④ ピックアップ入力（正負どちらの波でも受けられる）',d))
# ---------- 5 mcu
d=D()
L=['D4','D7','D5','D6','A0','A1']; Rr=['D9','D10','D1/TX','D0/RX','VCC','GND']
pins=[e.IcPin(n,side='left',slot=f'{6-i}/6',anchorname='l%d'%i) for i,n in enumerate(L)]+[e.IcPin(n,side='right',slot=f'{6-i}/6',anchorname='r%d'%i) for i,n in enumerate(Rr)]
u=d.add(e.Ic(pins=pins,size=(4.5,8.4),pinspacing=1.4).label('Pro Micro\n5V/16MHz',loc='center'))
G='#2a7d3c'
for i,t in enumerate(['PU_LEAD','PU_TRAIL']): net(d,getattr(u,'l%d'%i),t,'left',color=G)
r=d.add(e.Resistor().left().at(u.l2).length(2.6).label('R25 10k',fontsize=9)); d.add(e.Dot(open=True).at(r.end)); d.add(e.Label().at((r.end[0]-.2,r.end[1])).label('J5 STOP入力(未確定)',halign='right',fontsize=10))
r=d.add(e.Resistor().left().at(u.l3).length(2.6).label('R27 1k',fontsize=9)); d.add(e.Dot(open=True).at(r.end)); d.add(e.Label().at((r.end[0]-.2,r.end[1])).label('J5 MAP カーブ切替スイッチ→GND',halign='right',fontsize=10))
net(d,u.l4,'VCAP','left',color=G); net(d,u.l5,'VBAT','left',color=G)
net(d,u.r0,'SCR_GATE',color=G); net(d,u.r1,'HV_OFF',color=G)
r=d.add(e.Resistor().right().at(u.r2).length(2.4).label('R28 1k',fontsize=9)); m=r.end; d.add(e.Dot().at(m))
r=d.add(e.Resistor().up().at(m).length(2.4).label('R29+R30\n1k×2直列',loc='bottom',fontsize=9)); d.add(e.Line().right(.8)); gnd(d,d.here)
l=d.add(e.Line().right(2.9).at(m)); m2=l.end; d.add(e.Dot().at(m2)); l=d.add(e.Line().right(1.3).at(m2)); d.add(e.Dot().at(l.end)); 
d.add(e.Label().at((l.end[0]+.3,l.end[1]+.0)).label('J4 TX: BLE(XIAO ESP32C3) RX',halign='left',fontsize=10))
l=d.add(e.Line().up(2.6).at(m2)); r=d.add(e.Resistor().right().at(l.end).length(2.4).label('R43 10k',fontsize=9)); d.add(e.Dot().at(r.end)); d.add(e.Label().at((r.end[0]+.3,r.end[1])).label('J7 CDI: メーターへ (3.3V)',halign='left',fontsize=10))
r=d.add(e.Resistor().right().at(u.r3).length(2.4).label('R31 1k',loc='bottom',fontsize=9)); l=d.add(e.Line().right(4.2)); d.add(e.Dot().at(l.end)); d.add(e.Label().at((l.end[0]+.3,l.end[1])).label('J4 RX: BLE TX (3.3V)',halign='left',fontsize=10))
net(d,u.r4,'VCC'); d.add(e.Line().right(.5).at(u.r5)); gnd(d,d.here)
d.add(e.Label().at((u.r4[0]+3.2,u.r4[1]-.6)).label('D5: R26 10kでVCCへ、C15 0.1μでGNDへ\nVCC-GND間にC16 0.1μ(ピンのすぐ横)\nBLEの電源は+5Vから。メーターの電源は別に取る',halign='left',fontsize=10))
for i,(q,rn,a,b) in enumerate([('X4','R44 1k','J8 X4: XIAO D4 (送信)','J7 X4: メーターの受信へ'),('X5','R45 1k','J8 X5: XIAO D5 (受信)','J7 X5: メーターの送信から')]):
    o=(u.r5[0]+3.4,u.r5[1]-2.4-1.3*i); d.add(e.Dot().at(o)); d.add(e.Label().at((o[0]-.3,o[1])).label(a,halign='right',fontsize=10)); r=d.add(e.Resistor().right().at(o).length(2.8).label(rn,fontsize=9)); d.add(e.Dot().at(r.end)); d.add(e.Label().at((r.end[0]+.3,r.end[1])).label(b,halign='left',fontsize=10))
d.add(e.Label().at((u.r5[0]+.6,u.r5[1]-4.9)).label('J7(メーター用): 上からGND、CDI、X4、X5。電源は出さない。R43〜R45とJ7、J8はメーターを付けるときだけ要る',fontsize=9))
figs.append(('⑤ マイコンと通信端子',d))
# ---------- 6 test
d=D(); G='#2a7d3c'; Rr_='#c0281e'
o=(0,0); net(d,o,'HV 250V','left',color=Rr_)
r=d.add(e.Resistor().right().at(o).length(3).label('R33∥R34\n1M×2並列',fontsize=9)); r=d.add(e.Resistor().right().length(3).label('R35∥R36\n1M×2並列',fontsize=9)); x=r.end
l=d.add(e.LED().down().at(x).length(2.2).label('LED1 赤',loc='bottom',fontsize=10)); gnd(d,l.end)
d.add(e.Label().at((x[0]+.9,x[1]-.3)).label('光っている間は高圧が残っている',halign='left',fontsize=9))
o=(0,-4.6); net(d,o,'HV 250V','left',color=Rr_)
r=d.add(e.Resistor().right().at(o).length(3).label('R37 1M',fontsize=10)); r=d.add(e.Resistor().right().length(3).label('R38 1M',fontsize=10)); x=r.end; d.add(e.Dot().at(x))
r=d.add(e.Resistor().down().at(x).length(2.2).label('R39 10k',loc='bottom',fontsize=10)); gnd(d,r.end)
l=d.add(e.Line().right(1.4).at(x)); net(d,l.end,'TP2',color=G)
d.add(e.Label().at((x[0]+3.4,x[1]-.9)).label('VCAP(A0)の所がTP1。どちらも HVの1/201',halign='left',fontsize=9))
o=(0,-9.0); net(d,o,'HV_OFF (D10)','left',color=G)
r=d.add(e.Resistor().right().at(o).length(3).label('R42 1k',fontsize=10)); sw=d.add(e.Switch().right().length(2.4).label('SW1 充電',fontsize=10)); d.add(e.Line().right(.6)); d.add(e.Line().down(.4)); gnd(d,d.here)
d.add(e.Label().at((6.9,-9.0)).label('入れると充電する(Pro Microを挿したら切っておく)',halign='left',fontsize=9))
o=(0,-13.2); net(d,o,'+5V','left')
sw=d.add(e.Button().right().at(o).length(2.4).label('SW2 点火',fontsize=10)); r=d.add(e.Resistor().right().length(2.6).label('R40 100Ω',fontsize=10)); f=r.end; d.add(e.Dot().at(f))
c=d.add(e.Capacitor().down().at(f).length(2.2).label('C17 1μ×2並列',loc='bottom',fontsize=9)); gnd(d,c.end)
l=d.add(e.Line().right(3.4).at(f)); f2=l.end; d.add(e.Dot().at(f2)); r=d.add(e.Resistor().down().at(f2).length(2.2).label('R41 10k',loc='bottom',fontsize=10)); gnd(d,r.end)
l=d.add(e.Line().right(1.6).at(f2)); f3=l.end; d.add(e.Dot().at(f3))
di=d.add(e.Diode().right().at(f3).length(2.4).label('D11',fontsize=10)); net(d,di.end,'SCR_GATE (D9)',color=G)
l=d.add(e.Line().up(1.8).at(f3)); di=d.add(e.Diode().right().at(l.end).length(2.4).label('D10',fontsize=10)); net(d,di.end,'FB',color=G)
d.add(e.Label().at((0,-16.6)).label('SW2を押すと、先に昇圧が止まってからサイリスタが入る。D10・D11はPG2010',halign='left',fontsize=9))
o=(0,-18.4); d.add(e.Dot(open=True).at(o)); d.add(e.Label().at((-.2,-18.4)).label('放電用の線の先',halign='right',fontsize=10))
r=d.add(e.Resistor().right().at(o).length(3).label('1k×2並列',fontsize=10)); d.add(e.Line().right(.8)); gnd(d,d.here)
d.add(e.Label().at((4.6,-18.4)).label('J2のGNDにはんだ付け。TP_HVとTP_COILに当てて放電する',halign='left',fontsize=9))
figs.append(('⑥ 手動の点火・測定・放電',d))
import io
from PIL import Image,ImageDraw,ImageFont
ims=[]
for i,(t,d) in enumerate(figs):
    d.save(f'p{i+1}.png',dpi=110,transparent=False); d.save(f'p{i+1}.svg')
    im=Image.open(f'p{i+1}.png').convert('RGB'); ims.append((t,im)); print(t,im.size)
font=ImageFont.truetype('/usr/share/fonts/opentype/ipafont-gothic/ipag.ttf',34); big=ImageFont.truetype('/usr/share/fonts/opentype/ipafont-gothic/ipag.ttf',46)
W=max(max(im.size[0] for _,im in ims)+80,1500); H=110+sum(im.size[1]+90 for _,im in ims)
pg=Image.new('RGB',(W,H),'white'); dr=ImageDraw.Draw(pg); dr.text((40,30),'NS-1用 自作DC-CDI 回路図 v1.3（車体側の配線は未確定）',fill='black',font=big); y=110
for t,im in ims:
    dr.line((30,y,W-30,y),fill='#999',width=2); dr.text((40,y+16),t,fill='#111',font=font); pg.paste(im,(40,y+66)); y+=im.size[1]+90
pg.save('all.png'); print(pg.size)
