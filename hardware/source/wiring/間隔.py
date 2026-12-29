"印刷するリストから、裸線と足の高圧の間隔、裸線どうしの当たりを測り直す"
import re,math
from fin import final
from parts_geo import HVN
o,_=final('final2.txt'); t=open('sheet.html').read()
W_=re.findall(r'<tr><td class=n style="color:[^"]*">(\d+)</td><td>([^<]*)</td><td>[^<]*</td>(<td)?',t)
own={(x,y):n for r,a,x,y,n in o.pins}; par={}; pts={}
def f(a):
    par.setdefault(a,a)
    while par[a]!=a:a=par[a]
    return a
for i,s,ins in W_:
    c=[tuple(map(int,q.split('-'))) for q in s.split(' → ')]
    for a,b in zip(c,c[1:]):
        if ins: par[f(a)]=f(b); continue
        m=max(abs(a[0]-b[0]),abs(a[1]-b[1]))
        for k in range(m+1): q=(a[0]+(b[0]-a[0])*k//m,a[1]+(b[1]-a[1])*k//m); par[f(q)]=f(a); pts[q]=1
for q in own: pts[q]=1; f(q)
hv={f((x,y)) for r,a,x,y,n in o.pins if n in HVN}; H=[q for q in pts if f(q) in hv]; L=[q for q in pts if f(q) not in hv]
print('高圧の穴',len(H),'ほかの穴',len(L),'一番近い所',min((round(math.dist(a,b)*2.54,2),a,b) for a in H for b in L))
