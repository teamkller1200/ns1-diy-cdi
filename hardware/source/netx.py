# 回路図(描いた線の座標)から、つながりを機械で取り出す
import re,sys,json
src=open('draw.py').read().split('\nimport io\n')[0]
g={}; exec(compile(src,'draw','exec'),g)
from collections import defaultdict
T=.03
nets=defaultdict(set); par={}
def fd(a):
    par.setdefault(a,a)
    while par[a]!=a: a=par[a]
    return a
un=lambda a,b: par.__setitem__(fd(a),fd(b))
def lab(el):
    o=[]
    for l in getattr(el,'_userlabels',[]): o.append(l.label if isinstance(l.label,str) else ' '.join(l.label))
    return ' '.join(o).replace('\n',' ')
allp=[]
for fi,(title,d) in enumerate(g['figs']):
    pts=[];segs=[];dots=[];out=[]
    for el in d.elements:
        k=type(el).__name__; A={a:(v[0],v[1]) for a,v in el.absanchors.items()}; L=lab(el)
        out.append((k,A,L,el))
    P=[]
    def nid(p):
        for i,q in enumerate(P):
            if abs(q[0]-p[0])<T and abs(q[1]-p[1])<T: return (fi,i)
        P.append(p); return (fi,len(P)-1)
    lines=[]
    for k,A,L,el in out:
        if k in('Line','Wire','Arrow'):
            path=[]
            for s in el.segments:
                if hasattr(s,'path'):
                    path=[el.transform.transform(p) for p in s.path]
                    path=[(p[0],p[1]) for p in path if p[0]==p[0]]
                    for a,b in zip(path,path[1:]): un(nid(a),nid(b)); lines.append((a,b))
        elif k=='Dot': dots.append(A['center'] if 'center' in A else A['start'])
        elif k=='Ground': un(nid(A['start']),'GND')
        elif k=='Tag': un(nid(A['start']),'NET:'+L)
        elif k in('Label','ElementImage'): pass
        else: allp.append((fi,k,L,{a:nid(p) for a,p in A.items() if a not in('center','istart','iend','label','xy','drop')}))
    def on(p,a,b):
        (x1,y1),(x2,y2)=a,b; dx,dy=x2-x1,y2-y1; n=dx*dx+dy*dy
        if n<1e-9: return False
        t=((p[0]-x1)*dx+(p[1]-y1)*dy)/n
        return -1e-3<t<1.001 and abs((p[0]-x1)*dy-(p[1]-y1)*dx)/n**.5<T
    for p in dots:
        for a,b in lines:
            if on(p,a,b): un(nid(p),nid(a))
    # 部品の足が線の途中に乗っている所(点が打ってあるのと同じ)を報告
if __name__=='__main__':
    for p in allp: print(p[0]+1,p[1],p[2],{a:fd(v) for a,v in p[3].items()})
