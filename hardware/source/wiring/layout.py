# 配置(pl)と配線(rt)を読み、被覆線を引き、接続リストを作り、回路のネットリストと照合する
import heapq, math, sys, json
from collections import defaultdict
from parts_geo import *
from gen import seg, cells, pinpos, rects
STAGE={}
def st(s,names): 
    for n in names.split(): STAGE[n]=s
st(1,'J1 D8 C1 C2 U2 C3 C4 D9 C16 TPG PM')
st(2,'Q1 L1 C7a C7b D1 D2 C9 D3 R32 J2 TP_HV TP_COIL R3 R4 R33 R34 R35 R36 R37 R38 R11 R12 R1 U1 VR1 C5 C6a C6b C8 R2 D4 Q2 R5 D5 R6 R42 SW1 LED1 R13 C11 R39 TP1 TP2')
st(3,'SCR1 C10 R8 R7 Q3 R9 R10 SW2 R40 C17a C17b R41 D10 D11')
st(4,'J3 R16 R17 D6 C13 R18 Q4 R19 R20 R21 D7 C14 R22 R23 Q5 R24 J6 J5 R25 R26 C15 R27 R14 R15 C12')
st(5,'Z1 Z2 J4 R28 R29 R30 R31')
# Pro Microの足は、その信号を使う段階で配線する
PMST={'GNDL':1,'VCC':1,'HVOFF':2,'VCAP':2,'GATE':3,'D4':4,'D5':4,'D6':4,'D7':4,'VBAT':4,'TX':5,'RX':5}
class L: pass
def load(pl):
    o=L(); o.parts={}; o.pins=[]
    for p in F: o.parts[p['ref']]=(p,*p['fix'],False)
    M_={p['ref']:p for p in M}
    for l in open(pl).read().splitlines()[1:]:
        s,x,y,k,a=l.split(); o.parts[s]=(M_[s],int(x),int(y),int(k),a=='1')
    refresh(o); o.groups=[]
    for l in open(pl[:-4]+'.rt'):
        t=l.split(); n=t[1]; k=int(t[2]); ps=[(int(t[3+2*i]),int(t[4+2*i])) for i in range(k)]; e=t[4+2*k:-1]
        E=[((int(e[i]),int(e[i+1])),(int(e[i+2]),int(e[i+3]))) for i in range(0,len(e),4)]
        o.groups.append([n,ps,E])
    return o
def refresh(o):
    o.pins=[]
    for ref,(p,c,r,k,a) in o.parts.items():
        for nm,x,y,n in pinpos(p,c,r,k,a): o.pins.append((ref,nm,x,y,n))
def hvcells(o):
    h=set()
    for n,wl in HVW.items():
        if n in HVN: h|=cells(wl)
    return h|{(x,y) for _,_,x,y,n in o.pins if n in HVN}
def build(o):
    """net -> list of edges ('b',cell,cell) / ('j',cell,cell,path)"""
    hv=hvcells(o); near=lambda c:any((c[0]-x)**2+(c[1]-y)**2<4 for x,y in hv)
    ban={(c,r) for c in range(0,W+2) for r in range(0,H+2) if near((c,r)) or c<1 or r<1 or c>W or r>H or (c,r) in MISSING}
    E=defaultdict(list)
    for n,wl in HVW.items():
        if n in HVN:
            for s in wl:
                for i in range(len(s)-1):
                    q=seg(s[i],s[i+1]); E[n]+= [('b',q[j],q[j+1]) for j in range(len(q)-1)]
    pin=defaultdict(set)
    for ref,nm,x,y,n in o.pins: pin[(x,y)].add((ref,nm,n))
    use=defaultdict(float); deg=defaultdict(int); bare=set()
    gr=defaultdict(list)
    for n,ps,e in o.groups:
        E[n]+= [('b',a,b) for a,b in e]; cs=set(ps)|{c for x in e for c in x}; gr[n].append(cs)
        for a,b in e: deg[a]+=1; deg[b]+=1; bare|={a,b}
    def path(A,B):
        d={};pv={};h=[]
        for a in A:
            if a in ban: continue
            c0=(0 if a in pin else 1.2)+.8*max(0,deg[a]-1); d[a]=c0; heapq.heappush(h,(c0,a))
        T={b:(0 if b in pin else 1.2)+.8*max(0,deg[b]-1) for b in B if b not in ban}
        best=(1e9,None)
        while h:
            dd,c=heapq.heappop(h)
            if dd>d[c]: continue
            if dd>=best[0]: break
            if c in T and dd+T[c]<best[0]: best=(dd+T[c],c)
            for dx in(-1,0,1):
                for dy in(-1,0,1):
                    q=(c[0]+dx,c[1]+dy)
                    if q==c or q in ban: continue
                    w=dd+math.hypot(dx,dy)*(1+.35*use[q]+.35*(q in bare))
                    if w<d.get(q,1e9)-1e-9: d[q]=w; pv[q]=c; heapq.heappush(h,(w,q))
        if best[1] is None: return None
        c=best[1]; P=[c]
        while c in pv: c=pv[c]; P.append(c)
        return best[0],P[::-1]
    def los(a,b):
        k=int(8*max(abs(a[0]-b[0]),abs(a[1]-b[1]),1))
        for i in range(k+1):
            x=a[0]+(b[0]-a[0])*i/k; y=a[1]+(b[1]-a[1])*i/k
            if any((x-u)**2+(y-v)**2<3.95 for u,v in hv): return False
        return True
    def pull(P):
        o_=[P[0]]; i=0
        while i<len(P)-1:
            j=len(P)-1
            while j>i+1 and not los(P[i],P[j]): j-=1
            o_.append(P[j]); i=j
        return o_
    jobs=[]
    for n,g in gr.items():
        g=[set(x) for x in g]
        while len(g)>1:
            b=None
            for i in range(len(g)):
                for j in range(i):
                    q=path(g[i],g[j])
                    if q and (b is None or q[0]<b[0]): b=(q[0],q[1],i,j)
            assert b,n
            _,P,i,j=b; P2=pull(P); E[n].append(('j',P[0],P[-1],P2)); deg[P[0]]+=1; deg[P[-1]]+=1
            for c in P: use[c]+=1
            g[j]|=g[i]; del g[i]
    # アースの星形: C1のマイナス足に集める
    star=[(x,y) for ref,nm,x,y,n in o.pins if ref=='C1' and nm=='−'][0]; o.star=star; o.links=[]
    sc=[c for c in next(g for g in gr['GNDP'] if star in g)]
    for n in ('GNDS','GNDU','GNDL'):
        A=set().union(*gr[n]); 
        if n=='GNDS': A={(x,y) for r,nm,x,y,k in o.pins if r in('J2','SCR1','LED1','C10','R8') and k==n}
        q=path({star}|{c for c in sc if abs(c[0]-star[0])+abs(c[1]-star[1])<=1},A); assert q,n
        P=q[1]; E['LINK_'+n]=[('j',P[0],P[-1],pull(P))]; deg[P[0]]+=1; deg[P[-1]]+=1
        for c in P: use[c]+=1
    o.E=E; return o
def check(o,verbose=True):
    err=[]
    # 1. 穴: 範囲、欠け、重なり
    occ={}
    for ref,nm,x,y,n in o.pins:
        if not(1<=x<=W and 1<=y<=H) or (x,y) in MISSING: err.append(f'穴なし {ref}.{nm} {x}-{y}')
        if (x,y) in occ: err.append(f'同じ穴 {occ[(x,y)]} {ref}.{nm}')
        occ[(x,y)]=f'{ref}.{nm}'
    # 2. 裏の銅のつながりを、ネット名を使わずに作る
    par={}
    def fd(a):
        par.setdefault(a,a)
        while par[a]!=a: par[a]=par[par[a]]; a=par[a]
        return a
    for n,es in o.E.items():
        for e in es:
            if e[0]=='b': assert abs(e[1][0]-e[2][0])+abs(e[1][1]-e[2][1])==1
            par[fd(e[1])]=fd(e[2])
    got=defaultdict(set); want=defaultdict(set)
    gm=lambda n:'GND' if n.startswith('GND') else n
    for ref,nm,x,y,n in o.pins: got[fd((x,y))].add((ref,nm,x,y)); want[gm(n)].add((ref,nm,x,y))
    G=sorted(map(sorted,got.values())); Wn=sorted(map(sorted,want.values()))
    if G!=Wn:
        gs={tuple(g) for g in G}
        for n,w in want.items():
            if tuple(sorted(w)) not in gs: err.append(f'つながり不一致 {n}: '+str([[p[0]+"."+p[1] for p in g] for g in G if set(g)&w])[:300])
    # 3. 高圧の間隔(穴2つ以上=5.08mm)。C7の両側と、分圧の中間点どうしは同じくらいの電圧なので除く
    cell=defaultdict(set)
    for ref,nm,x,y,n in o.pins: cell[(x,y)].add(gm(n))
    for n,es in o.E.items():
        for e in es:
            m=gm(n.replace('LINK_',''))
            if e[0]=='b': cell[e[1]].add(m); cell[e[2]].add(m)
            else: cell[e[1]].add(m); cell[e[2]].add(m)
    for c,s in cell.items():
        if len(s)>1: err.append(f'ショート {c} {s}')
    ok=lambda a,b:{a,b}=={'DRN','X'} or {a,b}<={'M34','M37','M1112','MLED'}
    mind=99
    for c,s in cell.items():
        a=next(iter(s))
        if a not in HVN: continue
        for q,t in cell.items():
            b=next(iter(t))
            if a==b or ok(a,b): continue
            d=math.dist(c,q); mind=min(mind,d)
            if d<2: err.append(f'高圧が近い {a}{c} {b}{q} {d:.2f}')
    # 被覆線と高圧の距離
    mj=99
    for n,es in o.E.items():
        for e in es:
            if e[0]=='j':
                P=e[3]
                for a,b in zip(P,P[1:]):
                    for i in range(41):
                        x=a[0]+(b[0]-a[0])*i/40;y=a[1]+(b[1]-a[1])*i/40
                        for c,s in cell.items():
                            if next(iter(s)) in HVN: mj=min(mj,math.dist((x,y),c))
    if mj<1.95: err.append(f'被覆線が高圧に近い {mj:.2f}')
    hvp=[(x,y) for _,_,x,y,n in o.pins if n in HVN]; tm=99
    for ref in('SW1','SW2'):
        p,c,r,k,a=o.parts[ref]; b=rects(p,c,r,k,a)[0]; X_,Y_=(b[0]+b[2])/2,(b[1]+b[3])/2; tm=min(tm,min(math.dist((X_,Y_),q) for q in hvp))
    if tm<8: err.append(f'指で触るスイッチが高圧に近い {tm:.1f}穴')
    # 4. 部品の胴体の重なり
    R=[]
    for ref,(p,c,r,k,a) in o.parts.items():
        for b in rects(p,c,r,k,a): R.append((ref,b,p.get('low',0) and not a))
    for i in range(len(R)):
        for j in range(i):
            if R[i][0]==R[j][0]: continue
            a,b=R[i][1],R[j][1]; w=min(a[2],b[2])-max(a[0],b[0]); h=min(a[3],b[3])-max(a[1],b[1])
            if w>.02 and h>.02: err.append(f'胴体の重なり {R[i][0]} {R[j][0]} {w*2.54:.1f}x{h*2.54:.1f}mm')
    # Pro Microの下は背の低い物だけ
    for ref,b,low in R:
        if ref!='PM' and not low and min(b[2],34.5)-max(b[0],29.5)>0 and min(b[3],27)-max(b[1],14.5)>.05: err.append('Pro Microの下に背の高い物 '+ref)
    nj=sum(e[0]=='j' for es in o.E.values() for e in es)
    if verbose: print('pins',len(o.pins),'nets',len(want),'jumpers',nj,'高圧の最小間隔 %.2f穴=%.2fmm'%(mind,mind*2.54),'被覆線と高圧 %.2f穴'%mj,'スイッチと高圧 %.1f穴=%.0fmm'%(tm,tm*2.54)); print('\n'.join(err) or 'エラーなし')
    return err
if __name__=='__main__':
    o=build(load(sys.argv[1])); check(o)
