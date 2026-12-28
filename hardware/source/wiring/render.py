import math
from collections import defaultdict
from parts_geo import *
from gen import pinpos, rects
from layout import STAGE, PMST
X=lambda c:3.05+(c-1)*2.54
Y=lambda r:72-(2.98+(r-1)*2.54)
gm=lambda n:'GND' if n.startswith(('GND','LINK_')) else n
def pstage(ref,net): 
    if ref=='PM': return PMST.get(net,9)
    return STAGE[ref]
# ---- 段階ごとの線
def stages(o):
    E=defaultdict(list)
    for n,es in o.E.items(): E[gm(n)]+=es
    pins=defaultdict(dict)
    for ref,nm,x,y,n in o.pins:
        if not n.startswith('nc_'): pins[gm(n)][(x,y)]=pstage(ref,n)
    out=defaultdict(list) # stage -> (net, edge)
    left=[]
    for n,es in E.items():
        done=set()
        for s in range(1,6):
            term={c for c,t in pins[n].items() if t<=s}
            keep=set(range(len(es)))
            while True:
                deg=defaultdict(int)
                for i in keep: deg[es[i][1]]+=1; deg[es[i][2]]+=1
                rm={i for i in keep if any(deg[c]==1 and c not in term for c in es[i][1:3])}
                if not rm: break
                keep-=rm
            # 切れた塊に端子が1つしかない場合は残らない(葉の刈り込みで消える)
            for i in sorted(keep-done): out[s].append((n,es[i])); done.add(i)
        left+= [(n,es[i]) for i in range(len(es)) if i not in done]
    return out,left
def polylines(items):
    """裸線をできるだけ長い1本にまとめる"""
    by=defaultdict(list); res=[]
    for n,e in items:
        if e[0]=='j': res.append((n,'j',e[3],[e[1],e[2]]))
        else: by[n].append((e[1],e[2]))
    for n,es in by.items():
        adj=defaultdict(set)
        for a,b in es: adj[a].add(b); adj[b].add(a)
        while any(adj.values()):
            def far(s):
                pv={s:None}; q=[s]
                for c in q:
                    for e in adj[c]:
                        if e not in pv: pv[e]=c; q.append(e)
                return q[-1],pv
            s=min((c for c in adj if adj[c]),key=lambda c:(c[1],c[0])); a,_=far(s); b,pv=far(a)
            P=[b]
            while pv[P[-1]] is not None: P.append(pv[P[-1]])
            for u,v in zip(P,P[1:]): adj[u].discard(v); adj[v].discard(u)
            if (P[0][1],P[0][0])>(P[-1][1],P[-1][0]): P=P[::-1]
            K=[P[0]]+[P[i] for i in range(1,len(P)-1) if (P[i][0]-P[i-1][0],P[i][1]-P[i-1][1])!=(P[i+1][0]-P[i][0],P[i+1][1]-P[i][1])]+[P[-1]]
            res.append((n,'b',K,P))
    return res
COL={'HV':'#d21f1f','COIL':'#e0457b','DRN':'#c2410c','X':'#b45309','GND':'#222222','VP':'#e07b00','BATT':'#e07b00','SW':'#a16207','P5':'#7c3aed','VCC':'#9333ea','G':'#0e7490','FB':'#0f766e','SG':'#0369a1','GATE':'#1d4ed8','HVOFF':'#15803d','VCAP':'#0891b2'}
PAL=['#2563eb','#059669','#0891b2','#4d7c0f','#4338ca','#0f766e','#0369a1','#15803d']
def col(n): return COL.get(n,'#d21f1f' if n in HVN else PAL[sum(map(ord,n))%len(PAL)])
NAME={'VP':'+12V','BATT':'12V入力','P5':'+5V','VCC':'VCC','GND':'GND','HV':'高圧','COIL':'コイル','DRN':'Q1のD','X':'昇圧の途中','SW':'L1の手前','G':'Q1のゲート','FB':'電圧の見張り','FBV':'VR1へ','CT':'U1の3番','ES':'U1の2番','SG':'SCR1のゲート','GATE':'点火の合図','HVOFF':'昇圧停止','VCAP':'電圧の読み','VBAT':'電源の読み','PU':'ピックアップ','PAB':'正の波','PBB':'負の波','LEDA':'LEDのA','TP2':'TP2','F':'ボタンの後','FS':'ボタン','SWC':'SW1','STOP':'STOP','MAP':'MAP','TX':'送信','RX':'受信','TX33':'送信3.3V','RXE':'受信','ZZ':'Z1とZ2の間','Q3B':'Q3のB','Q3E':'Q3のE','PAO':'A','PBO':'B','D4':'D4','D5':'D5','D6':'D6','D7':'D7','R2223':'R22とR23の間','R2930':'R29とR30の間','M34':'R3とR4の間','M37':'R37とR38の間','M1112':'R11とR12の間','MLED':'R33〜R36の間'}
def T(x,y,s,size=1.3,fill='#111',anchor='middle',w='normal',halo=False,rot=0):
    h=f'<text x="{x:.2f}" y="{y+size*.36:.2f}" font-size="{size}" text-anchor="{anchor}" font-weight="{w}"'+(f' transform="rotate({rot} {x:.2f} {y:.2f})"' if rot else '')
    a=''
    if halo: a=h+f' fill="#fff" stroke="#fff" stroke-width="{size*.28:.2f}" stroke-linejoin="round">{s}</text>'
    return a+h+f' fill="{fill}">{s}</text>'
def base(m,used=(),holes='#d9c9a3',board='#f6efdc'):
    fx=(lambda x:95-x) if m else (lambda x:x); s=f'<rect x="0" y="0" width="95" height="72" rx="1" fill="{board}" stroke="#777" stroke-width=".25"/>'
    for a in(3,92):
        for b in(3,69): s+=f'<circle cx="{a}" cy="{b}" r="1.6" fill="#fff" stroke="#777" stroke-width=".2"/>'
    for r in range(1,H+1):
        for c in range(1,W+1):
            if (c,r) in MISSING: continue
            s+=f'<circle cx="{fx(X(c)):.2f}" cy="{Y(r):.2f}" r="{.95 if m else .5}" fill="{"#e6cf9a" if m else "#fff"}" stroke="{holes}" stroke-width=".12"/>'
            if m: s+=f'<circle cx="{fx(X(c)):.2f}" cy="{Y(r):.2f}" r=".35" fill="#fff"/>'
    for c in range(1,W+1):
        b=c%5==0 or c==1
        for yy in(-1.3,73.3): s+=T(fx(X(c)),yy,c,1.5 if b else 1.15,'#111' if b else '#888',w='bold' if b else 'normal')
    for r in range(1,H+1):
        b=r%5==0 or r==1
        for xx in(-1.6,96.6): s+=T(xx,Y(r),r,1.5 if b else 1.15,'#111' if b else '#888',w='bold' if b else 'normal')
    return s
FILL={'R':'#e9d5b0','R3W':'#9ccf9c','C':'#f2b35e','D':'#3b3b3b','EL':'#5b6b8c','FILM':'#d8b04a','L':'#e3b98f','T92':'#444','T220':'#555','FET':'#555','SCR':'#555','DIP':'#4a4a4a','VR':'#5b8fd6','LED':'#ef6b6b','SS':'#9a9a9a','TACT':'#8a8a8a','TERM':'#5fb36a','SOCK':'#4a4a4a','PM':'#3f7f5f','TP':'none'}
def body(p,c,r,k,a,m=False,faint=False,label=True,lit=True):
    """部品の絵。m=True は裏から"""
    fx=(lambda x:95-x) if m else (lambda x:x)
    mm=lambda x,y:(fx(3.05+(x-1)*2.54),72-(2.98+(y-1)*2.54))
    K=p['kind']; s=''
    f='none' if faint else FILL[K]; stc='#b9b2a0' if faint else '#333'; sw=.15 if faint else .2
    R=rects(dict(p,bodies=[p['draw']]) if 'draw' in p else p,c,r,k,a); P=pinpos(p,c,r,k,a)
    if K=='FET': R=[R[0],R[1]]
    if K=='SCR': R=[R[0]]
    def rect(b,f,rx=.4,op=1):
        x0,y0=mm(b[0],b[1]); x1,y1=mm(b[2],b[3]); return f'<rect x="{min(x0,x1):.2f}" y="{min(y0,y1):.2f}" width="{abs(x1-x0):.2f}" height="{abs(y1-y0):.2f}" rx="{rx}" fill="{f}" stroke="{stc}" stroke-width="{sw}" fill-opacity="{op}"/>'
    cx=(R[0][0]+R[0][2])/2; cy=(R[0][1]+R[0][3])/2; dark=K in('D','T92','T220','FET','SCR','DIP','SOCK','EL','PM')
    if not faint:
        for _,x,y,n in P:
            pass
    if K in('R','D','R3W'):
        (x1,y1),(x2,y2)=mm(P[0][1],P[0][2]),mm(P[1][1],P[1][2])
        if a: # 立て置き
            s+=f'<circle cx="{x1:.2f}" cy="{y1:.2f}" r="1.2" fill="{f}" stroke="{stc}" stroke-width="{sw}"/><line x1="{x1:.2f}" y1="{y1:.2f}" x2="{x2:.2f}" y2="{y2:.2f}" stroke="{stc if faint else "#666"}" stroke-width=".45"/>'
        else:
            s+=f'<line x1="{x1:.2f}" y1="{y1:.2f}" x2="{x2:.2f}" y2="{y2:.2f}" stroke="{stc if faint else "#888"}" stroke-width=".5"/>'
            L=math.hypot(x2-x1,y2-y1); bl={'R':6.3,'D':7.4 if L>11 else 5.0,'R3W':14}[K]; bw={'R':2.3,'D':3.3 if L>11 else 2.6,'R3W':5}[K]; ux,uy=(x2-x1)/L,(y2-y1)/L; mx,my=(x1+x2)/2,(y1+y2)/2
            ang=math.degrees(math.atan2(uy,ux))
            s+=f'<g transform="translate({mx:.2f} {my:.2f}) rotate({ang:.1f})"><rect x="{-bl/2}" y="{-bw/2}" width="{bl}" height="{bw}" rx=".5" fill="{f}" stroke="{stc}" stroke-width="{sw}"/>'
            if K=='D' : s+=f'<rect x="{bl/2-1.5}" y="{-bw/2}" width=".8" height="{bw}" fill="{"#d5cfbf" if faint else "#fff"}"/>'
            s+='</g>'; cx=(P[0][1]+P[1][1])/2; cy=(P[0][2]+P[1][2])/2
    elif K in('EL','LED'):
        d=(R[0][2]-R[0][0]) if K=='EL' else 2.2; x,y=mm(cx,cy); rr=min(R[0][2]-R[0][0],R[0][3]-R[0][1])/2*2.54
        s+=f'<circle cx="{x:.2f}" cy="{y:.2f}" r="{rr:.2f}" fill="{f}" stroke="{stc}" stroke-width="{sw}"/>'
    elif K=='PM':
        s+=rect((c-.6,r-12.0,c+6.6,r+1.05),f,.5,.25 if not faint else 1); 
        x,y=mm(c+3,r+1.3); s+=f'<rect x="{x-3.8:.2f}" y="{y-1.6:.2f}" width="7.6" height="3.6" rx=".4" fill="{"none" if faint else "#bbb"}" stroke="{stc}" stroke-width="{sw}"/>'
        for b in R: s+=rect(b,'none' if faint else '#333',.2)
    elif K=='TP':
        (x1,y1),(x2,y2)=mm(P[0][1],P[0][2]),mm(P[1][1],P[1][2]); s+=f'<line x1="{x1:.2f}" y1="{y1:.2f}" x2="{x2:.2f}" y2="{y2:.2f}" stroke="{stc if faint else "#0a7"}" stroke-width=".9" stroke-linecap="round"/>'; cx=(P[0][1]+P[1][1])/2; cy=(P[0][2]+P[1][2])/2
    elif K=='L':
        s+=rect(R[0],f,2)
    else:
        s+=rect(R[0],f)
        if K in('T220','SCR') and not faint: # 背中の金属板
            b0=(p.get('bodies') or [p['body']])[0]; q=rects(dict(p,bodies=[(b0[0],b0[3]-.45,b0[2],b0[3])]),c,r,k,a)[0]; s+=rect(q,'#c9ced6',.2)
        if K=='FET':
            s+=rect(R[1],'none' if faint else '#8d939b',.2); b=R[1]
            if not faint:
                for i in range(1,4): 
                    x0,y0=mm(b[0]+(b[2]-b[0])*i/4*1,b[1]); x1,y1=mm(b[0]+(b[2]-b[0])*i/4,b[3]); s+=f'<line x1="{x0:.2f}" y1="{y0:.2f}" x2="{x1:.2f}" y2="{y1:.2f}" stroke="#555" stroke-width=".25"/>'
    return s,(cx,cy),dark,P,R
SHORT={'共通':'中'}
def topview(o,mini=False):
    s=base(False); lab=''; boxes=[]; todo=[]
    def box(x,y,w,h): boxes.append((x-w/2,y-h/2,x+w/2,y+h/2))
    def tw(t,sz): return sum(.52 if ch.isascii() else 1. for ch in t)*sz
    def put(t,size,cands,fill,rot=0):
        best=None
        for i,(x,y) in enumerate(cands):
            w,h=tw(t,size),size*.95
            if rot: w,h=h,w
            q=(x-w/2,y-h/2,x+w/2,y+h/2); ov=sum(max(0,min(q[2],b[2])-max(q[0],b[0]))*max(0,min(q[3],b[3])-max(q[1],b[1])) for b in boxes)+i*.02
            if q[0]<-.5 or q[2]>95.5: ov+=3
            if best is None or ov<best[0]: best=(ov,x,y,w,h)
        _,x,y,w,h=best; box(x,y,w,h); return T(x,y,t,size,fill,w='bold',halo=True,rot=-90 if rot else 0)
    for ref,nm,x,y,n in o.pins: box(X(x),Y(y),1.0,1.0)
    order=sorted(o.parts.items(),key=lambda t:t[1][0]['kind']=='PM')
    for ref,(p,c,r,k,a) in order:
        K=p['kind']
        if K=='PM':
            x0,y0=X(c)-1.27,Y(r)-3.85; w,h=6*2.54+2.54,33.0
            s+=f'<rect x="{x0}" y="{y0:.2f}" width="{w}" height="{h}" rx=".6" fill="#3f7f5f" fill-opacity=".10" stroke="#1f5f45" stroke-width=".35" stroke-dasharray="1.4 .7"/><rect x="{X(c+3)-3.8:.2f}" y="{y0-1.2:.2f}" width="7.6" height="2.6" rx=".4" fill="#ccc" stroke="#555" stroke-width=".2"/>'
            for dx in(0,6): s+=f'<rect x="{X(c+dx)-1.2:.2f}" y="{Y(r)-1.3:.2f}" width="2.4" height="{11*2.54+2.6:.2f}" rx=".2" fill="#333" stroke="#111" stroke-width=".15"/>'
            lab+=T(X(c+3),y0+.1,'USB',1.2,'#111',w='bold')
            for i,(nm,x_,y_,n) in enumerate(pinpos(p,c,r,k)):
                on=not n.startswith('nc_'); lab+=f'<circle cx="{X(x_):.2f}" cy="{Y(y_):.2f}" r=".42" fill="#c0c0c0" stroke="#111" stroke-width=".14"/>'
                todo.append((0,nm,1.05,[(X(x_)+(-2.1 if i<12 else 2.1),Y(y_)),(X(x_)+(2.1 if i<12 else -2.1),Y(y_))],'#0b5d3a' if on else '#aaa',0))
            continue
        b,(cx,cy),dark,P,R=body(p,c,r,k,a); s+=b; x,y=X(cx),Y(cy); vert=len(P)>1 and P[0][1]==P[1][1]
        val=p['val'].replace('Ω','')
        for nm,x_,y_,n in P:
            red=(K=='EL' and nm=='+'); lab+=f'<circle cx="{X(x_):.2f}" cy="{Y(y_):.2f}" r=".42" fill="{"#e00" if red else "#c0c0c0"}" stroke="#111" stroke-width=".14"/>'
        if K in('R','D','R3W') and not a:
            t=ref+' '+val if K!='D' else ref; sz=1.7 if K=='R3W' else 1.45 if K=='R' else 1.5
            if K=='R' and len(t)>9: sz=1.2
            lab+=T(x,y,t,sz,'#fff' if K=='D' else '#111',rot=-90 if vert else 0,w='bold'); box(x,y,*( (sz,tw(t,sz)) if vert else (tw(t,sz),sz)))
        elif K=='R':
            (x1,y1),(x2,y2)=[(X(q[1]),Y(q[2])) for q in P]; mx,my=(x1+x2)/2,(y1+y2)/2
            c_=[(mx-3.0,my),(mx+3.0,my),(mx,my-1.9),(mx,my+1.9),(mx-3.0,my-1),(mx+3,my-1),(mx-3,my+1),(mx+3,my+1),(mx,my-3),(mx,my+3)] if vert else [(mx,my-1.75),(mx,my+1.75),(mx-4.3,my),(mx+4.3,my),(mx-1.5,my-1.75),(mx+1.5,my-1.75),(mx-1.5,my+1.75),(mx+1.5,my+1.75)]
            todo.append((2,ref+' '+val,1.2,c_,'#8a1f00',0))
        elif K=='C': lab+=T(x,y,ref,1.3,w='bold',rot=-90 if vert else 0,halo=True); box(x,y,*((1.3,2) if vert else (2,1.3)))
        elif K=='TP': todo.append((1,ref,1.2,[(x,y-1.5),(x,y+1.5),(x+2.6,y),(x-2.6,y)],'#066',0))
        elif K=='SOCK':
            hz=P[0][2]==P[1][2]
            for nm,x_,y_,n in P: todo.append((1,nm,1.05,([(X(x_),Y(y_)-1.75),(X(x_),Y(y_)+1.75)] if hz else [(X(x_)-1.3-tw(nm,1.05)/2,Y(y_)),(X(x_)+1.3+tw(nm,1.05)/2,Y(y_))]),'#111',0))
            e=[(X(R[0][0])-1.2,y),(X(R[0][2])+1.2,y)] if hz else [(x,Y(R[0][3])-.8),(x,Y(R[0][1])+.8)]
            todo.append((0,ref,1.4,e,'#111',0))
        else:
            nmz={'FILM':f'{ref} {p["val"]}','L':f'{ref} {p["val"]}','VR':ref+' 10k'}.get(K,ref); bb=R[0]; tall=(bb[3]-bb[1])>(bb[2]-bb[0])*1.25 and K!='DIP'
            sz={'FILM':2,'L':2,'TERM':1.8,'EL':1.7,'DIP':2,'VR':1.6}.get(K,1.4); x,y=X((bb[0]+bb[2])/2),Y((bb[1]+bb[3])/2)
            if K in('T92','T220','SCR','FET'): # 印は足の線から離して本体の奥に
                dx=sum(X(q[1]) for q in P if K not in('SCR','FET') or q[0] not in 'DA')/ (len(P) if K in('T92','T220') else 2)-x; dy=sum(Y(q[2]) for q in P if K not in('SCR','FET') or q[0] not in 'DA')/(len(P) if K in('T92','T220') else 2)-y
                off=.75 if K=='T92' else .9; L=math.hypot(dx,dy) or 1
                if K in('T92','T220'): x-=dx/L*off*.6; y-=dy/L*off*.6
            if K=='SS': y-=0
            if K=='LED': todo.append((1,'LED1',1.4,[(x,y-3.2),(x,y+3.2),(x+4,y)],'#a00',0))
            elif K in('SS',): todo.append((1,'SW1',1.4,[(x,y-2.7),(x,y+2.7),(x-4.8,y),(x+4.8,y),(x,y-4.2),(x,y+4.2),(x-3.4,y-3),(x-3.4,y+3)],'#111',0))
            else:
                lab+=T(x,y,nmz,sz,'#fff' if dark else '#111',w='bold',rot=-90 if tall else 0,halo=not dark); box(x,y,*((sz,tw(nmz,sz)) if tall else (tw(nmz,sz),sz)))
            for nm,x_,y_,n in P:
                t={'+12V':'＋','コイル':'コイル','信号':'信号','共通':'中'}.get(nm,nm); px,py=X(x_),Y(y_); fc='#c00' if t in('+','＋') else '#111'
                if K=='TACT': continue
                if K=='DIP': lab+=T(px+(1 if px<x else -1)*(1.1 if abs(px-x)>abs(py-y)*0 else 0),py,t,1.0,'#ffe680',w='bold'); continue
                dx,dy=px-x,py-y; L=math.hypot(dx,dy) or 1
                todo.append((0,t,1.1,[(px,py+1.3),(px,py-1.3),(px+1.1,py),(px-1.1,py)] if K not in('T92','T220') else ([(px+(1.15 if dx>0 else -1.15),py),(px,py+1.3)] if vert else [(px,py+(1.25 if dy>0 else -1.25)),(px+1.1,py)]),fc,0))
    for _,t,sz,cs,f,rt in sorted(todo,key=lambda q:q[0]): lab+=put(t,sz,cs,f,rt)
    return s+lab
def wires(res,m,num=None,faint=False,start=1):
    fx=(lambda x:95-x) if m else (lambda x:x); s='';lab='';i=start
    lay=[]
    for n,k,K,P in res:
        pts=[(fx(X(c)),Y(r)) for c,r in K]; d='M'+' L'.join(f'{x:.2f} {y:.2f}' for x,y in pts); co='#b8b8b8' if faint else col(n)
        if k=='b': s+=f'<path d="{d}" fill="none" stroke="{co}" stroke-width="{.5 if faint else .8}" stroke-linejoin="round" stroke-linecap="round"/>'
        else:
            lay.append((d,co,pts))
        if num:
            # 番号は一番長い区間の真ん中
            j=max(range(len(pts)-1),key=lambda q:math.dist(pts[q],pts[q+1])); lab+=f'@@{i}@{(pts[j][0]+pts[j+1][0])/2:.2f}@{(pts[j][1]+pts[j+1][1])/2:.2f}@{co}@@'
        i+=1
    for d,co,pts in lay:
        if faint: s+=f'<path d="{d}" fill="none" stroke="#c4c4c4" stroke-width=".45" stroke-dasharray="1 .5"/>'
        else:
            s+=f'<path d="{d}" fill="none" stroke="#fff" stroke-width="1.3" stroke-linejoin="round"/><path d="{d}" fill="none" stroke="{co}" stroke-width=".7" stroke-dasharray="1.5 .55" stroke-linejoin="round"/>'
            for q in(pts[0],pts[-1]): s+=f'<circle cx="{q[0]:.2f}" cy="{q[1]:.2f}" r=".75" fill="{co}"/>'
    return s,lab
def numbers(lab):
    import re
    out='';used=[]
    for i,x,y,co in re.findall(r'@@(\d+)@([\d.\-]+)@([\d.\-]+)@(#\w+)@@',lab):
        x,y=float(x),float(y); best=None
        for rr in(0,1.3,2.2,3):
            for a in range(8):
                qx,qy=x+rr*math.cos(a*math.pi/4),y+rr*math.sin(a*math.pi/4)
                if all(math.hypot(qx-u,(qy-v)*1.15)>2.35 for u,v in used): best=(qx,qy); break
            if best: break
        x,y=best or (x,y); used.append((x,y)); w=1.5 if len(i)==1 else 2.1 if len(i)==2 else 2.7
        out+=f'<rect x="{x-w/2:.2f}" y="{y-.9:.2f}" width="{w}" height="1.8" rx=".5" fill="#fff" stroke="{co}" stroke-width=".22"/>'+T(x,y,i,1.4,co,w='bold')
    return out
def underside(o,prev,new,start,stage):
    s=base(True); lab=''
    for ref,(p,c,r,k,a) in o.parts.items():
        b,(cx,cy),dark,P,R=body(p,c,r,k,a,True,True); s+=b
    s+=wires(prev,True,faint=True)[0]
    w,l=wires(new,True,True,start=start); s+=w
    done=set()
    for ref,(p,c,r,k,a) in o.parts.items():
        b,(cx,cy),dark,P,R=body(p,c,r,k,a,True,True)
        for nm,x,y,n in P:
            s+=f'<circle cx="{95-X(x):.2f}" cy="{Y(y):.2f}" r=".42" fill="#eee" stroke="#222" stroke-width=".18"/>'
        on=(ref=='PM') or STAGE[ref]<=stage
        cxm=95-X(cx); 
        if p['kind']=='PM': continue
        vert=(p['kind'] in('R','D','R3W','C')) and P[0][1]==P[1][1]
        lab+=T(cxm,Y(cy),ref,1.3 if p['kind'] not in('L','FILM','EL') else 1.8,'#333' if on else '#aaa',rot=-90 if vert else 0,halo=True)
    P=pinpos(*o.parts['PM'][:4])
    for i,(nm,x,y,n) in enumerate(P): lab+=T(95-X(x)+(1.5 if i<12 else -1.5),Y(y),nm,1.05,'#0b3d2a','start' if i<12 else 'end',halo=True)
    return s+lab+numbers(l)
def svg(inner,wmm,real=False):
    # 余白: 左右3, 上下3
    vb=(-3.2,-2.8,101.4,77.6); return f'<svg xmlns="http://www.w3.org/2000/svg" viewBox="{vb[0]} {vb[1]} {vb[2]} {vb[3]}" width="{wmm}mm" height="{wmm*vb[3]/vb[2]:.2f}mm" font-family="IPAGothic">{inner}</svg>'
if __name__=='__main__':
    import sys, weasyprint
    from layout import *
    o=build(load(sys.argv[1])); check(o); S,left=stages(o); print('余り',left)
    pages=[svg(topview(o),190)]; prev=[];n=1
    for s in range(1,6):
        r=polylines(S[s]); pages.append(svg(underside(o,prev,r,n,s),190)); n+=len(r); prev+=r; print(s,len(r),sum(x[1]=='j' for x in r))
    h='<style>@page{size:A4;margin:10mm}div{break-after:page}</style>'+''.join(f'<div>{p}</div>' for p in pages)
    weasyprint.HTML(string=h).write_pdf('t.pdf')
