import sys
from parts_geo import *
def seg(p,q):
    (a,b),(c,d)=p,q; o=[]
    if a==c:
        for y in range(min(b,d),max(b,d)+1): o.append((a,y))
    else:
        for x in range(min(a,c),max(a,c)+1): o.append((x,b))
    return o
def cells(wl): return {c for s in wl for i in range(len(s)-1) for c in seg(s[i],s[i+1])}
def pinpos(p,c,r,rot,alt=False):
    q=p['alt'] if alt else p
    return [(a,c+rotp(x,y,rot)[0],r+rotp(x,y,rot)[1],n) for a,x,y,n in q['pins']]
def rects(p,c,r,rot,alt=False):
    bs=p.get('bodies') or [p['body']]
    if alt: bs=[p['alt']['body']]
    o=[]
    for x0,y0,x1,y1 in bs:
        a=rotp(x0,y0,rot); b=rotp(x1,y1,rot); o.append((c+min(a[0],b[0]),r+min(a[1],b[1]),c+max(a[0],b[0]),r+max(a[1],b[1])))
    return o
if __name__=='__main__':
    nets=[];idx={}
    def ni(n):
        if n not in idx: idx[n]=len(nets); nets.append(n)
        return idx[n]
    for p in F+M:
        for _,_,_,n in p['pins']: ni(n)
    wt={'SW':3,'G':3,'FB':3,'FBV':2,'CT':2.5,'SG':2.5,'ES':2,'VP':1.3,'GNDP':1.2,'GNDU':1.2,'GNDL':.35,'GNDS':1.5,'P5':.8,'VCC':.8,'VCAP':.8,'TP2':.5,'LEDA':.8,'BATT':2}
    out=[]
    hv=set(); fixw={}
    for n,wl in HVW.items():
        for c in cells(wl): fixw[c]=ni(n); hv|={c} if n in HVN else set()
    fp=[]
    for p in F:
        c,r,k=p['fix']
        for a,x,y,n in pinpos(p,c,r,k):
            fp.append((x,y,ni(n)))
            if n in HVN: hv.add((x,y))
    out.append(f'{len(nets)}'); out.append(' '.join(str(0 if n.startswith('nc_') else wt.get(n,1)) for n in nets))
    # ban map: 0 ok,1 LV禁止
    ban=[[int((c,r) in MISSING or any((c-x)**2+(r-y)**2<4 for x,y in hv)) for c in range(1,W+1)] for r in range(1,H+1)]
    for r in ban: out.append(' '.join(map(str,r)))
    out.append(str(len(fp))); out+= [f'{x} {y} {n}' for x,y,n in fp]
    out.append(str(len(fixw))); out+= [f'{x} {y} {n}' for (x,y),n in fixw.items()]
    fr=[r+(1 if p['ref']!='PM' else 2,) for p in F for r in rects(p,*p['fix'])]
    # コイル・C9など背の高い物の下も使わない。Pro Microの内側は背の低い物だけ
    fr.append((29.5,14.5,34.5,27.5,3))
    out.append(str(len(fr))); out+=[' '.join(map(str,x)) for x in fr]
    out.append(str(len(M)))
    for p in M:
        vs=[(p['pins'],p['body'])]+([(p['alt']['pins'],p['alt']['body'])] if 'alt' in p else [])
        out.append(f"{p['ref']} {len(vs)} {p.get('low',0)} { {'TERM':1}.get(p['kind'],0) }")
        for pins,b in vs:
            out.append(f"{len(pins)} "+' '.join(map(str,b))); out+=[f'{x} {y} {ni(n)}' for _,x,y,n in pins]
    PR=[('C1.+','R1.1',3),('C1.−','Q1.S',3),('R1.2','L1.a',1.5),('C5.1','U1.6',2),('C5.2','U1.4',1),('C8.1','U1.5',3),('C8.2','U1.4',2),('R5.1','U1.5',2),('C6a.1','U1.3',1.5),('C6b.1','U1.3',1.5),('C6a.2','U1.4',1),
     ('C10.1','SCR1.G',1.5),('R8.1','SCR1.G',1),('C10.2','SCR1.K',1),('D4.K','Q1.G',1.5),('Q2.E','Q1.G',2),('Q2.C','Q1.S',1.5),('C16.1','PM.VCC',1.5),('C4.1','U2.OUT',2),('C3.+','U2.OUT',1),('C2.+','U2.IN',1),('C11.1','PM.A0',1.5),('C12.1','PM.A1',1),('D5.K','U1.5',1),('C13.1','Q4.B',1),('C14.1','Q5.B',1),('C17a.1','D11.A',.7),('R6.2','PM.10',.3)]
    fx={p['ref']:{a:(x,y) for a,x,y,_ in pinpos(p,*p['fix'])} for p in F}; mi={p['ref']:(i,{a:j for j,(a,*_) in enumerate(p['pins'])}) for i,p in enumerate(M)}
    out.append(str(len(PR)))
    for a,b,w in PR:
        t=''
        for q in(a,b):
            r,p=q.split('.')
            t+=('-1 %d %d '%fx[r][p]) if r in fx else '%d %d 0 '%(mi[r][0],mi[r][1][p])
        out.append(t+str(w))
    top=sorted({(x,y) for p in F for a,x,y,n in pinpos(p,*p['fix']) if n in HVN}); out.append(str(len(top))); out+=[f'{x} {y}' for x,y in top]
    open('prob.txt','w').write('\n'.join(out)+'\n'); open('nets.txt','w').write('\n'.join(nets))
