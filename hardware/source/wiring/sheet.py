"""配線図PDF(A4) v2.0。部品の置き場所と裸線は final2.txt、被覆線の通り道は fin.py(lanes)"""
import sys,re,inspect,weasyprint
from viz2 import *; import viz,viz2,render
from fin import final
from chk2 import check2
from render import pstage,PMST
from collections import defaultdict
VER='v2.0'
for r in('J7','J8','R43','R44','R45'): STAGE[r]=6
_src=inspect.getsource(render.stages); assert 'range(1,6)' in _src
_ns=dict(vars(render)); exec(_src.replace('range(1,6)','range(1,7)'),_ns); stages6=_ns['stages']
o,st=final(sys.argv[1] if len(sys.argv)>1 else 'final2.txt')
for r in('J7','J8','R43','R44','R45'): STAGE[r]=6
err=[e for e in check2(o) if 'D4 D1 0.1x0.1' not in e]; assert not err,err
S,left=stages6(o); assert not left,left
hole=lambda c:f'{int(c[0])}-{int(c[1])}'
pinat={(x,y):(ref,nm) for ref,nm,x,y,n in o.pins}; netat={(x,y):n for ref,nm,x,y,n in o.pins}
def pn(ref,nm):
    p=o.parts[ref][0]['kind']
    if p in('R','R3W','C','FILM','TP','TACT'): return ref
    if p=='D': return ref+('の帯' if nm=='K' else 'の反対')
    if p=='PM': return 'Pro Microの'+nm
    if p=='DIP': return f'U1の{nm}番'
    if p=='VR': return f'VR1の{nm.replace("*","")}番'
    return ref if p=='L' else f'{ref}の'+{'+12V':'＋','共通':'中'}.get(nm,nm)
from render import polylines
ST={1:'電源',2:'昇圧と測定',3:'点火',4:'ピックアップとスイッチの入力',5:'あとで付けるもの（通信、車体のサージ対策）',6:'メーターのつなぎ口'}
SN=lambda s:f'段階{s}' if s<6 else '段階5の追加'
STG=[];n=1
for s in range(1,7):
    rs=polylines(S[s]); rs.sort(key=lambda t:(t[1]=='j',{'GND':0}.get(gm(t[0]),1 if gm(t[0]) in PWR else 3 if t[0] in HVN else 2),gm(t[0]),t[3][0])); STG.append((s,[(n+i,*r) for i,r in enumerate(rs)])); n+=len(rs)
N=n-1; CONN={t[0]:t for _,c in STG for t in c}
# ---------- 裏の図
fx=lambda c:95-X(c)
def wire(t,co,g=False):
    i,n,k,K,P=t; pts=[(fx(x),Y(y)) for x,y in K]
    if k=='b': return f'<path d="{rpath(pts,.8)}" fill="none" stroke="{co}" stroke-width="{.6 if g else .95}" stroke-linecap="round" stroke-linejoin="round"/>'
    d=rpath(pts,.75)
    if g: return f'<path d="{d}" fill="none" stroke="{co}" stroke-width=".55" stroke-linejoin="round"/>'
    return f'<path d="{d}" fill="none" stroke="#fff" stroke-width="1.6"/><path d="{d}" fill="none" stroke="{co}" stroke-width="1.15" stroke-linejoin="round"/><path d="{d}" fill="none" stroke="#fff" stroke-width=".46" stroke-linejoin="round"/>'
def pts_on(K,step=.6):
    o_=[]
    for a,b in zip(K,K[1:]):
        A=(fx(a[0]),Y(a[1])); B=(fx(b[0]),Y(b[1])); m=max(1,int(math.dist(A,B)/step)); o_+=[(A[0]+(B[0]-A[0])*q/m,A[1]+(B[1]-A[1])*q/m,A[0]!=B[0]) for q in range(m)]
    return o_
BAD=[]
def fig(prev,cur,tags=True,names=True,title=''):
    s=board(True,'#d8dee4')
    for ref,(p,c,r,k,a) in o.parts.items(): s+=shape(p,c,r,k,a,True,True)[0]
    for t in prev: s+=wire(t,'#b3bcc5',True)
    for t in sorted(cur,key=lambda t:t[2]=='j'): s+=wire(t,col(t[1]))
    use={}; tj=set()
    for i,n_,k,K,P in cur:
        ends=[(int(K[0][0]),int(K[0][1])),(int(K[-1][0]),int(K[-1][1]))]
        for c in (P if k=='b' else ends):
            if c in pinat: use[c]=col(n_)
        for c in ends:
            if c not in pinat: tj.add((c,col(n_)))
        if k=='j':
            for c in ends: s+=f'<circle cx="{fx(c[0]):.2f}" cy="{Y(c[1]):.2f}" r=".95" fill="{col(n_)}"/>'
    for ref,nm,x,y,n_ in o.pins:
        u=(x,y) in use; s+=f'<circle cx="{fx(x):.2f}" cy="{Y(y):.2f}" r="{.5 if u else .36}" fill="#fff" stroke="{"#1f2933" if u else "#b3bcc5"}" stroke-width=".2"/>'
    for c,co in tj: s+=f'<rect x="{fx(c[0])-.75:.2f}" y="{Y(c[1])-.75:.2f}" width="1.5" height="1.5" fill="{co}" stroke="#fff" stroke-width=".25"/>'
    if not tags: return s
    ob=[]
    for ref,nm,x,y,n_ in o.pins: q=.66 if (x,y) in use else .45; ob.append((fx(x)-q,Y(y)-q,fx(x)+q,Y(y)+q,14 if (x,y) in use else 4.5,None))
    for c,_ in tj: ob.append((fx(c[0])-.8,Y(c[1])-.8,fx(c[0])+.8,Y(c[1])+.8,14,None))
    for t in cur:
        for a,b in zip(t[3],t[3][1:]):
            x0,x1=sorted((fx(a[0]),fx(b[0]))); y0,y1=sorted((Y(a[1]),Y(b[1]))); ob.append((x0-.55,y0-.55,x1+.55,y1+.55,6,t[0]))
    lb=[]; sz=1.75
    for t in cur:
        L=pts_on(t[3]); w=tw(str(t[0]),sz)+.7; h=1.95; m=len(L)/2; cs=[]
        for q,(x,y,hz) in enumerate(L):
            e=abs(q-m)/max(m,1)*.5; cs.append((x,y,e))
            for d in(1.55,-1.55,2.1,-2.1,3,-3): cs.append((x,y+d*(1.0),e+.8+abs(d)*.25) if hz else (x+d*(w/2+.65)/1.55,y,e+.8+abs(d)*.25))
        mx_,my_,_=L[len(L)//2]; cs+=[(mx_+i*.55,my_+j*.55,1.2+.55*math.hypot(i,j)*.55) for i in range(-13,14) for j in range(-13,14) if 3<math.hypot(i,j)<13]
        lb.append(dict(t=str(t[0]),sz=sz,cand=cs,w=w,h=h,own=t[0],co=col(t[1])))
    tot,ch=place(lb,ob,rounds=40)
    for l,i in zip(lb,ch):
        x,y,_=l['cand'][i]; ob.append((*l['box'][i],30,None))
        if l['c0'][i]>4: BAD.append((title,l['t'],round(l['c0'][i],1)))
        near=min(pts_on(CONN[l['own']][3]),key=lambda q:math.dist(q[:2],(x,y))); g=math.dist(near[:2],(x,y))
        if g>1.2: s+=f'<line x1="{x:.2f}" y1="{y:.2f}" x2="{near[0]:.2f}" y2="{near[1]:.2f}" stroke="{l["co"]}" stroke-width=".25"/>'
        s+=f'<rect x="{x-l["w"]/2:.2f}" y="{y-l["h"]/2:.2f}" width="{l["w"]:.2f}" height="{l["h"]:.2f}" rx=".5" fill="#fff" stroke="{l["co"]}" stroke-width=".28"/>'+T(x,y,l['t'],sz,l['co'])
    if names:
        lb=[]
        for ref,(p,c,r,k,a) in sorted(o.parts.items()):
            if ref=='PM': continue
            _,(cx,cy),P,Rr=shape(p,c,r,k,a,True,True); x,y=fx(cx),Y(cy); w=tw(ref,1.35); b=Rr[0]; Wd,Hd=(b[2]-b[0])*2.54,(b[3]-b[1])*2.54
            cs=[(x+i*Wd/10,y+j*Hd/10,.08*(abs(i)+abs(j))) for i in range(-4,5) for j in range(-4,5)]+cands(x,y,w,1.25,(0,.4,.9,1.5),Wd/2,Hd/2); lb.append(dict(t=ref,sz=1.35,cand=cs,w=w,h=1.25,u=any(q[1:3] in use for q in P)))
        _,ch=place(lb,ob,rounds=30)
        for l,i in zip(lb,ch):
            x,y,_=l['cand'][i]
            if l['c0'][i]<2.2: s+=T(x,y,l['t'],1.35,'#3f4a55' if l['u'] else '#a3adb7',b=l['u'])
    return s
def frame(s,vb=(-3.6,-3.2,102.2,78.4),w=190,cid=None):
    c=f'<clipPath id="{cid}"><rect x="{vb[0]}" y="{vb[1]}" width="{vb[2]}" height="{vb[3]}"/></clipPath>' if cid else ''
    return f'<svg xmlns="http://www.w3.org/2000/svg" viewBox="{vb[0]:.2f} {vb[1]:.2f} {vb[2]:.2f} {vb[3]:.2f}" width="{w}mm" height="{w*vb[3]/vb[2]:.2f}mm" font-family="{FONT}">{s}</svg>'
def zoom(F,c0,c1,cid):
    x0=X(c0)-1.6 if c0>1 else -.6; x1=X(c1)+1.6 if c1<W else 95.6
    s=f'<clipPath id="{cid}"><rect x="{x0:.2f}" y="-4" width="{x1-x0:.2f}" height="82"/></clipPath><g clip-path="url(#{cid})">{F}</g>'
    for r in range(1,H+1):
        b=r%5==0 or r==1
        for xx in(x0-1.6,x1+1.6): s+=f'<rect x="{xx-1.2:.2f}" y="{Y(r)-1:.2f}" width="2.4" height="2" fill="#fff"/>'+T(xx,Y(r),r,1.4 if b else 1.05,'#1f2933' if b else '#8a96a3',b=b)
    return frame(s,(x0-3.2,-3.2,x1-x0+6.4,78.4),176)
# ---------- 表
def ph(ref):
    p,c,r,k,a=o.parts[ref]; P=pinpos(p,c,r,k,a); K=p['kind']; P=[((q[0].replace('+12V','＋')),*q[1:]) for q in P]; h=lambda q:f'{q[1]}-{q[2]}'
    if K in('R','R3W','C','FILM','TP','L'): return ' と '.join(h(q) for q in P)
    if K=='D': return f'帯の側 <b>{h(P[1])}</b>、反対 {h(P[0])}'
    if K=='EL': return f'＋(長い足) <b>{h(P[0])}</b>、− {h(P[1])}'
    if K=='LED': return f'A(長い足) <b>{h(P[0])}</b>、K {h(P[1])}'
    if K=='DIP': return f'1番 <b>{h(P[0])}</b>、4番 {h(P[3])}、5番 {h(P[4])}、8番 {h(P[7])}'
    if K=='VR': return f'1番 {h(P[0])}、3番 {h(P[3])}、2番は {h(P[1])} か {h(P[2])} の刺さる方'
    if K=='TACT': return '、'.join(h(q) for q in P)
    return '、'.join(f'{q[0].replace("共通","中")} {h(q)}' for q in P)
key=lambda s:(re.sub(r'\d.*','',s),int(re.sub(r'\D','',s) or 0),s)
def tab(refs): return '<table>'+''.join(f'<tr><td class=n>{r}</td><td style="white-space:nowrap">{o.parts[r][0]["val"]}</td><td>{ph(r)}</td></tr>' for r in refs)+'</table>'
by=lambda f:sorted([r for r,(p,c,q,k,a) in o.parts.items() if f(r,p,a)],key=key); kd=lambda k:by(lambda r,p,a:p['kind']==k)
Rh=by(lambda r,p,a:p['kind']=='R' and not a); Rv=by(lambda r,p,a:p['kind']=='R' and a); Di,Ce,Tr,El,Tp,Te=map(kd,('D','C','T92','EL','TP','TERM')); So=['U1']+kd('SOCK')
assert set(Rh+Rv+Di+Ce+Tr+So+El+['SW1','SW2','LED1']+Tp+Te+['VR1','U2','D2','D3','R1','Q1','SCR1','L1','C9','PM'])==set(o.parts)
PMp=pinpos(*o.parts['PM'][:4]); pmh=lambda i:f'{PMp[i][1]}-{PMp[i][2]}'
def pmtab():
    f=lambda q:'<table style="font-size:7.8pt;text-align:center;margin-top:1mm"><tr><td class=n style="width:20mm">穴</td>'+''.join(f'<td>{x[1]}-{x[2]}</td>' for x in q)+'</tr><tr><td class=n>Pro Microの足</td>'+''.join(f'<td><b>{x[0]}</b></td>' for x in q)+'</tr></table>'
    return ''.join(f(sorted(q,key=lambda x:x[1])) for q in(PMp[:12],PMp[12:]))
H_=lambda ref,nm:next(f'{x}-{y}' for r,a,x,y,_ in o.pins if r==ref and a==nm)
def row(t,L=False):
    i,net,k,K,P=t; ho=P if k=='b' else [K[0],K[-1]]; q=[]
    for c in ho:
        c=(int(c[0]),int(c[1]))
        if c in pinat and pn(*pinat[c]) not in q: q.append(pn(*pinat[c]))
    if k=='j':
        for c in ho:
            c=(int(c[0]),int(c[1]))
            if c not in pinat: q.append('線の途中')
    ln=sum(math.dist(a,b) for a,b in zip(K,K[1:]))*2.54
    return f'<tr><td class=n style="color:{col(net)}">{i}</td><td>{" → ".join(hole(c) for c in (K if k=="b" else [K[0],K[-1]]))}</td><td>{"・".join(q)}</td>'+(f'<td style="white-space:nowrap">約{math.ceil((ln+12)/10)*10}mm</td>' if k=='j' else '')+'</tr>'
if __name__=='__main__':
    import xiao2
    CSS='''@page{size:A4;margin:9mm 10mm 9mm;@bottom-right{content:counter(page) " / " counter(pages);font-size:8pt;color:#666}@bottom-left{content:"NS-1用 自作CDI 配線図 %s";font-size:8pt;color:#666}}
body{font-family:IPAPGothic;font-size:9.4pt;line-height:1.5;color:#1f2933;margin:0}h1{font-size:17pt;margin:0 0 2mm}h2{font-size:13.5pt;margin:0 0 1.5mm}.pg{break-before:page}p{margin:1mm 0}ul,ol{margin:1mm 0;padding-left:5.5mm}li{margin:.5mm 0}
.two{columns:2;column-gap:5mm}table{border-collapse:collapse;width:100%%;font-size:8pt;line-height:1.25}td,th{border-bottom:.4px solid #cdd4da;padding:.6mm 1mm;text-align:left;vertical-align:top}tr{break-inside:avoid}.n{font-weight:bold;white-space:nowrap;width:6mm}h3{font-size:10pt;margin:1.8mm 0 .8mm;break-after:avoid}.w{border:1.2px solid #b3261e;padding:1.5mm 3mm;margin:1.5mm 0}svg{display:block;margin:0 auto}.hv{color:#d92d20;font-weight:bold}.side{display:flex;gap:4mm;align-items:flex-start}'''%VER
    def lg(x,c,t,k=0):
        y=2; b=f'<line x1="{x}" y1="{y}" x2="{x+8}" y2="{y}" stroke="{c}" stroke-width="1.2" stroke-linecap="round"/>'
        if k==1: b=f'<line x1="{x}" y1="{y}" x2="{x+8}" y2="{y}" stroke="{c}" stroke-width="1.4"/><line x1="{x}" y1="{y}" x2="{x+8}" y2="{y}" stroke="#fff" stroke-width=".55"/>'+''.join(f'<circle cx="{q}" cy="{y}" r="1.1" fill="{c}"/><circle cx="{q}" cy="{y}" r=".5" fill="#fff"/>' for q in(x,x+8))
        if k==2: b=f'<rect x="{x+6}" y="{y-.9}" width="1.8" height="1.8" fill="{c}"/>'
        return b+T(x+10,y,t,2.2,anchor='start',b=False)
    leg='<svg xmlns="http://www.w3.org/2000/svg" viewBox="-1 0 174 4" width="190mm" height="4.4mm" font-family="IPAGothic">'+lg(0,RED,'高圧（最大250V）')+lg(32,BLK,'GND')+lg(49,ORG,'12Vと5V')+lg(70,BLU,'信号')+lg(87,'#b3bcc5','付け終わった線')+lg(118,'#52606d','被覆線',1)+lg(135,'#52606d','ほかの線の途中につなぐ',2)+'</svg>'
    from prop2_table import table
    F1,q1=front2(o); F2,q2=front2(o,.66,True); print('表',q1,q2)
    zoomL=zoom(F2,1,19,'zl'); zoomR=zoom(F2,18,36,'zr')
    TIPS={1:'部品を全部付け終わってから始めます。U1とPro Microはまだ挿しません。',2:'<span class=hv>赤い線は最大250V</span>です。1本ずつ引いて、隣の列にはんだがはみ出していないか確かめます。空いている穴のランドも使わないでください。',3:'サイリスタと手動ボタンの線です。',4:'ピックアップ、ストップ入力、カーブ切替、電源電圧の読み取りの線です。',5:'Bluetooth基板と、車体に付ける前の部品です。火花を試すだけなら不要です。',6:'メーターを付けるときだけ要ります。J8はBluetooth基板（XIAO）へ（XP_ページの図）、J7はメーターへつなぎます。'}
    pages=[]; A=pages.append
    A(f'''<h1>NS-1用 自作CDI 配線図 {VER}</h1><p>回路図は読めなくて大丈夫です。穴の番号どおりに部品を挿し、裏で番号どおりに線をつなげば完成します。<b>v1.5とは部品の場所も線の番号も全部違います。</b>前の版は使わないでください。回路と注文した部品は同じです。</p>
{frame(F1)}<p style="text-align:center"><b>部品を挿す面（表）</b></p>{table(o)}
<h3>穴の番号の読み方</h3><ul><li>「12-7」は、左から12列目、下から7段目の穴です。基板の表に印刷された数字（5、10…35）が列、A・B・C・D・Eが5・10・15・20・25段目です。</li><li>基板は、印刷のある面を上に、数字が左から右へ増える向きに置きます。</li><li>裏の図は、<b>基板を本のページのように左右にめくった見え方</b>です。1列目が右に来ます。段の上下は変わりません。</li></ul>''')
    A(f'<h2>表の拡大図（左側、1〜19列）</h2><p>緑の線は、テスターで測るための輪です。</p>{zoomL}')
    A(f'<h2>表の拡大図（右側、18〜36列）</h2><p>緑の枠がPro Microです。ソケットに挿すので、その下にも部品が入ります。USBの口は右、チップのある面が上です。</p>{zoomR}{pmtab()}')
    A(f'''<h2>部品を挿す場所</h2><p>上から順に、背の低い物から付けます。余った足は2mmくらい残して切ります。抵抗、C9、L1と「C」の小さいコンデンサ（C1〜C3以外）は、どちら向きでも同じです。</p><div class=two>
<h3>1. 寝かせて付ける抵抗</h3>{tab(Rh)}
<h3>2. ダイオード（帯の向きに注意）</h3>{tab(Di)}<p>Z1とZ2は、あとで買う部品です。場所だけ空けておきます。</p>
<h3>3. ソケット</h3>{tab(So)}<p>U1はソケットだけ付けます。1番ピンは左下です。切り欠きか印を左に向けます。Pro Microのソケットは12穴を2本で、上の段が{pmh(11)}〜{pmh(0)}（右端がTXO）、下の段が{pmh(23)}〜{pmh(12)}（右端がRAW）。</p><p>J7とJ8はメーターをつなぐ口で、あとからでも付けられます。J7はソケットではなく<b>ピンヘッダー4本</b>です。J8は余ったソケット2穴。足りなければ、線を直接はんだ付けしても同じです。J4、J7、J8のすぐ横には立てた抵抗があるので、プラグが入るように、抵抗は少し外へ倒します。</p>
<h3>4. 小さいコンデンサ</h3>{tab(Ce)}<p>1µFは「105」、0.1µFは「104」、1000pFは「102」と印刷されています。</p>
<h3>5. 立てて付ける抵抗</h3>{tab(Rv)}<p>最初に書いた穴（図の丸）に本体を立て、長い足を折り返して次の穴へ。折り返した足が隣に触れないようにします。</p>
<h3>6. トランジスタ</h3>{tab(Tr)}<p>平らな面を手前に、足を下にして、左からE、C、Bです。Q2だけ2SA1015、他は2SC1815。</p>
<h3>7. スイッチ、LED、可変抵抗</h3>{tab(['SW1','SW2','LED1','VR1'])}<p>SW1は、つまみを{H_('SW1','ON')}の側（上）へ寄せるとONです。</p>
<h3>8. 測定用の輪</h3>{tab(Tp)}<p>切った足をコの字に曲げて、2つの穴に挿します。テスターのクリップで挟む所です。</p>
<h3>9. 端子台と電解コンデンサ</h3>{tab(Te+El)}<p>端子台は、電線を入れる口を基板の外に向けます。J1は下、J2は左、J3は上です。</p>
<h3>10. 大きい部品</h3>{tab(['U2','D2','D3','R1','Q1','SCR1','L1','C9'])}
<ul><li>U2: 印字面を手前に、足を下にして左からIN、GND、OUT。</li><li>D2とD3: 印字面を手前に、足を下にして左がK、右がA。図の濃い灰色の帯が、背中の金属板の側です。</li><li>SCR1: 印字面を手前に、左からK、A、G。真ん中のAだけ手前へ2段折り曲げます。</li><li>Q1: 印字面を手前に、左からG、D、S。真ん中のDだけ手前へ2段折り曲げます。</li><li>放熱器: 底の針2本をニッパーで切り、Q1の背中にM3ねじで付けてから、一緒に基板へ。C1とは3mmくらいしか離れないので、当たらない向きに起こします。</li><li><b>D2とSCR1の背中の金属板は250Vになります。</b>付けたあと、ビニールテープを2周巻いて隠します。</li><li><b>SCR1のA（{H_('SCR1','A')}）へ曲げた足も250Vです。</b>TP2（{ph('TP2')}）のすぐ横なので、SCR1を付ける前に、線からむいた被覆をこの足にかぶせます。</li></ul></div>''')
    from multiprocessing import Pool
    def allfig(j): BAD.clear(); return fig(*j,title=str(j[1][0][0])),list(BAD)
    base=len(pages)
    for PASS in(0,1):
      if PASS==0: JOBS=[]; FIGS=None
      else:
        with Pool(4) as po: rs_=po.map(allfig,JOBS,1)
        FIGS=[r[0] for r in rs_]; BAD=[q for r in rs_ for q in r[1]]; del pages[base:]
      prev=[]
      for s,c in STG:
          first=True
          for k in 'bBj':
              cur=[t for t in c if t[2]==k.lower() and (k=='j' or (t[1] in HVN)==(k=='B'))]
              if not cur: continue
              HVp=k=='B'; k=k.lower()
              a,b=cur[0][0],cur[-1][0]; nm=('高圧の裸線' if HVp else '裸線（被覆をむいた線）') if k=='b' else '被覆線'
              tip=(TIPS[s] if first and s!=2 else TIPS[2] if HVp else 'U1のまわり、電圧の測定、GNDの線です。赤い高圧の線は次のページです。' if s==2 and first else '')+('数字の線を1本ずつ付けます。' if k=='b' and first else '')
              tip+=' 被覆線がつながるのは<b>両端だけ</b>です。図のように穴と穴の間を縦横に通すと、ほかの足に当たりません。切る長さは、むく分を入れて少し余らせた目安です。' if k=='j' else ''
              if k=='j' and s>=2: tip+='<span class=hv>赤い線からは5mm以上</span>離します。'
              f=FIGS.pop(0) if FIGS is not None else (JOBS.append((list(prev),cur)),'')[1]; R=''.join(row(t) for t in cur)
              hd='<tr><th></th><th>穴</th><th>つながる部品</th>'+('<th>切る長さ</th>' if k=='j' else '')+'</tr>'
              A(f'<h2>{SN(s)} {ST[s] if s!=5 else "あとで付けるもの"}　{nm} {a}〜{b}（裏から見た図）</h2><p>{tip}</p>{leg}{frame(f)}<div class="{"two" if len(cur)>7 else ""}" style="margin-top:2mm"><table>{hd}{R}</table></div>')
              prev+=cur; first=False
    XPAGE=len(pages)+2
    A(xiao2.page(o))
    ALL=[t for _,c in STG for t in c]
    A(f'<h2>全部つないだところ（裏から見た図）</h2><p>線{N}本を全部付けた見え方です。段階が終わるごとに、写真と見比べるのに使います。</p>{leg.replace("付け終わった線","")}{frame(fig([],ALL,False))}')
    rs=lambda x:frame(x,(-3.6,-3.2,102.2,78.4),102.2)
    A(f'''<h2>原寸の図</h2><p>100%で印刷すると基板と同じ大きさ（95×72mm）になります。裏の図は裸線だけで、被覆線は省いてあります。</p><h3>表</h3>{rs(F1)}<h3>裏（裸線を全部付けたところ）</h3>{rs(fig([],[t for t in ALL if t[2]=="b"],False))}
<svg width="60mm" height="8mm" viewBox="0 0 60 8"><path d="M5 2V5H55V2" fill="none" stroke="#111" stroke-width=".3"/><text x="30" y="4.3" font-size="2.6" text-anchor="middle" font-family="IPAGothic">50mm（印刷の大きさの確認用）</text></svg>''')
    html=f'<!doctype html><html lang=ja><meta charset=utf-8><title>NS-1用 自作CDI 配線図 {VER}</title><style>{CSS}</style>'+''.join(p if i==0 else f'<div class=pg>{p}</div>' for i,p in enumerate(pages))+'</html>'
    open('sheet.html','w').write(html); D=weasyprint.HTML(string=html.replace('XP_',str(XPAGE))).render()
    n_=len(D.pages); txt=[''.join(getattr(b,'text','') or '' for b in p._page_box.descendants()) for p in D.pages]; xp=next(i+1 for i,t in enumerate(txt) if 'XIAO ESP32C3）のつなぎ方' in t)
    if xp!=XPAGE: D=weasyprint.HTML(string=html.replace('XP_',str(xp))).render()
    D.write_pdf('sheet.pdf'); print('ページ',n_,'XIAO',xp,'札の重なり',BAD); open('xpage.txt','w').write(str(xp))
    # 印刷したリストを読み直して、回路(部品のネット)と照合する
    T_=re.findall(r'<tr><td class=n style="color:[^"]*">(\d+)</td><td>([^<]*)</td>',html); par={}
    def fd(a):
        par.setdefault(a,a)
        while par[a]!=a:a=par[a]
        return a
    def seg(a,b): 
        assert a[0]==b[0] or a[1]==b[1]; m=max(abs(a[0]-b[0]),abs(a[1]-b[1])); return [(a[0]+(b[0]-a[0])*i//m,a[1]+(b[1]-a[1])*i//m) for i in range(m+1)]
    assert [int(i) for i,_ in T_]==list(range(1,N+1))
    for i,t in T_:
        cs=[tuple(map(int,q.split('-'))) for q in t.split(' → ')]
        for a,b in zip(cs,cs[1:]):
            for c in([a,b] if CONN[int(i)][2]=='j' else seg(a,b)): par[fd(c)]=fd(a)
    got=defaultdict(set);want=defaultdict(set)
    for ref,nm,x,y,nn in o.pins: got[fd((x,y))].add((ref,nm)); want[gm(nn)].add((ref,nm))
    print('線',N,'被覆線',sum(t[2]=='j' for t in ALL),'リストの通りにつなぐと回路と一致:',sorted(map(sorted,got.values()))==sorted(map(sorted,want.values())))
    # 部品表の穴
    pr=0
    for r,(p,c,q,k,a) in o.parts.items():
        if r=='PM': continue
        m=re.search(rf'<td class=n>{r}</td><td[^>]*>[^<]*</td><td>(.*?)</td>',html); hs={tuple(map(int,z)) for z in re.findall(r'(\d+)-(\d+)',re.sub('<[^>]*>','',m[1]))}; P={(x,y) for rr_,_,x,y,_ in o.pins if rr_==r}
        assert hs<=P and (hs==P or p['kind']=='DIP'),(r,hs,P); pr+=1
    print('部品表の穴が置き場所と一致',pr,'個')
    # 各段階で、その段階までの部品のつながりがその段階までの線だけで完成しているか
    for s in range(1,7):
        par.clear()
        for ss,c in STG:
            if ss<=s:
                for i,n_,k,K,P in c:
                    q=P if k=='b' else [(int(K[0][0]),int(K[0][1])),(int(K[-1][0]),int(K[-1][1]))]
                    for a,b in zip(q,q[1:]): par[fd(a)]=fd(b)
        g=defaultdict(set)
        for ref,nm,x,y,nn in o.pins:
            if pstage(ref,nn)<=s: g[gm(nn)].add(fd((x,y)))
        assert all(len(v)==1 for v in g.values()),(s,{k:v for k,v in g.items() if len(v)>1})
    print('段階ごとのつながりも完成')
