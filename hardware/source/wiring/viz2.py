"""きれいにした描き方。被覆線は穴の間の通り道を縦横だけで通し、中が白い二重線で描く。名前は重ならない場所を全体で探す"""
import sys,random
from viz import *
import viz, lanes
def ov(a,b): return max(0,min(a[2],b[2])-max(a[0],b[0]))*max(0,min(a[3],b[3])-max(a[1],b[1]))
def lo(a,b):
    q=ov(a,b); return q*8+(5 if q>.02 else 0)
def place(labels,obst,seed=1,rounds=60):
    "labels: dict(t,sz,cand=[(x,y,ペナルティ)],w,h) 重なりが一番少ない組を探す"
    rnd=random.Random(seed); n=len(labels)
    for l in labels:
        l['box']=[(x-l['w']/2,y-l['h']/2,x+l['w']/2,y+l['h']/2) for x,y,_ in l['cand']]
        def oc(b,o):
            q=ov(b,o[:4]); return q*o[4]+(3.2 if q>.03 and o[4]>=4 else 0)
        l['c0']=[p+sum(oc(b,o) for o in obst if o[5] is None or o[5]!=l.get('own'))+(60 if b[0]<.15 or b[2]>94.95 or b[1]<.15 or b[3]>71.85 else 0) for b,(_,_,p) in zip(l['box'],l['cand'])]
    best=None
    for rs in range(6):
        ch=[min(range(len(l['cand'])),key=lambda i:l['c0'][i]+rnd.random()*rs) for l in labels]
        for it in range(rounds):
            od=list(range(n)); rnd.shuffle(od); mv=False
            for k in od:
                l=labels[k]; oth=[labels[j]['box'][ch[j]] for j in range(n) if j!=k and abs(labels[j]['box'][ch[j]][0]-l['box'][ch[k]][0])<18]
                b=min(range(len(l['cand'])),key=lambda i:l['c0'][i]+sum(lo(l['box'][i],o) for o in oth))
                if b!=ch[k]: ch[k]=b; mv=True
            if not mv: break
        tot=sum(l['c0'][ch[k]] for k,l in enumerate(labels))+sum(lo(labels[a]['box'][ch[a]],labels[b]['box'][ch[b]]) for a in range(n) for b in range(a))
        if best is None or tot<best[0]: best=(tot,ch)
    return best
def cands(x,y,w,h,ds=(0,.3,.7,1.2,1.8,2.6,3.4),rx=1.2,ry=1.2):
    o=[]
    for d in ds:
        for i,(ax,ay) in enumerate(((1,0),(-1,0),(0,-1),(0,1),(1,-1),(-1,-1),(1,1),(-1,1))):
            o.append((x+ax*(rx+w/2+d),y+ay*(ry+h/2+d),d*1.3+(0 if i<4 else .5)))
        for s in(-1,1):
            for k in(.2,-.2,.35,-.35,.6,-.6): o.append((x+k*w,y+s*(ry+h/2+d),d*1.3+.3))
            for k in(.4,-.4,.8,-.8): o.append((x+s*(rx+w/2+d),y+k*h,d*1.3+.3))
    return o
def front2(o,zs=1,full=False):
    s=board(False,'#d8dee4'); dots='';fix='';lab=[];obst=[];items=sorted(o.parts.items(),key=lambda t:(t[1][0]['kind']!='PM',t[0]))
    for ref,nm,x,y,n in o.pins: obst.append((X(x)-.62,Y(y)-.62,X(x)+.62,Y(y)+.62,14,None))
    def L(t,sz,c,f,own=None,b=True):
        lab.append(dict(t=t,sz=sz,cand=c,w=tw(t,sz)+.15,h=sz*.98,fill=f,own=own,b=b))
    for ref,(p,c,r,k,a) in items:
        K=p['kind']; b,(cx,cy),P,R=shape(p,c,r,k,a); s+=b; x,y=X(cx),Y(cy); val=p['val'].replace('Ω','')
        bx=[(X(q[0]),Y(q[3]),X(q[2]),Y(q[1])) for q in R]
        for nm,px,py,n in P:
            f='#e23' if (K=='EL' and nm=='+') else '#fff'; dots+=f'<circle cx="{X(px):.2f}" cy="{Y(py):.2f}" r=".45" fill="{f}" stroke="#1f2933" stroke-width=".16"/>'
        if K not in('PM','TP') and not(K=='R' and a): 
            for q in bx[:2]: obst.append((*q,5,ref))
        if K=='R' and a:
            hx,hy=X(P[0][1]),Y(P[0][2]); obst.append((hx-1.15,hy-1.15,hx+1.15,hy+1.15,6,None)); ex,ey=X(P[1][1]),Y(P[1][2]); obst.append((min(hx,ex)-.2,min(hy,ey)-.2,max(hx,ex)+.2,max(hy,ey)+.2,4,None))
        vert=len(P)>1 and P[0][1]==P[1][1]
        if K in('R','D','R3W') and not a:
            t=ref+(' '+val if K!='D' else ''); sz=1.6
            while tw(t,sz)>(5.9 if K=='R' else 12): sz-=.05
            fix+=T(x,y,t,sz,'#fff' if K=='D' else '#1f2933',rot=-90 if vert else 0)
        elif K=='R': t=ref+(' '+val if full else ''); z=1.5*zs; L(t,z,cands(X(P[0][1]),Y(P[0][2]),tw(t,z)+.1,z*.97,(0,.15,.3,.7,1.2,1.8,2.6)),'#8a4a00'); lab[-1]['me']=(X(P[0][1]),Y(P[0][2]))
        elif K=='C':
            # 足の間に入らないので、胴体のすぐ外へ
            q=bx[0]
            if ref in('C6a','C6b'): L(ref,1.02,[(x,y,0)],'#7a4600',ref); continue
            t=ref+(' '+val.replace(' 50V','') if full else ''); z=1.5*zs; L(t,z,cands(x,y,tw(t,z),z*.97,(0,.4,1,1.8),(q[2]-q[0])/2,(q[3]-q[1])/2),'#9a5b00',ref)
        elif K=='TP':
            L(ref.replace('_',' '),1.5,cands(x,y,tw(ref,1.5),1.45,(0,.5,1.2,2),1.0 if vert else 2.2,2.2 if vert else 1.0),'#0b7a5b')
        elif K in('SOCK','PM'):
            hz=P[0][2]==P[1][2]
            for i,(nm,px,py,n) in enumerate(P):
                g='#aab4be' if n.startswith('nc_') else '#0b5d3a' if K=='PM' else '#1f2933'
                if K=='PM':
                    q=P[(i+12)%24]; dx,dy=q[1]-px,q[2]-py; d=math.hypot(dx,dy); ux,uy=dx/d,-dy/d
                    fix+=T(X(px)+ux*1.0,Y(py)+uy*(1.15+tw(nm,1.1)/2),nm,1.1,g,rot=-90) if hz else T(X(px)+ux*1.0,Y(py),nm,1.15,g,anchor='start' if ux>.5 else 'end'); 
                    obst.append((X(px)-.6,Y(py)+uy*1.6-1.2,X(px)+.6,Y(py)+uy*1.6+1.2,7 if full else 2.5,None))
                elif full:
                    w=tw(nm,1.2); L(nm,1.2,[(X(px),Y(py)+d,abs(d)*.2) for d in(-1.75,1.75,-2.2,2.2)] if hz else [(X(px)+d*(e+w/2),Y(py)+q,.1+e*.2) for d in(-1,1) for e in(1.42,1.8,2.4,3.2) for q in(0,.5,-.5)],g,ref)
            if K=='SOCK': q=bx[0]; L(ref,1.8,cands(x,y,tw(ref,1.8),1.7,(0,.5,1.2,2,3),(q[2]-q[0])/2,(q[3]-q[1])/2),'#1f2933',ref)
        else:
            t=f'{ref} {p["val"]}' if K in('FILM','L') else ref; b0=bx[0]; W0,H0=b0[2]-b0[0],b0[3]-b0[1]; mx,my=(b0[0]+b0[2])/2,(b0[1]+b0[3])/2; tall=H0>W0*1.2 and K!='DIP'
            sz={'FILM':2.3,'L':2.1,'TERM':2.2,'EL':1.9,'DIP':2.4,'VR':2,'TACT':1.8}.get(K,1.7)
            if K=='FET': h=bx[1]; fix+=T((h[0]+h[2])/2,(h[1]+h[3])/2,'放熱器',2.2,'#fff')
            inside=[]; hh=sz*.95; ww=tw(t,sz)
            rot=tall and ww>W0-.3
            w,h=(hh,ww) if rot else (ww,hh)
            for i in range(-6,7):
                for j in range(-6,7):
                    u,v=mx+i*W0/14,my+j*H0/14
                    if abs(u-mx)+w/2<=W0/2-.1 and abs(v-my)+h/2<=H0/2-.1: inside.append((u,v,.15*(abs(i)+abs(j))))
            # 高圧の金属板の帯には字を重ねない
            if K in('T220','SCR'):
                q=rects(dict(p,bodies=[((p.get('bodies') or [p['body']])[0][0],(p.get('bodies') or [p['body']])[0][3]-.45,(p.get('bodies') or [p['body']])[0][2],(p.get('bodies') or [p['body']])[0][3])]),c,r,k,a)[0]; obst.append((X(q[0]),Y(q[3]),X(q[2]),Y(q[1]),6,None))
            out=cands(mx,my,w,h,(0,.5,1.2,2),W0/2,H0/2)
            lab.append(dict(t=t,sz=sz,cand=[(u,v,q) for u,v,q in inside]+[(u,v,q+3) for u,v,q in out],w=w,h=h,fill='#1f2933',own=ref,rot=-90 if rot else 0,b=True))
            for nm,px,py,n in P:
                if K in('TACT',) : continue
                q={'+12V':'＋','共通':'中','2*':'','2':'2','a':'','b':''}.get(nm,nm)
                if not q or (K=='DIP' and nm not in('1','8','4','5')) or K in('FILM','L') or (K=='EL' and q!='+') : continue
                if (K=='SCR' and nm=='A') or (K=='FET' and nm=='D'): q=ref+' '+nm
                w=tw(q,1.25); lab.append(dict(t=q,sz=1.25,cand=[(X(px)+dx*(.75+w/2),Y(py)+dy*1.35,.1*i) for i,(dx,dy) in enumerate(((1,0),(-1,0),(0,1),(0,-1)))],w=w,h=1.15,fill='#c00' if q in('+','＋') else '#52606d',own=ref,b=False))
    circ=[l['me'] for l in lab if 'me' in l]
    bd=lambda x,y,w,h,c:math.hypot(max(0,abs(x-c[0])-w/2),max(0,abs(y-c[1])-h/2))
    for l in lab:
        if 'me' not in l: continue
        q=[]
        for x,y,p in l['cand']:
            a=bd(x,y,l['w'],l['h'],l['me']); b=min([bd(x,y,l['w'],l['h'],c) for c in circ if c!=l['me']] or [99]); q.append((x,y,p+(9 if b<a+.25 else 3 if b<a+.7 else 0)))
        l['cand']=q
    tot,ch=place(lab,obst); out=''
    for l,i in zip(lab,ch):
        if 'me' in l:
            x,y,_=l['cand'][i]; g=bd(x,y,l['w'],l['h'],l['me'])
            if g>(1.75 if full else 2.0): mx=max(x-l['w']/2,min(x+l['w']/2,l['me'][0])); my=max(y-l['h']/2,min(y+l['h']/2,l['me'][1])); s+=f'<line x1="{l["me"][0]:.2f}" y1="{l["me"][1]:.2f}" x2="{mx:.2f}" y2="{my:.2f}" stroke="#8a4a00" stroke-width=".2"/>'
    for l,i in zip(lab,ch):
        x,y,_=l['cand'][i]; out+=T(x,y,l['t'],l['sz'],l['fill'],b=l['b'],rot=l.get('rot',0),halo='#fff' if l.get('own') is None or i>=9 and not l.get('rot') and l['sz']<1.6 else None)
    bad=sum(1 for k,(l,i) in enumerate(zip(lab,ch)) for j in range(k) if ov(l['box'][i],lab[j]['box'][ch[j]])>.05); pinb=[l['t'] for l,i in zip(lab,ch) if sum(ov(l['box'][i],q[:4]) for q in obst if q[4]==14)>.12]
    return s+fix+out+dots,dict(名前どうしの重なり=bad,名前と足の重なり=pinb)
def back2(o,names=True,R=None):
    s=board(True,'#d8dee4'); fx=lambda c:95-X(c)
    for ref,(p,c,r,k,a) in o.parts.items(): s+=shape(p,c,r,k,a,True,True)[0]
    from render import polylines, stages
    S,_=stages(o); bare=''; J=''
    for st_ in S:
        for n,k,K,_p in polylines(S[st_]):
            if k=='b': bare+=f'<path d="{rpath([(fx(c),Y(r)) for c,r in K],.8)}" fill="none" stroke="{col(n)}" stroke-width=".8" stroke-linecap="round" stroke-linejoin="round"/>'
    if R is None: R,st=lanes.route(o)
    e=''
    for n,p in sorted(R,key=lambda t:-(sum(abs(a[0]-b[0])+abs(a[1]-b[1]) for a,b in zip(t[1],t[1][1:])))):
        co=col(n); d=rpath([(fx(x),Y(y)) for x,y in p],.75)
        J+=f'<path d="{d}" fill="none" stroke="#fff" stroke-width="1.35"/><path d="{d}" fill="none" stroke="{co}" stroke-width="1.05" stroke-linejoin="round"/><path d="{d}" fill="none" stroke="#fff" stroke-width=".42" stroke-linejoin="round"/>'
        for q in(p[0],p[-1]): e+=f'<circle cx="{fx(q[0]):.2f}" cy="{Y(q[1]):.2f}" r=".95" fill="{co}"/>'
    s+=bare+J+e
    for ref,nm,x,y,n in o.pins: s+=f'<circle cx="{fx(x):.2f}" cy="{Y(y):.2f}" r=".48" fill="#fff" stroke="{"#aab4be" if n.startswith("nc_") else "#1f2933"}" stroke-width=".2"/>'
    if names:
        ob=[(fx(x)-.6,Y(y)-.6,fx(x)+.6,Y(y)+.6,10,None) for _,_,x,y,_n in o.pins]; lb=[]
        for n,es in o.E.items():
            for q in es:
                if q[0]=='b': a,b=q[1],q[2]; x0,x1=sorted((fx(a[0]),fx(b[0]))); y0,y1=sorted((Y(a[1]),Y(b[1]))); ob.append((x0-.5,y0-.5,x1+.5,y1+.5,4,None))
        for n,p in R:
            for a,b in zip(p,p[1:]): x0,x1=sorted((fx(a[0]),fx(b[0]))); y0,y1=sorted((Y(a[1]),Y(b[1]))); ob.append((x0-.7,y0-.7,x1+.7,y1+.7,5,None))
        for ref,(p,c,r,k,a) in sorted(o.parts.items()):
            if ref=='PM': continue
            _,(cx,cy),P,Rr=shape(p,c,r,k,a,True,True); x,y=fx(cx),Y(cy); w=tw(ref,1.3); b=Rr[0]; Wd,Hd=(b[2]-b[0])*2.54,(b[3]-b[1])*2.54
            cs=[(x+i*Wd/10,y+j*Hd/10,.08*(abs(i)+abs(j))) for i in range(-4,5) for j in range(-4,5)]+cands(x,y,w,1.2,(0,.5,1.2),Wd/2,Hd/2)
            lb.append(dict(t=ref,sz=1.3,cand=cs,w=w,h=1.2))
        _,ch=place(lb,ob); 
        for l,i in zip(lb,ch):
            x,y,_=l['cand'][i]
            if l['c0'][i]<1.6: s+=T(x,y,l['t'],1.3,'#6b7785')
    return s
if __name__=='__main__':
    o=load2(sys.argv[1]); f,q=front2(o); print(q); png(svg(f)+svg(back2(o)),sys.argv[2],200,305,140)
