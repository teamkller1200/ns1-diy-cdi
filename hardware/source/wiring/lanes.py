"""被覆線の道を決める: 穴と穴の間(半穴ずれた通り道)だけを縦横に通す。
決まり: 他の足や裸線の真上に重ねない(直角にまたぐだけ)、被覆線どうしは重ねず交差を一番減らす、高圧の足と線から2穴以上離す。
両端は、同じ線(ネット)のまとまりの中で一番よい穴を選び直す(星形のGNDのC1側だけは固定)"""
import heapq,math,sys
from collections import defaultdict
from load2 import *
D4=((1,0),(0,1),(-1,0),(0,-1))
def comps(o):
    "ネットごとに、裸線でつながった穴のまとまり"
    out={}
    pins=defaultdict(set)
    for r,n,x,y,net in o.pins: pins[net].add((x,y))
    for net in set(pins)|set(o.E):
        cells=set(pins.get(net,())); par={c:c for c in cells}
        def fd(a):
            par.setdefault(a,a)
            while par[a]!=a: a=par[a]
            return a
        for e in o.E.get(net,[]):
            if e[0]=='b': par[fd(e[1])]=fd(e[2])
        g=defaultdict(set)
        for c in list(par): g[fd(c)].add(c)
        out[net]=[s for s in g.values()]
    return out,pins
def jl(o): return [(n,e) for n,es in o.E.items() for e in es if e[0]!='b']
def route(o,XJ=14,XB=.7,BD=1.6,passes=14,seed=0,free=True,PA=.18):
    import random; rnd=random.Random(seed)
    C,pins=comps(o); allpin={c for s in pins.values() for c in s}
    star=next((x,y) for r,n,x,y,_ in o.pins if r=='C1' and n=='−')
    hv=set()
    for net,gs in C.items():
        if net in HVN:
            for g in gs: hv|=g
    bad=set()
    for i in range(1,2*W+2):
        for j in range(1,2*H+2):
            if any((i/2-x)**2+(j/2-y)**2<1.95**2 for x,y in hv): bad.add((i,j))
            if (i<4 and (j<4 or j>2*H-2)) or (i>2*W-2 and (j<4 or j>2*H-2)): bad.add((i,j))
    bpar=[set(),set()]; bseg=set() # 裸線が通る半穴の点(穴の間)と向き
    for n,es in o.E.items():
        for e in es:
            if e[0]=='b':
                (a,b),(c,d)=e[1],e[2]; bseg.add((a+c,b+d)); z=0 if b==d else 1; bpar[z]|={(a+c,b+d),(2*a,2*b),(2*c,2*d)}
    adjh=set()
    occ=set(allpin)|{c for gs in C.values() for g in gs for c in g}
    J=[]
    for n,e in jl(o):
        a,b=e[1][0] if isinstance(e[1][0],tuple) else e[1],e[2] if isinstance(e[2][0],int) else e[2][0]
        J.append([n,a,b])
    # ネットごとの、まとまりの間の線を順に
    W_=[]
    for n,a,b in J:
        fa=[g for g in C.get(n,[]) if a in g]; fb=[g for g in C.get(n,[]) if b in g]
        S=fa[0] if fa else {a}; T=fb[0] if fb else {b}
        if a==star: S={a}
        if b==star: T={b}
        if not free: S,T={a},{b}
        W_.append([n,S,T])
    paths=[None]*len(W_); use=defaultdict(int); ed=defaultdict(int)
    def mark(p,k):
        for q in p: use[q]+=k
        for q,r in zip(p,p[1:]): ed[frozenset((q,r))]+=k
    ends=defaultdict(int)
    def cost(p):
        L=len(p)-1; b=sum((p[i+1][0]-p[i][0],p[i+1][1]-p[i][1])!=(p[i][0]-p[i-1][0],p[i][1]-p[i-1][1]) for i in range(1,len(p)-1)); return L*.5+b*BD
    def find(k):
        n,S,T=W_[k]; dist={}; pv={}; h=[]
        pen=lambda c:(0 if c in allpin else 2.5)+3*ends[c]
        for c in S:
            s=(2*c[0],2*c[1],-1); dist[s]=pen(c); heapq.heappush(h,(pen(c),s))
        TT={(2*x,2*y) for x,y in T}; SS={(2*x,2*y) for x,y in S}
        while h:
            d,s=heapq.heappop(h)
            if d>dist[s]: continue
            x,y,q=s
            if q==9:
                p=[(x,y)]; t=pv[s]
                while t is not None: 
                    if (t[0],t[1])!=p[-1]: p.append((t[0],t[1]))
                    t=pv.get(t)
                return p[::-1]
            if (x,y) in TT and q>=0:
                t=(x,y,9); v=d+pen((x//2,y//2))
                if v<dist.get(t,1e9): dist[t]=v; pv[t]=s; heapq.heappush(h,(v,t))
                continue
            for z,(dx,dy) in enumerate(D4):
                if q>=0 and (z+2)%4==q: continue
                u,v_=x+dx,y+dy
                if not(1<=u<=2*W+1 and 1<=v_<=2*H+1) or (u,v_) in bad: continue
                w=.5+(BD if q>=0 and z!=q else 0)
                if u%2==0 and v_%2==0 and (u,v_) not in TT:
                    if (u//2,v_//2) in occ: continue
                    w+=.9
                if use[(u,v_)]: w+=XJ
                if ed[frozenset(((x,y),(u,v_)))]: w+=60
                w+=PA*(((u-dy,v_-dx) in bpar[z%2])+((u+dy,v_+dx) in bpar[z%2]))
                if (u,v_) in bseg: w+=XB+(40 if (z%2==0)==(u%2==1) and u%2+v_%2==1 else 0)
                t=(u,v_,z)
                if d+w<dist.get(t,1e9)-1e-9: dist[t]=d+w; pv[t]=s; heapq.heappush(h,(d+w,t))
        return None
    best=None
    def score():
        s=0; cr=defaultdict(int); 
        for p in paths:
            if p is None: s+=500; continue
            s+=cost(p)
            for q in p[1:-1]: cr[q]+=1; s+=XB*(q in bseg)
        x=0; 
        # 交差: 同じ点を通る回数(重なりは1回と数える)
        X=sum(v-1 for v in cr.values() if v>1)
        ov=sum(1 for v in ed.values() if v>1)
        return s+X*XJ+ov*60,X,ov
    for it in range(passes):
        od=list(range(len(W_)))
        if it==0: od.sort(key=lambda k:-min(abs(a[0]-b[0])+abs(a[1]-b[1]) for a in W_[k][1] for b in W_[k][2]))
        else: rnd.shuffle(od)
        for k in od:
            if paths[k]: mark(paths[k],-1); ends[(paths[k][0][0]//2,paths[k][0][1]//2)]-=1; ends[(paths[k][-1][0]//2,paths[k][-1][1]//2)]-=1
            paths[k]=find(k)
            if paths[k]: mark(paths[k],1); ends[(paths[k][0][0]//2,paths[k][0][1]//2)]+=1; ends[(paths[k][-1][0]//2,paths[k][-1][1]//2)]+=1
        s=score()
        if best is None or s[0]<best[0][0]-1e-6: best=(s,[list(p) if p else None for p in paths])
    s,ps=best; out=[]
    for (n,S,T),p in zip(W_,ps):
        if p is None: out.append((n,None)); continue
        q=[p[0]]+[p[i] for i in range(1,len(p)-1) if (p[i+1][0]-p[i][0],p[i+1][1]-p[i][1])!=(p[i][0]-p[i-1][0],p[i][1]-p[i-1][1])]+[p[-1]]
        out.append((n,[(a/2,b/2) for a,b in q]))
    X=s[1]; ln=sum(abs(a[0]-b[0])+abs(a[1]-b[1]) for n,p in out if p for a,b in zip(p,p[1:]))*2.54
    ob=sum(1 for p in ps if p for q in p[1:-1] if q in bseg); bd=sum(len(p)-2 for n,p in out if p)
    return out,dict(交差=X,重なり=s[2],長さ=round(ln),曲がり=bd,裸線またぎ=ob,通れない=sum(p is None for p in ps),評価=round(s[0]))
if __name__=='__main__':
    import time
    for f in sys.argv[1:]:
        o=load2(f); t=time.time(); r,s=route(o); print(f,s,round(time.time()-t,1))
