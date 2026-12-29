"""新しい描き方。表=部品、裏=線。どの向きに回した部品でも描ける。色の意味は4つだけ(赤=250V 黒=GND 橙=電源 青=信号)"""
import sys,math,re; sys.path.insert(0,__import__('os').path.dirname(__import__('os').path.abspath(__file__)))
from load2 import *
X=lambda c:3.05+(c-1)*2.54
Y=lambda r:72-(2.98+(r-1)*2.54)
gm=lambda n:'GND' if n.startswith(('GND','LINK_')) else n
RED,BLK,ORG,BLU='#d92d20','#1f2933','#e07b00','#1d62c4'
PWR={'VP','BATT','P5','VCC','SW'}
def col(n): n=gm(n); return RED if n in HVN else BLK if n=='GND' else ORG if n in PWR else BLU
FONT='IPAGothic'
tw=lambda t,sz:sum(.52 if ch.isascii() else 1. for ch in t)*sz
def T(x,y,s,sz=1.4,fill='#1f2933',anchor='middle',b=True,rot=0,halo=None):
    a=f'<text x="{x:.2f}" y="{y+sz*.36:.2f}" font-size="{sz}" text-anchor="{anchor}"'+(' font-weight="bold"' if b else '')+(f' transform="rotate({rot} {x:.2f} {y:.2f})"' if rot else '')
    return (a+f' fill="{halo}" stroke="{halo}" stroke-width="{sz*.3:.2f}" stroke-linejoin="round">{s}</text>' if halo else '')+a+f' fill="{fill}">{s}</text>'
def rr(b,f,st,sw=.18,rx=.5,m=False,op=1):
    x0,x1=sorted((X(b[0]),X(b[2]))); y0,y1=sorted((Y(b[1]),Y(b[3])))
    if m: x0,x1=95-x1,95-x0
    return f'<rect x="{x0:.2f}" y="{y0:.2f}" width="{x1-x0:.2f}" height="{y1-y0:.2f}" rx="{rx}" fill="{f}" stroke="{st}" stroke-width="{sw}" fill-opacity="{op}"/>'
def board(m,holes='#cfd6dc'):
    fx=(lambda x:95-x) if m else (lambda x:x)
    s='<rect x="0" y="0" width="95" height="72" rx="1.2" fill="#fff" stroke="#8a96a3" stroke-width=".3"/>'
    for k in range(5,W+1,5): s+=f'<line x1="{fx(X(k)):.2f}" y1=".3" x2="{fx(X(k)):.2f}" y2="71.7" stroke="#eef1f4" stroke-width=".5"/>'
    for k in range(5,H+1,5): s+=f'<line x1=".3" y1="{Y(k):.2f}" x2="94.7" y2="{Y(k):.2f}" stroke="#eef1f4" stroke-width=".5"/>'
    for a in(3,92):
        for b in(3,69): s+=f'<circle cx="{a}" cy="{b}" r="1.6" fill="#fff" stroke="#8a96a3" stroke-width=".25"/>'
    for r in range(1,H+1):
        for c in range(1,W+1):
            if (c,r) not in MISSING: s+=f'<circle cx="{fx(X(c)):.2f}" cy="{Y(r):.2f}" r=".36" fill="#fff" stroke="{holes}" stroke-width=".14"/>'
    for c in range(1,W+1):
        b=c%5==0 or c==1
        for yy in(-1.5,73.5): s+=T(fx(X(c)),yy,c,1.9 if b else 1.35,'#1f2933' if b else '#8a96a3',b=b)
    for r in range(1,H+1):
        b=r%5==0 or r==1
        for xx in(-1.9,96.9): s+=T(xx,Y(r),r,1.9 if b else 1.35,'#1f2933' if b else '#8a96a3',b=b)
    return s
FILL={'R':'#f3e3c3','R3W':'#cfe6cf','C':'#fbd9a5','D':'#4a5560','EL':'#c7d3ea','FILM':'#f2dc9b','L':'#f0cfae','T92':'#d5dade','T220':'#d5dade','FET':'#d5dade','SCR':'#d5dade','DIP':'#d5dade','VR':'#bcd6f3','LED':'#f7b4b0','SS':'#d5dade','TACT':'#d5dade','TERM':'#b7dfbd','SOCK':'#e3eae6','TP':'none'}
def shape(p,c,r,k,a,m=False,plain=False):
    K=p['kind']; P=pinpos(p,c,r,k,a); q=dict(p); 
    if 'draw' in p: q['bodies']=[p['draw']]
    R=rects(q,c,r,k,a); f='#edf0f3' if plain else FILL.get(K,'#ddd'); st='#c3ccd4' if plain else '#5b6875'; fx=(lambda x:95-x) if m else (lambda x:x); s=''
    M=lambda x,y:(fx(X(x)),Y(y))
    if K in('FET','SCR'): R=R[:2] if K=='FET' else R[:1]
    cx,cy=(R[0][0]+R[0][2])/2,(R[0][1]+R[0][3])/2
    if K in('R','D','R3W'):
        (x1,y1),(x2,y2)=M(*P[0][1:3]),M(*P[1][1:3]); L=math.hypot(x2-x1,y2-y1); cx,cy=(P[0][1]+P[1][1])/2,(P[0][2]+P[1][2])/2
        if a: s+=f'<line x1="{x1:.2f}" y1="{y1:.2f}" x2="{x2:.2f}" y2="{y2:.2f}" stroke="{st}" stroke-width=".5"/><circle cx="{x1:.2f}" cy="{y1:.2f}" r="1.15" fill="{f}" stroke="{st}" stroke-width=".18"/>'
        else:
            bl={'R':6.3,'D':7.4 if L>11 else 5.2,'R3W':14}[K]; bw={'R':2.2,'D':3.0 if L>11 else 2.5,'R3W':5}[K]; g=math.degrees(math.atan2(y2-y1,x2-x1))
            s+=f'<line x1="{x1:.2f}" y1="{y1:.2f}" x2="{x2:.2f}" y2="{y2:.2f}" stroke="{st}" stroke-width=".5"/><g transform="translate({(x1+x2)/2:.2f} {(y1+y2)/2:.2f}) rotate({g:.0f})"><rect x="{-bl/2}" y="{-bw/2}" width="{bl}" height="{bw}" rx=".6" fill="{f}" stroke="{st}" stroke-width=".18"/>'
            if K=='D': s+=f'<rect x="{bl/2-1.6}" y="{-bw/2}" width=".9" height="{bw}" fill="{"#c3ccd4" if plain else "#fff"}"/>'
            s+='</g>'
    elif K in('EL','LED'):
        x,y=M(cx,cy); s+=f'<circle cx="{x:.2f}" cy="{y:.2f}" r="{min(R[0][2]-R[0][0],R[0][3]-R[0][1])/2*2.54:.2f}" fill="{f}" stroke="{st}" stroke-width=".18"/>'
    elif K=='TP':
        (x1,y1),(x2,y2)=M(*P[0][1:3]),M(*P[1][1:3]); s+=f'<line x1="{x1:.2f}" y1="{y1:.2f}" x2="{x2:.2f}" y2="{y2:.2f}" stroke="{st if plain else "#0f9d76"}" stroke-width="1" stroke-linecap="round"/>'; cx,cy=(P[0][1]+P[1][1])/2,(P[0][2]+P[1][2])/2
    elif K=='PM':
        xs=[q[1] for q in P]; ys=[q[2] for q in P]; b=(min(xs)-.55,min(ys)-.55,max(xs)+.55,max(ys)+.55); (ux,uy)=rotp(0,1,k)
        if not plain:
            s+=rr(b,'#2f7d5b','#2f7d5b',.35,.8,m,.07)
            e=((b[0]+b[2])/2+ux*((b[2]-b[0])/2),(b[1]+b[3])/2+uy*((b[3]-b[1])/2)); h=(1.5,.55) if ux==0 else (.55,1.5); s+=rr((e[0]-h[0],e[1]-h[1],e[0]+h[0],e[1]+h[1]),'#c9d1d8','#5b6875',.18,.4,m)
            x,y=M(*e); s+=T(x,y,'USB',1.4,rot=0 if ux==0 else -90)
        for q in R: s+=rr(q,'#edf0f3' if plain else '#e3eae6',st,.15,.3,m)
    else:
        s+=rr(R[0],f,st,.18,1.6 if K=='L' else .5,m)
        if K in('T220','SCR'):
            b0=(p.get('bodies') or [p['body']])[0]; s+=rr(rects(dict(p,bodies=[(b0[0],b0[3]-.45,b0[2],b0[3])]),c,r,k,a)[0],'#c3ccd4' if plain else '#8d99a5',st,.15,.2,m)
        if K=='FET':
            s+=rr(R[1],'#f4f6f8' if plain else '#aab4be',st,.18,.3,m)
    return s,(cx,cy),P,R
class Put:
    def __init__(s): s.b=[]; s.o=''
    def add(s,x,y,w,h,k=1): s.b.append((x-w/2,y-h/2,x+w/2,y+h/2,k))
    def cost(s,x,y,w,h): return sum(max(0,min(x+w/2,b[2])-max(x-w/2,b[0]))*max(0,min(y+h/2,b[3])-max(y-h/2,b[1]))*b[4] for b in s.b)
    def text(s,t,sz,cs,fill,halo='#fff'):
        w,h=tw(t,sz),sz*.95; best=min(((s.cost(x,y,w,h)+i*.05+(9 if x-w/2<.2 or x+w/2>94.8 or y-h/2<.2 or y+h/2>71.8 else 0)),i,x,y) for i,(x,y) in enumerate(cs)); _,_,x,y=best; s.add(x,y,w,h,2); s.o+=T(x,y,t,sz,fill,halo=halo)
def ring(x,y,ds): return [(x+d*math.cos(i*math.pi/4),y+d*math.sin(i*math.pi/4)*.8) for d in ds for i in (0,4,6,2,7,5,1,3)]
def front(o,vals=True):
    s=board(False); L=Put(); dots=''; todo=[]
    for ref,nm,x,y,n in o.pins: L.add(X(x),Y(y),1.0,1.0,3)
    for ref,(p,c,r,k,a) in sorted(o.parts.items(),key=lambda t:(t[1][0]['kind']=='PM',)):
        K=p['kind']; b,(cx,cy),P,R=shape(p,c,r,k,a); s+=b; x,y=X(cx),Y(cy); val=p['val'].replace('Ω','')
        for nm,px,py,n in P:
            f='#e23' if (K=='EL' and nm=='+') else '#fff'; dots+=f'<circle cx="{X(px):.2f}" cy="{Y(py):.2f}" r=".45" fill="{f}" stroke="#1f2933" stroke-width=".16"/>'
        vert=len(P)>1 and P[0][1]==P[1][1]
        if K in('R','D','R3W') and not a:
            t=ref+(' '+val if K!='D' and vals else ''); sz=1.5
            while tw(t,sz)>(5.9 if K=='R' else 12): sz-=.05
            L.o+=T(x,y,t,sz,'#fff' if K=='D' else '#1f2933',rot=-90 if vert else 0); L.add(x,y,*((sz,tw(t,sz)) if vert else (tw(t,sz),sz)))
        elif K=='R': todo.append((2,ref+' '+val,1.3,ring(X(P[0][1]),Y(P[0][2]),(2.1,2.7,3.4,4.2)),'#8a4a00'))
        elif K=='C': L.o+=T(x,y,ref,1.25,rot=-90 if vert else 0,halo='#fbd9a5'); L.add(x,y,2,2)
        elif K=='TP': todo.append((1,ref,1.4,ring(x,y,(1.8,2.4,3.2,4)),'#0b7a5b'))
        elif K in('SOCK','PM'):
            hz=P[0][2]==P[1][2]
            for i,(nm,px,py,n) in enumerate(P):
                g='#9aa5b0' if n.startswith('nc_') else '#0b5d3a' if K=='PM' else '#1f2933'
                if K=='PM':
                    q=P[(i+12)%24]; dx,dy=q[1]-px,q[2]-py; d=math.hypot(dx,dy); ux,uy=dx/d,-dy/d
                    L.o+=T(X(px)+ux*1.0,Y(py)+uy*1.0,nm,1.15,g,anchor='start' if ux>.5 else 'end' if ux<-.5 else 'middle') if hz is False else T(X(px)+ux*1.0,Y(py)+uy*1.6,nm,1.0,g,rot=-90)
                else: todo.append((0,nm,1.2,[(X(px),Y(py)+d) for d in(-1.6,1.6)] if hz else [(X(px)+d*(1.1+tw(nm,1.2)/2),Y(py)) for d in(-1,1)],g))
            if K=='SOCK': todo.append((1,ref,1.7,ring(x,y,(tw('J1',1.7)/2+ (R[0][2]-R[0][0])*1.27+.3,2.8,3.6,5)),'#1f2933'))
            else: L.add(x,y,.1,.1)
        else:
            t={'FILM':f'{ref}  {p["val"]}','L':f'{ref} {p["val"]}'}.get(K,ref); b0=R[0]; bx,by=X((b0[0]+b0[2])/2),Y((b0[1]+b0[3])/2); tall=(b0[3]-b0[1])>(b0[2]-b0[0])*1.2 and K not in('DIP',)
            sz={'FILM':2.3,'L':2.1,'TERM':2.1,'EL':2,'DIP':2.4,'VR':2}.get(K,1.6)
            if K=='FET':
                h=R[1]; L.o+=T(X((h[0]+h[2])/2),Y((h[1]+h[3])/2),'放熱器',2,'#fff')
            if K in('T92','T220','SCR','FET'):
                u=rotp(0,1 if K!='FET' else 0,k); bx+=u[0]*.55; by-=u[1]*.55
            L.o+=T(bx,by,t,sz,rot=-90 if tall else 0); L.add(bx,by,*((sz,tw(t,sz)) if tall else (tw(t,sz),sz)),2)
            for nm,px,py,n in P:
                if K=='TACT' : continue
                t={'+12V':'＋','共通':'中','2*':'2'}.get(nm,nm); d=1.15; dx,dy=X(px)-bx,Y(py)-by
                todo.append((0,t,1.15,[(X(px)+q[0],Y(py)+q[1]) for q in sorted(((d+tw(t,1.15)/2-.5,0),(-d-tw(t,1.15)/2+.5,0),(0,d+.1),(0,-d-.1)),key=lambda q:-(q[0]*dx+q[1]*dy))],'#c00' if t in('+','＋') else '#52606d'))
    for _,t,sz,cs,f in sorted(todo,key=lambda q:q[0]): L.text(t,sz,cs,f)
    return s+dots+L.o
def rpath(pts,R=1.0):
    "角を丸めた折れ線"
    d=f'M{pts[0][0]:.2f} {pts[0][1]:.2f}'
    for a,b,c in zip(pts,pts[1:],pts[2:]):
        l1,l2=math.dist(a,b),math.dist(b,c); q=min(R,l1/2,l2/2); p1=(b[0]+(a[0]-b[0])*q/l1,b[1]+(a[1]-b[1])*q/l1); p2=(b[0]+(c[0]-b[0])*q/l2,b[1]+(c[1]-b[1])*q/l2); d+=f' L{p1[0]:.2f} {p1[1]:.2f} Q{b[0]:.2f} {b[1]:.2f} {p2[0]:.2f} {p2[1]:.2f}'
    return d+f' L{pts[-1][0]:.2f} {pts[-1][1]:.2f}'
def back(o,names=True):
    s=board(True); fx=lambda c:95-X(c)
    for ref,(p,c,r,k,a) in o.parts.items(): s+=shape(p,c,r,k,a,True,True)[0]
    bare='';jmp=''
    from render import polylines, stages
    S,_=stages(o)
    for st_ in S:
        for n,k,K,_p in polylines(S[st_]):
            pts=[(fx(c),Y(r)) for c,r in K]; co=col(n)
            if k=='b': bare+=f'<path d="{rpath(pts,.8)}" fill="none" stroke="{co}" stroke-width=".95" stroke-linecap="round" stroke-linejoin="round"/>'
            else:
                d=rpath(pts,3); jmp+=f'<path d="{d}" fill="none" stroke="#fff" stroke-width="1.7" stroke-linecap="round"/><path d="{d}" fill="none" stroke="{co}" stroke-width=".95" stroke-dasharray="1.7 .8"/>'+''.join(f'<circle cx="{q[0]:.2f}" cy="{q[1]:.2f}" r=".95" fill="{co}"/>' for q in(pts[0],pts[-1]))
    s+=bare+jmp
    for ref,nm,x,y,n in o.pins: s+=f'<circle cx="{fx(x):.2f}" cy="{Y(y):.2f}" r=".5" fill="#fff" stroke="{"#aab4be" if n.startswith("nc_") else "#1f2933"}" stroke-width=".2"/>'
    if names:
        L=Put()
        for ref,nm,x,y,n in o.pins: L.add(fx(x),Y(y),1.1,1.1,2)
        for n,es in o.E.items():
            for e in es:
                if e[0]=='b': L.add((fx(e[1][0])+fx(e[2][0]))/2,(Y(e[1][1])+Y(e[2][1]))/2,abs(fx(e[1][0])-fx(e[2][0]))+.8,abs(Y(e[1][1])-Y(e[2][1]))+.8,1)
        for ref,(p,c,r,k,a) in sorted(o.parts.items()):
            if ref=='PM': 
                continue
            _,(cx,cy),P,R=shape(p,c,r,k,a,True,True); x,y=fx(cx),Y(cy); L.text(ref,1.35,[(x,y)]+ring(x,y,(1.4,2.2,3)),'#7b8794')
        s+=L.o
    return s
def svg(inner,wmm=190): vb=(-3.6,-3.2,102.2,78.4); return f'<svg xmlns="http://www.w3.org/2000/svg" viewBox="{vb[0]} {vb[1]} {vb[2]} {vb[3]}" width="{wmm}mm" height="{wmm*vb[3]/vb[2]:.2f}mm" font-family="{FONT}">{inner}</svg>'
def png(html,out,w=200,h=300,dpi=150):
    import weasyprint,subprocess
    weasyprint.HTML(string=f'<style>@page{{size:{w}mm {h}mm;margin:5mm}}body{{margin:0;font-family:IPAPGothic}}</style>{html}').write_pdf(out+'.pdf'); subprocess.run(['pdftoppm','-r',str(dpi),'-png','-singlefile',out+'.pdf',out])
if __name__=='__main__':
    f=sys.argv[1]; o=load2(f); png(svg(front(o))+svg(back(o)),sys.argv[2],200,305,140)
