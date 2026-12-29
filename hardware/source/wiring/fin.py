"""配置+被覆線の通り道を合わせた最終のo"""
import sys; from lanes import *
def final(f,seed=5,xj=40):
    o=load2(f); R,s=route(o,XJ=xj,seed=seed,passes=16)
    for n in list(o.E): o.E[n]=[e for e in o.E[n] if e[0]=='b']
    for n,p in R:
        a,b=[(int(q[0]),int(q[1])) for q in(p[0],p[-1])]; assert a==p[0] and b==p[-1]; o.E[n].append(('j',a,b,[tuple(q) for q in p]))
    o.lanes=R; return o,s
