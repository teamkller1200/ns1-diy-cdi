import re
"""配線図の描き方 v1.3: 文字と札を、穴・線・他の文字に重ならない所へ自動で置く。部品の位置と線は render/layout のまま"""
import math, numpy as np
from PIL import Image, ImageDraw
from render import *
from layout import hvcells
FILL.update({'T92':'#c9cdd3','T220':'#c9cdd3','FET':'#c9cdd3','SCR':'#c9cdd3','DIP':'#c9cdd3','SOCK':'#d3dcd7','EL':'#b4c1e2','SS':'#cfcfcf','TACT':'#cfcfcf','TERM':'#a9d8b0','VR':'#a9c8ee','LED':'#f5a9a9','R':'#f0e2c6','C':'#f7cf97','L':'#efd3bb','FILM':'#ecd28e','R3W':'#c2e2c2'})
PX=10; OX,OY=6,6; GW,GH=int((95+2*OX)*PX),int((72+2*OY)*PX)
FULL=(1,W,1,H); ZC=(23,36)
tw=lambda t,sz:sum(.52 if ch.isascii() else 1. for ch in t)*sz
class Lab:
    """重なりを避ける文字置き場。costは1mm²あたり"""
    def __init__(s,reg,m):
        s.reg=reg; s.m=m; s.g=np.zeros((GH,GW),np.float32); s.used=np.zeros((GH,GW),bool); s.out=''; s.lead=''; s.stat=[]
        c0,c1,r0,r1=reg; xs=sorted((s.fx(X(c0)),s.fx(X(c1)))); s.x0,s.x1=xs[0]-1.6,xs[1]+1.6; s.y0,s.y1=Y(r1)-1.6,Y(r0)+1.6
        if c0==1 and c1==W: s.x0,s.x1=.2,94.8
        if r0==1 and r1==H: s.y0,s.y1=.2,71.8
    def fx(s,x): return 95-x if s.m else x
    def _mask(s,f):
        im=Image.new('L',(GW,GH),0); f(ImageDraw.Draw(im)); return np.asarray(im)>0
    def P(s,x,y): return ((x+OX)*PX,(y+OY)*PX)
    def disc(s,x,y,r,w):
        a,b=s.P(x,y); s.g[s._mask(lambda d:d.ellipse((a-r*PX,b-r*PX,a+r*PX,b+r*PX),fill=1))]+=w
    def lmask(s,pts,wd): return s._mask(lambda d:d.line([s.P(*p) for p in pts],fill=1,width=max(1,int(wd*PX)),joint='curve'))
    def line(s,pts,wd,w): s.g[s.lmask(pts,wd)]+=w
    def rect(s,b,w):
        a=s.P(b[0],b[1]); c=s.P(b[2],b[3]); s.g[s._mask(lambda d:d.rectangle((*a,*c),fill=1))]+=w
    def block(s,x,y,w,h):
        a=s.P(x-w/2,y-h/2); c=s.P(x+w/2,y+h/2); s.used[int(a[1]):int(c[1])+1,int(a[0]):int(c[0])+1]=True
    def find(s,w,h,anchor,free=None,rmax=9,dist=.6,home=None,own=None,off=0):
        """anchor: 点の並び。free: その中なら距離0の四角。own: 自分の線(重なっても安い)"""
        g=s.g.copy()
        if own is not None: g[own]=np.minimum(g[own],3)
        if off and free is not None:
            a_=s.P(free[0],free[1]); c_=s.P(free[2],free[3]); q=g[max(0,int(a_[1])):int(c_[1])+1,max(0,int(a_[0])):int(c_[0])+1]; q-=np.minimum(q,off)
        g=g/PX/PX; I=np.zeros((GH+1,GW+1),np.float64); I[1:,1:]=(g+s.used*50/PX/PX).cumsum(0).cumsum(1)
        A=np.array(anchor,float); cx,cy=A.mean(0) if home is None else home
        x0,x1=max(s.x0+w/2,A[:,0].min()-rmax),min(s.x1-w/2,A[:,0].max()+rmax); y0,y1=max(s.y0+h/2,A[:,1].min()-rmax),min(s.y1-h/2,A[:,1].max()+rmax)
        xs=np.arange(x0,x1+.01,.2); ys=np.arange(y0,y1+.01,.2)
        if len(xs)==0 or len(ys)==0: return None
        xx,yy=np.meshgrid(xs,ys); a=((xx-w/2+OX)*PX).astype(int); b=((yy-h/2+OY)*PX).astype(int); c=((xx+w/2+OX)*PX).astype(int); d=((yy+h/2+OY)*PX).astype(int)
        k=I[d,c]-I[b,c]-I[d,a]+I[b,a]
        D=np.full(xx.shape,1e9)
        for px,py in A: D=np.minimum(D,np.hypot(np.maximum(abs(xx-px)-w/2,0),np.maximum(abs(yy-py)-h/2,0)))
        if free is not None:
            f=np.hypot(np.maximum(np.maximum(free[0]-(xx-w/2),(xx+w/2)-free[2]),0),np.maximum(np.maximum(free[1]-(yy-h/2),(yy+h/2)-free[3]),0)); D=np.where(f<=0,0,D+.4)
        k=k+D*dist+np.hypot(xx-cx,yy-cy)*.03
        o=np.argsort(k,axis=None)[:60]; best=None; bg=s.g+s.used*25
        for q in o[::2]:
            i,j=np.unravel_index(q,k.shape); x,y=xx[i,j],yy[i,j]; dd=D[i,j]; z=k[i,j]
            p=min(A,key=lambda p:math.hypot(max(abs(x-p[0])-w/2,0),max(abs(y-p[1])-h/2,0)))
            if dd>.35:
                n=max(2,int(dd*8)); ex=min(max(p[0],x-w/2),x+w/2); ey=min(max(p[1],y-h/2),y+h/2)
                z+=sum(min(bg[int((ey+(p[1]-ey)*t/n+OY)*PX),int((ex+(p[0]-ex)*t/n+OX)*PX)],20) for t in range(n))/n*dd*.12
            if best is None or z<best[0]: best=(z,x,y,dd,p)
        return best
    def cover(s,x,y,w,h):
        a=s.P(x-w/2,y-h/2); c=s.P(x+w/2,y+h/2); return float(s.g[int(a[1]):int(c[1]),int(a[0]):int(c[0])].sum()/PX/PX+s.used[int(a[1]):int(c[1]),int(a[0]):int(c[0])].sum()*50/PX/PX)
    def text(s,t,sz,anchor,fill,free=None,lead=True,rmax=9,dist=.6,vert=False,home=None,leadcol=None,halo=True,off=0):
        w,h=tw(t,sz)+.15,sz*.98
        cand=[(w,h,0)]+([(h,w,-90)] if vert else [])
        bs=[(f,q) for q in cand for f in [s.find(q[0],q[1],anchor,free,rmax,dist,home,None,off)] if f]
        if not bs: s.stat.append((t,99)); return
        (z,x,y,dd,p),(w,h,rot)=min(bs,key=lambda b:b[0][0]+(0 if b[1][2]==0 else .15))
        s.stat.append((t,round(s.cover(x,y,w,h),1)))
        if lead and dd>.7:
            ex=min(max(p[0],x-w/2),x+w/2); ey=min(max(p[1],y-h/2),y+h/2)
            s.lead+=f'<line x1="{ex:.2f}" y1="{ey:.2f}" x2="{p[0]:.2f}" y2="{p[1]:.2f}" stroke="{leadcol or fill}" stroke-width=".13"/>'; s.g[s.lmask([(ex,ey),p],.2)]+=6
        s.block(x,y,w,h); s.out+=T(x,y,t,sz,fill,w='bold',halo=halo,rot=rot)
    def tag(s,i,pts,co,sz,own):
        t=str(i); w,h=tw(t,sz)+sz*.45,sz*1.3
        L=[];
        for a,b in zip(pts,pts[1:]):
            n=max(1,int(math.dist(a,b)/.6)); L+=[(a[0]+(b[0]-a[0])*q/n,a[1]+(b[1]-a[1])*q/n) for q in range(n)]
        L.append(pts[-1]); mid=L[len(L)//2]; L=[p for p in L if s.x0<=p[0]<=s.x1 and s.y0<=p[1]<=s.y1] or L
        if len(L)>4: L=L[1:-1]
        elif len(L)>2: L=[L[len(L)//2]]
        z,x,y,dd,p=s.find(w,h,L,None,7,1.0,mid,own); s.stat.append((t,round(s.cover(x,y,w,h),1)))
        if dd>.05:
            ex=min(max(p[0],x-w/2),x+w/2); ey=min(max(p[1],y-h/2),y+h/2)
            s.lead+=f'<line x1="{ex:.2f}" y1="{ey:.2f}" x2="{p[0]:.2f}" y2="{p[1]:.2f}" stroke="{co}" stroke-width=".2"/><circle cx="{p[0]:.2f}" cy="{p[1]:.2f}" r=".22" fill="{co}"/>'; s.g[s.lmask([(ex,ey),p],.25)]+=8
        s.block(x,y,w+.2,h+.2)
        s.out+=f'<rect x="{x-w/2:.2f}" y="{y-h/2:.2f}" width="{w:.2f}" height="{h:.2f}" rx="{sz*.3:.2f}" fill="#fff" stroke="{co}" stroke-width=".18"/>'+T(x,y,t,sz,co,w='bold')
def frame(inner,reg,m,wmm,hmax=None,ax=1.35):
    """目盛りを付けて切り抜く"""
    c0,c1,r0,r1=reg; fx=(lambda x:95-x) if m else (lambda x:x); full=(c0,c1)==(1,W); fr=(r0,r1)==(1,H)
    xa,xb=sorted((fx(X(c0)),fx(X(c1)))); x0,x1=(0,95) if full else (xa-1.7,xb+1.7); y0,y1=(0,72) if fr else (Y(r1)-1.7,Y(r0)+1.7)
    if c1==W and not full: x0,x1=(0,xb+1.7) if m else (xa-1.7,95)
    if r1==H: y0=0
    if r0==1: y1=72
    g=2.6; s=''
    for c in range(c0,c1+1):
        b=c%5==0 or c==1
        for yy in(y0-1.3,y1+1.3): s+=T(fx(X(c)),yy,c,ax*(1.12 if b else .9),'#111' if b else '#777',w='bold' if b else 'normal')
    for r in range(r0,r1+1):
        b=r%5==0 or r==1
        for xx in(x0-1.5,x1+1.5): s+=T(xx,Y(r),r,ax*(1.12 if b else .9),'#111' if b else '#777',w='bold' if b else 'normal')
    vb=(x0-g-.4,y0-g,x1-x0+2*g+.8,y1-y0+2*g); hh=wmm*vb[3]/vb[2]
    if hmax and hh>hmax: wmm*=hmax/hh; hh=hmax
    cid=f'c{abs(hash((reg,m,wmm,len(inner))))}'
    return f'<svg xmlns="http://www.w3.org/2000/svg" viewBox="{vb[0]:.2f} {vb[1]:.2f} {vb[2]:.2f} {vb[3]:.2f}" width="{wmm:.1f}mm" height="{hh:.1f}mm" font-family="IPAGothic"><defs><clipPath id="{cid}"><rect x="{x0:.2f}" y="{y0:.2f}" width="{x1-x0:.2f}" height="{y1-y0:.2f}"/></clipPath></defs><g clip-path="url(#{cid})">{inner}</g>{s}</svg>'
def board(m):
    fx=(lambda x:95-x) if m else (lambda x:x); s='<rect x="0" y="0" width="95" height="72" rx="1" fill="#faf6ea" stroke="#777" stroke-width=".25"/>'
    for a in(3,92):
        for b in(3,69): s+=f'<circle cx="{a}" cy="{b}" r="1.6" fill="#fff" stroke="#777" stroke-width=".2"/>'
    for r in range(1,H+1):
        for c in range(1,W+1):
            if (c,r) in MISSING: continue
            s+=f'<circle cx="{fx(X(c)):.2f}" cy="{Y(r):.2f}" r="{.8 if m else .5}" fill="{"#f1e6c8" if m else "#fff"}" stroke="#e3d8b8" stroke-width=".1"/>'
            if m: s+=f'<circle cx="{fx(X(c)):.2f}" cy="{Y(r):.2f}" r=".32" fill="#fff"/>'
    return s
# ---------- 被覆線の通り道(図の上だけ。両端の穴は変えない)
def jpaths(o,groups):
    """groups: 同じ図に描く線のまとまり[(番号,K)]。穴の足と他の線をよけて曲げる。高圧から穴2つ以上は必ず守る"""
    hv=np.array([(X(c),Y(r)) for c,r in hvcells(o)]); L=Lab(FULL,False)
    for _,_,x,y,n in o.pins: L.disc(X(x),Y(y),1.0,16)
    t=np.linspace(0,1,49)[:,None]
    def curve(a,b,k1,k2):
        a,b=np.array(a),np.array(b); d=b-a; nn=np.array([-d[1],d[0]])/np.hypot(*d); p=a+d*.3+nn*k1; q=a+d*.7+nn*k2
        return (1-t)**3*a+3*t*(1-t)**2*p+3*t*t*(1-t)*q+t**3*b
    def dense(P,st=.35):
        out=[]
        for a,b in zip(P,P[1:]):
            m=max(1,int(math.dist(a,b)/st)); out+=[(a[0]+(b[0]-a[0])*i/m,a[1]+(b[1]-a[1])*i/m) for i in range(m)]
        return np.array(out+[tuple(P[-1])])
    ok=lambda D:D[:,0].min()>1 and D[:,0].max()<94 and D[:,1].min()>1 and D[:,1].max()<71 and np.hypot(D[:,0,None]-hv[:,0],D[:,1,None]-hv[:,1]).min()>=5.079
    res={}
    for items in groups:
        ends={i:[(X(c),Y(r)) for c,r in (K[0],K[-1])] for i,K in items}; R={}
        for rnd in range(4):
            for i,K in sorted(items,key=lambda z:math.dist(*ends[z[0]])):
                a,b=ends[i]; l=math.dist(a,b); g=L.g.copy()
                for j,P in R.items():
                    if j!=i: g[L.lmask([tuple(q) for q in P],2.2)]+=16
                for j,(u,v) in ends.items():
                    if j!=i:
                        for q in(u,v): 
                            c=L.P(*q); g[int(c[1])-14:int(c[1])+15,int(c[0])-14:int(c[0])+15]+=30
                def cost(D):
                    e=(np.hypot(D[:,0]-a[0],D[:,1]-a[1])>1.05)&(np.hypot(D[:,0]-b[0],D[:,1]-b[1])>1.05); z=0
                    for ox,oy in((0,0),(.35,0),(-.35,0),(0,.35),(0,-.35)):
                        z+=(g[((D[:,1]+oy+OY)*PX).astype(int),((D[:,0]+ox+OX)*PX).astype(int)]*e).sum()/5*.35*.5
                    return z+.25*np.hypot(*np.diff(D,axis=0).T).sum()
                best=None; V=[0,1.3,2,2.7,3.5,4.5,6,8,10,13]; V=[q*z for q in V for z in((1,-1) if q else (1,)) if q<=max(3,l*.7)]
                for k1 in V:
                    for k2 in V:
                        P=curve(a,b,k1,k2); D=dense(P)
                        if not ok(D): continue
                        z=cost(D)+(abs(k1)+abs(k2))*.05+abs(k1-k2)*.05
                        if best is None or z<best[0]: best=(z,P)
                if best is None: # 高圧をよける遠回り: 元の道を少しずらす
                    B=[(X(c),Y(r)) for c,r in K]
                    for dx in np.arange(-4.4,4.41,.4):
                        for dy in np.arange(-2,2.01,.4):
                            P=[B[0]]+[(u+dx,v+dy) for u,v in B[1:-1]]+[B[-1]]; D=dense(P)
                            if not ok(D): continue
                            z=cost(D)+(abs(dx)+abs(dy))*.1
                            if best is None or z<best[0]: best=(z,P)
                    if best is None: print('元の道のまま',i); best=(0,B)
                R[i]=best[1]
        res.update({i:[tuple(q) for q in P] for i,P in R.items()})
    return res
def draw(o,reg,prev,cur,stage,JP,tags,names,tsz,psz,box=None):
    """裏の図。cur:[(番号,net,k,K)]"""
    m=True; L=Lab(reg,True); s=board(True); used={(x,y) for _,_,_,K,PP in cur for x,y in PP}
    pinat={(x,y):(ref,nm,n) for ref,nm,x,y,n in o.pins}
    act={pinat[c][0] for c in used if c in pinat}
    c0,c1,r0,r1=reg; inr=lambda x,y:c0<=x<=c1 and r0<=y<=r1
    s+='<g opacity=".75">'
    for ref,(p,c,r,k,a) in o.parts.items():
        s+=re.sub(r'(stroke="#b9b2a0" stroke-width=")\.(45|5|9)"',r'\1.22"',body(p,c,r,k,a,True,True)[0])
    s+='</g>'
    for n,k,K,P in prev:
        if k!='b': continue
        pts=[(95-X(c),Y(r)) for c,r in K]; s+='<path d="M'+' L'.join(f'{x:.2f} {y:.2f}' for x,y in pts)+'" fill="none" stroke="#dcd7c9" stroke-width=".5" stroke-linejoin="round" stroke-linecap="round"/>'; L.line(pts,.5,1)
    own={}; geo={}
    for i,n,k,K,PP in cur:
        pts=[(95-x,y) for x,y in JP[i]] if k=='j' else [(95-X(c),Y(r)) for c,r in K]; geo[i]=pts; co=col(n)
        d='M'+' L'.join(f'{x:.2f} {y:.2f}' for x,y in pts)
        if k=='b': s+=f'<path d="{d}" fill="none" stroke="{co}" stroke-width=".62" stroke-linejoin="round" stroke-linecap="round"/>'
        else: s+=f'<path d="{d}" fill="none" stroke="#fff" stroke-width=".95"/><path d="{d}" fill="none" stroke="{co}" stroke-width=".5" stroke-dasharray="1.3 .45"/>'
        L.line(pts,.7,14); own[i]=L.lmask(pts,.8)
    for i,n,k,K,PP in cur: # 部品の足でない端=前の線の途中につなぐ所
        for q in(K[0],K[-1]):
            if q not in pinat: u=(95-X(q[0]),Y(q[1])); s+=f'<rect x="{u[0]-.62:.2f}" y="{u[1]-.62:.2f}" width="1.24" height="1.24" fill="{col(n)}" stroke="#fff" stroke-width=".15"/><rect x="{u[0]-.25:.2f}" y="{u[1]-.25:.2f}" width=".5" height=".5" fill="#fff"/>'; L.disc(*u,.8,60)
    for (x,y),(ref,nm,n) in pinat.items():
        on=(x,y) in used; q=(95-X(x),Y(y)); s+=f'<circle cx="{q[0]:.2f}" cy="{q[1]:.2f}" r="{.5 if on else .34}" fill="{"#fff" if on else "#eee9da"}" stroke="{"#111" if on else "#b5ae9a"}" stroke-width="{.2 if on else .12}"/>'; L.disc(*q,.72 if on else .4,60 if on else 4)
    if box:
        a,b=sorted((95-X(box[0])+1.4,95-X(box[1])-1.4)); s+=f'<rect x="{max(a,.3):.2f}" y=".4" width="{b-max(a,.3):.2f}" height="71.2" rx="1" fill="none" stroke="#c2410c" stroke-width=".3" stroke-dasharray="1.6 .8"/>'
        L.text('この枠の中は次の拡大図へ',1.5,[((max(a,.3)+b)/2,1.6)],'#c2410c',lead=False,rmax=4,dist=.3)
    for nm,x,y,n in [t for t in pinpos(*o.parts['PM'][:4])]:
        if (x,y) in used and names(x,y): L.text(nm,psz,[(95-X(x),Y(y))],'#0b5d3a',rmax=6,dist=1.6,lead=True)
    for i,n,k,K,PP in cur:
        if tags(i,K): L.tag(i,geo[i],col(n),tsz,own[i])
    for ref in sorted(act,key=key2):
        if ref=='PM': continue
        p,c,r,k,a=o.parts[ref]; b,(cx,cy),dark,P,R=body(p,c,r,k,a,True,True); us=[(x,y) for nm,x,y,n in P if (x,y) in used]
        if not any(names(*q) for q in us): continue
        x0,x1=sorted((95-X(R[0][0]),95-X(R[0][2]))); y0,y1=sorted((Y(R[0][1]),Y(R[0][3])))
        if x1<L.x0 or x0>L.x1 or y1<L.y0 or y0>L.y1: continue
        an=[(min(max(95-X(cx),L.x0+.5),L.x1-.5),min(max(Y(cy),L.y0+.5),L.y1-.5))]
        L.text(ref,psz*(1.25 if p['kind'] in('L','FILM','EL') else 1),an,'#5b5345',(x0-.2,y0-.2,x1+.2,y1+.2),rmax=8,dist=.7,vert=False,leadcol='#8a8272')
    return s+L.lead+L.out,L
key2=lambda s:(re.sub(r'\d.*','',s),int(re.sub(r'\D','',s) or 0),s)
def edge(b,ins=.25,st=.5):
    x0,y0,x1,y1=b[0]+ins,b[1]+ins,b[2]-ins,b[3]-ins; nx=max(1,int((x1-x0)/st)); ny=max(1,int((y1-y0)/st))
    return [(x0+(x1-x0)*i/nx,y) for i in range(nx+1) for y in(y0,y1)]+[(x,y0+(y1-y0)*i/ny) for i in range(1,ny) for x in(x0,x1)]
def top(o,reg,zoom,box=None):
    L=Lab(reg,False); s=board(False); dots=''; todo=[]; c0,c1,r0,r1=reg; inz=lambda x:ZC[0]<=x<=ZC[1]
    order=sorted(o.parts.items(),key=lambda t:t[1][0]['kind']=='PM'); rs=1.0 if zoom else 1.3
    def dot(x,y,f='#d9d9d9'): 
        nonlocal dots; dots+=f'<circle cx="{X(x):.2f}" cy="{Y(y):.2f}" r=".42" fill="{f}" stroke="#111" stroke-width=".14"/>'; L.disc(X(x),Y(y),.55,60)
    def strip(nm,x,y,f): # 細長いソケットは、穴のすぐ上に名前
        nonlocal dots; dots+=T(X(x),Y(y)-.98,nm,.92,f,w='bold',halo=True); L.block(X(x),Y(y)-.98,tw(nm,.92),.95)
    for ref,(p,c,r,k,a) in order:
        K=p['kind']
        if K=='PM':
            x0,y0=X(c)-1.27,Y(r)-3.85; w,h=6*2.54+2.54,33.0
            s+=f'<rect x="{x0}" y="{y0:.2f}" width="{w}" height="{h}" rx=".6" fill="#3f7f5f" fill-opacity=".07" stroke="#1f5f45" stroke-width=".3" stroke-dasharray="1.4 .7"/><rect x="{X(c+3)-3.8:.2f}" y="{y0-1.2:.2f}" width="7.6" height="1.9" rx=".4" fill="#ccc" stroke="#555" stroke-width=".2"/>'; s+=T(X(c+3),y0-.25,'USB',1.1,'#111',w='bold'); L.rect((X(c+3)-3.8,y0-1.2,X(c+3)+3.8,y0+.7),40)
            for dx in(0,6): b=(X(c+dx)-1.05,Y(r)-1.3,X(c+dx)+1.05,Y(r)-1.3+11*2.54+2.6); s+=f'<rect x="{b[0]:.2f}" y="{b[1]:.2f}" width="2.1" height="{b[3]-b[1]:.2f}" rx=".2" fill="#cfd8d3" stroke="#40564b" stroke-width=".15"/>'; L.rect(b,10)
            for i,(nm,x,y,n) in enumerate(pinpos(p,c,r,k)):
                dot(x,y)
                if zoom or nm in('TXO','RAW'): strip(nm,x,y,'#0b5d3a' if not n.startswith('nc_') else '#777')
            continue
        b,(cx,cy),dark,P,R=body(p,c,r,k,a); s+=b
        for bb in R: 
            q=(X(bb[0]),Y(bb[3]),X(bb[2]),Y(bb[1])); L.rect(q,9 if K not in('TP',) else 0)
        for nm,x,y,n in P: dot(x,y,'#e00' if K=='EL' and nm=='+' else '#d9d9d9')
        bb=R[0]; own=(X(bb[0]),Y(bb[3]),X(bb[2]),Y(bb[1])); x,y=X(cx),Y(cy); val=p['val'].replace('Ω','')
        full_lab=zoom or not inz(cx)
        if K in('R','D','R3W') and not a: # 本体の上に書く
            vert=P[0][1]==P[1][1]; t=ref+' '+val if K!='D' else ref; sz=1.7 if K=='R3W' else 1.45 if K=='R' else 1.5
            if K=='R' and len(t)>9: sz=1.2
            dots+=T(x,y,t,sz,'#fff' if K=='D' else '#111',rot=-90 if vert else 0,w='bold'); L.block(x,y,*((sz,tw(t,sz)) if vert else (tw(t,sz),sz)))
        elif K=='R':
            L.disc(X(P[0][1]),Y(P[0][2]),1.9,5)
            u,v=X(P[0][1]),Y(P[0][2]); todo.append((3,ref+(' '+val if full_lab else ''),rs,[(u+1.05*math.cos(q*math.pi/8),v+1.05*math.sin(q*math.pi/8)) for q in range(16)],'#8a1f00',None,True,8))
        elif K=='C': todo.append((3,ref,rs,edge(own),'#8a4a00',own,True,7))
        elif K=='TP': todo.append((2,ref,rs*1.05,[(x,y)],'#00695c',None,True,7))
        elif K=='SOCK':
            todo.append((3,ref,rs*1.25,edge(own),'#111',own,True,6))
            if full_lab: [strip(nm,x_,y_,'#111') for nm,x_,y_,n in P]
        else:
            nmz={'FILM':f'{ref} {p["val"]}','L':f'{ref} {p["val"]}','VR':ref+' 10k'}.get(K,ref); sz={'FILM':2,'L':2,'TERM':1.8,'EL':1.7,'DIP':2,'VR':1.6}.get(K,1.4)
            big=K in('FILM','L','TERM','DIP','VR','EL','FET','TACT')
            f='#111'
            if K in('LED','SS','T92','T220','SCR') : todo.append((2,ref,1.35 if not zoom else 1.2,edge(own),'#111',own,True,8))
            else: todo.append((-1,nmz,sz,edge(own),f,own,True,8))
            if full_lab:
                for nm,x_,y_,n in P:
                    if K=='TACT': continue
                    t={'+12V':'＋','共通':'中','2*':'2*'}.get(nm,nm); todo.append((1,t,1.0 if not zoom else .95,[(X(x_),Y(y_))],'#c00' if t in('+','＋') else '#111',None,True,5))
    if box: s+=f'<rect x="{X(box[0])-1.4:.2f}" y=".4" width="{94.6-X(box[0])+1.4:.2f}" height="71.2" rx="1" fill="none" stroke="#c2410c" stroke-width=".35" stroke-dasharray="1.6 .8"/>'
    for pr,t,sz,an,f,free,ld,rm in sorted(todo,key=lambda q:q[0]):
        x,y=np.mean(an,axis=0)
        if not(L.x0+.5<=x<=L.x1-.5 and L.y0+.5<=y<=L.y1-.5): continue
        vert=False
        if free and (free[3]-free[1])>(free[2]-free[0])*1.25 and tw(t,sz)>free[2]-free[0]-.4: vert=True
        L.text(t,sz,an,f,free,lead=ld,rmax=rm,dist=1.5 if pr in(0,1) else .8,vert=vert,off=9 if free else 0,leadcol='#777' if pr!=1 else '#111')
    return s+dots+L.lead+L.out,L
