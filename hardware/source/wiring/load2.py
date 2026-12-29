"""pr.cppの結果(out_*.txt)を、照合と作図に使う形(layout.pyのo)に直す"""
import sys,math; sys.path.insert(0,__import__('os').path.dirname(__import__('os').path.abspath(__file__)))
from collections import defaultdict
import layout; from layout import *
import prob; from prob import P,DV,DIVS
GN=('GNDS','GNDU','GNDL')
def load2(fn):
    o=L(); o.parts={}; o.pins=[]; o.E=defaultdict(list); J=[]
    for l in open(fn):
        t=l.split()
        if t[0]=='P':
            r,x,y,k,a=t[1],*map(int,t[2:6])
            if r=='DIV':
                for i,(u,v) in enumerate(DV[a]):
                    for q,yy in((u,9),(v,4)): dx,dy=rotp(i,yy,k); o.parts[q]=(P[q],x+dx,y+dy,(k+3)%4,False)
            else: o.parts[r]=(P[r],x,y,k,a==1)
        elif t[0]=='E': o.E[t[1]].append(('b',(int(t[2]),int(t[3])),(int(t[4]),int(t[5]))))
        elif t[0]=='J': J.append((t[1],(int(t[2]),int(t[3])),(int(t[4]),int(t[5]))))
    refresh(o)
    o.star=[(x,y) for ref,nm,x,y,n in o.pins if ref=='C1' and nm=='−'][0]
    hv={(x,y) for _,_,x,y,n in o.pins if n in HVN}
    for n,es in o.E.items():
        if n in HVN: hv|={c for e in es for c in e[1:3]}
    o.hv=hv
    for n,a,b in J: o.E[n].append(('j',a,b,jpath(o,n,a,b)))
    for r in('J7','J8','R43','R44','R45'): STAGE[r]=5
    o.has=set(o.parts)
    return o
def jpath(o,n,a,b):
    "両端の間を、高圧から穴2つ以上離して通す最短の折れ線"
    import heapq
    if n in HVN: return [a,b]
    hv=o.hv
    def los(p,q,lim=3.95):
        k=int(8*max(abs(p[0]-q[0]),abs(p[1]-q[1]),1))
        return all((p[0]+(q[0]-p[0])*i/k-u)**2+(p[1]+(q[1]-p[1])*i/k-v)**2>=lim for i in range(k+1) for u,v in hv)
    if los(a,b): return [a,b]
    ban=lambda c:not(1<=c[0]<=W and 1<=c[1]<=H) or any((c[0]-u)**2+(c[1]-v)**2<4 for u,v in hv)
    d={a:0};pv={};h=[(0,a)]
    while h:
        z,c=heapq.heappop(h)
        if c==b: break
        if z>d[c]: continue
        for dx in(-1,0,1):
            for dy in(-1,0,1):
                q=(c[0]+dx,c[1]+dy)
                if q==c or ban(q): continue
                w=z+math.hypot(dx,dy)
                if w<d.get(q,1e9)-1e-9: d[q]=w;pv[q]=c;heapq.heappush(h,(w,q))
    if b not in d: return [a,b]
    Q=[b]
    while Q[-1] in pv: Q.append(pv[Q[-1]])
    Q=Q[::-1]; out=[Q[0]]; i=0
    while i<len(Q)-1:
        j=len(Q)-1
        while j>i+1 and not los(Q[i],Q[j]): j-=1
        out.append(Q[j]); i=j
    return out
def stats(o):
    from render import polylines, stages
    layout_S,left=stages(o); B=[];J=[]
    for s in layout_S:
        for n,k,K,_ in polylines(layout_S[s]): (B if k=='b' else J).append((s,n,K))
    Ln=lambda K:sum(math.dist(a,b) for a,b in zip(K,K[1:]))*2.54
    bd=lambda K:sum((b[0]-a[0])*(c[1]-b[1])-(b[1]-a[1])*(c[0]-b[0])!=0 for a,b,c in zip(K,K[1:],K[2:]))
    def cross(p,q,r,s):
        f=lambda a,b,c:(b[0]-a[0])*(c[1]-a[1])-(b[1]-a[1])*(c[0]-a[0])
        return f(p,q,r)*f(p,q,s)<-1e-9 and f(r,s,p)*f(r,s,q)<-1e-9
    seg_=lambda K:list(zip(K,K[1:]))
    xj=sum(any(cross(*u,*v) for u in seg_(a[2]) for v in seg_(b[2])) for i,a in enumerate(J) for b in J[:i])
    xb=sum(any(cross(*u,*v) for u in seg_(a[2]) for v in seg_(b[2])) for a in J for b in B)
    return dict(裸線=len(B),被覆線=len(J),合計=len(B)+len(J),裸線長=round(sum(Ln(K) for *_,K in B)),被覆線長=round(sum(Ln(K) for *_,K in J)),裸線の曲がり=sum(bd(K) for *_,K in B),被覆線の曲がり=sum(bd(K) for *_,K in J),被覆線どうしの交差=xj,被覆線が裸線をまたぐ=xb,立てた抵抗=sum(p['kind']=='R' and a for p,_,_,_,a in o.parts.values()),最長被覆線=round(max([Ln(K) for *_,K in J] or [0])),残り=len(left))
if __name__=='__main__':
    for f in sys.argv[1:]:
        o=load2(f); check(o); print(stats(o))
