# 配線図PDF(A4)を作る
import sys, weasyprint
from layout import *; from render2 import *; from PIL import Image
o=build(load(sys.argv[1])); err=check(o); S,left=stages(o); assert not left
import ext, xiao
NEW=ext.add(o); err+=check(o)
hole=lambda c:f'{c[0]}-{c[1]}'
pinat={(x,y):(ref,nm) for ref,nm,x,y,n in o.pins}
def pn(ref,nm):
    p=o.parts[ref][0]['kind']
    if p in('R','R3W','C','FILM','TP','TACT'): return ref
    if p=='D': return ref+('の帯' if nm=='K' else 'の反対')
    if p=='PM': return 'Pro Microの'+nm
    if p=='DIP': return f'U1の{nm}番'
    if p=='VR': return f'VR1の{nm.replace("*","")}番'
    return f'{ref}の{nm}'
ST={1:'電源',2:'昇圧と測定',3:'点火',4:'ピックアップとスイッチの入力',5:'あとで付けるもの（通信、車体のサージ対策）',6:'メーターのつなぎ口'}
SN=lambda s:f'段階{s}' if s<6 else '段階5の追加'
secs=[];prev=[];n=1;CONN=[];STAGES=[];BAD=[]
for s in range(1,6):
    rs=polylines(S[s]); rs.sort(key=lambda t:(t[1]=='j',t[0]!='GND',t[0]))
    STAGES.append((s,list(prev),[(n+i,*r) for i,r in enumerate(rs)])); n+=len(rs); prev+=rs
assert n==122; STAGES.append((6,list(prev),NEW)); prev+=[x[1:] for x in NEW]
JP=jpaths(o,[[(i,K) for i,nn,k,K,P in c if k=='j'] for s,_,c in STAGES])
def smooth(W_): # 126は手で通り道を決める(穴の足を隠さないように)
    P=[(X(c),Y(r)) for c,r in W_]; P=[P[0]]+P+[P[-1]]; o_=[]
    for i in range(1,len(P)-2):
        for k in range(10):
            u=k/10; o_.append(tuple(.5*((2*P[i][d])+(-P[i-1][d]+P[i+1][d])*u+(2*P[i-1][d]-5*P[i][d]+4*P[i+1][d]-P[i+2][d])*u*u+(-P[i-1][d]+3*P[i][d]-3*P[i+1][d]+P[i+2][d])*u**3) for d in(0,1)))
    return o_+[P[-1]]
JP[126]=smooth([(25,27),(25.6,26.5),(27.4,26.5),(28.5,25.5),(29.6,23.5),(31.5,20.6),(33.5,18.5),(36,17)])
def row(t,cls='n',parts=True):
    i,net,k,K,P=t; q=[];[q.append(pn(*pinat[c])) for c in P if c in pinat and pn(*pinat[c]) not in q]
    return f'<tr><td class={cls} style="color:{col(net)}">{i}</td><td>{" → ".join(hole(c) for c in (K if k=="b" else [K[0],K[-1]]))}</td>'+(f'<td>{"・".join(q)}</td>' if parts else '')+'</tr>'
inz=lambda K:all(x>=ZC[0] for x,_ in K); ZR=(ZC[0],36,1,27)
def note(L,w): BAD.extend((w,*x) for x in L.stat if x[1]>4)
for s,pv,cur in STAGES:
    for t in cur: CONN.append((t[0],s,*t[1:]))
    figs=[]
    for kind in (('b','j') if s<5 else ('bj',)):
        c=[t for t in cur if t[2] in kind]; pvv=pv+[t[1:] for t in cur if t[2]=='b'] if kind=='j' else pv
        if not c: continue
        z=sum(inz(t[3]) for t in c); zoom=z>=3; full=None; zm=None; c2=[]
        if z<len(c) or not zoom:
            a,L=draw(o,FULL,pvv,c,s,JP,(lambda i,K:not inz(K)) if zoom else (lambda i,K:True),(lambda x,y:x<ZC[0]) if zoom else (lambda x,y:True),1.45,1.2,ZC if zoom else None); note(L,f'{s}{kind}'); full=frame(a,FULL,True,190)
        if zoom:
            c2=[t for t in c if any(x>=ZC[0] for x,_ in t[4]) or any(x>=ZC[0] for x,_ in t[3])]
            a,L=draw(o,ZR,pvv,c2,s,JP,lambda i,K:True,lambda x,y:x>=ZC[0],1.15,.95); note(L,f'{s}{kind}拡大'); zm=frame(a,ZR,True,132,236,1.0)
        figs.append((kind,c,full,zm,c2))
    secs.append((s,figs,cur[0][0],cur[-1][0]))
CSS='''@page{size:A4;margin:9mm 10mm 9mm;@bottom-right{content:counter(page) " / " counter(pages);font-size:8pt;color:#666}@bottom-left{content:"NS-1用 自作CDI 配線図 v1.5";font-size:8pt;color:#666}}
body{font-family:IPAPGothic;font-size:9.4pt;line-height:1.5;color:#111;margin:0}h1{font-size:17pt;margin:0 0 2mm}h2{font-size:13.5pt;margin:0 0 1.5mm}.pg{break-before:page}p{margin:1mm 0}ul,ol{margin:1mm 0;padding-left:5.5mm}li{margin:.5mm 0}
.two{columns:2;column-gap:5mm}.three{columns:3;column-gap:4mm}table{border-collapse:collapse;width:100%;font-size:7.7pt;line-height:1.25}td,th{border-bottom:.4px solid #bbb;padding:.55mm 1mm;text-align:left;vertical-align:top}tr{break-inside:avoid}b{border-bottom:1px solid #e0a030}td b{border:0}.n{font-weight:bold;white-space:nowrap;width:6mm}h3{font-size:10pt;margin:1.5mm 0 .8mm;break-after:avoid}.w{border:1.2px solid #b3261e;padding:1.5mm 3mm;margin:1.5mm 0}svg{display:block;margin:0 auto}.hv{color:#d21f1f;font-weight:bold}.side{display:flex;gap:4mm;align-items:flex-start}.side>.l{flex:0 0 130mm}.side>.l svg{margin:0}.side>.r{flex:1}.m{font-weight:bold;white-space:nowrap;width:6mm}'''
def ph(ref):
    p,c,r,k,a=o.parts[ref]; P=pinpos(p,c,r,k,a); K=p['kind']; h=lambda q:f'{q[1]}-{q[2]}'
    if K in('R','R3W','C','FILM','TP'): return ' と '.join(h(q) for q in P)
    if K=='L': return ' と '.join(h(q) for q in P)
    if K=='D': return f'帯の側 <b>{h(P[1])}</b>、反対 {h(P[0])}'
    if K=='EL': return f'＋(長い足) <b>{h(P[0])}</b>、− {h(P[1])}'
    if K=='LED': return f'A(長い足) <b>{h(P[0])}</b>、K {h(P[1])}'
    if K=='TACT': return '、'.join(h(q) for q in P)
    if K=='DIP': return f'1番 <b>{h(P[0])}</b>、4番 {h(P[3])}、5番 {h(P[4])}、8番 {h(P[7])}'
    if K=='VR': return f'1番 {h(P[0])}、3番 {h(P[3])}、2番は {h(P[1])} か {h(P[2])} の刺さる方'
    if K=='SOCK' : return '、'.join(f'{q[0]} {h(q)}' for q in P)
    if K=='TERM': return '、'.join(f'{q[0]} {h(q)}' for q in P)
    if K=='SS': return ' ・ '.join(h(q) for q in P)
    return '、'.join(f'{q[0]} {h(q)}' for q in P)
import re
key=lambda s:(re.sub(r'\d.*','',s),int(re.sub(r'\D','',s) or 0),s)
def tab(refs,extra=None):
    return '<table>'+''.join(f'<tr><td class=n>{r}</td><td style="white-space:nowrap">{o.parts[r][0]["val"]}</td><td>{ph(r)}</td></tr>' for r in refs)+'</table>'
by=lambda f:sorted([r for r,(p,c,q,k,a) in o.parts.items() if f(r,p,a)],key=key)
late={'Z1','Z2'}
Rh=by(lambda r,p,a:p['kind']=='R' and not a); Rv=by(lambda r,p,a:p['kind']=='R' and a); Di=by(lambda r,p,a:p['kind']=='D'); Ce=by(lambda r,p,a:p['kind']=='C'); Tr=by(lambda r,p,a:p['kind']=='T92'); So=['U1']+by(lambda r,p,a:p['kind']=='SOCK'); El=by(lambda r,p,a:p['kind']=='EL'); Sw=['SW1','SW2','LED1']; Tp=by(lambda r,p,a:p['kind']=='TP'); Te=by(lambda r,p,a:p['kind']=='TERM')
assert set(Rh+Rv+Di+Ce+Tr+So+El+Sw+Tp+Te+['VR1','U2','D2','D3','R1','Q1','SCR1','L1','C9','PM'])==set(o.parts)
PMp=pinpos(*o.parts['PM'][:4]); a0,a1,b0,b1=PMp[0],PMp[11],PMp[12],PMp[23]
real=lambda s:f'<svg xmlns="http://www.w3.org/2000/svg" viewBox="-3.2 -2.8 101.4 77.6" width="101.4mm" height="77.6mm" font-family="IPAGothic">{s}</svg>'
T1,L=top(o,FULL,False,ZC); note(L,'表'); T2,L=top(o,ZR,True); note(L,'表拡大'); T1=frame(T1,FULL,False,190); T2=frame(T2,ZR,False,185,246,1.0)
def realf(m):
    if not m: a,_=top(o,FULL,False)
    else: a,_=draw(o,FULL,[],[t for _,_,c in STAGES for t in c if t[2]=='b'],5,JP,lambda i,K:False,lambda x,y:False,1,1)
    return frame(a,FULL,m,95+2*2.6+.8)
c0=[c for c in o.E['LINK_GNDL'][0][1:3]]
TIPS={1:'部品を全部付け終わってから始めます。U1とPro Microはまだ挿しません。',
2:'<span class=hv>赤とピンクの線は最大250V</span>です。1本ずつ引いて、隣の列にはんだがはみ出していないか確かめます。空いている穴のランドも使わないでください。',
3:'サイリスタと手動ボタンの線です。',4:'ピックアップ、ストップ入力、カーブ切替、電源電圧の読み取りの線です。',5:'Bluetooth基板と、車体に付ける前の部品です。火花を試すだけなら不要です。Bluetooth基板のつなぎ方は22ページです。',
6:'メーターを付けるときだけ要ります。J8のX4とX5はBluetooth基板（XIAO）のD4とD5へ（次のページの図）、J7はメーターへつなぎます。前の版から増えたのは、この線122〜128と、R43、R44、R45、J7、J8だけです。点線の曲がり方は目安です。'}
html=f'''<!doctype html><html lang=ja><meta charset=utf-8><title>NS-1用 自作CDI 配線図</title><style>{CSS}</style>
<h1>NS-1用 自作CDI 配線図</h1>
<p>回路図は読めなくて大丈夫です。穴の番号どおりに部品を挿し、裏で番号どおりに線をつなげば完成します。</p>
{T1}
<p style="text-align:center"><b>図1 部品を挿す面（表）。</b> 緑の点線がPro Microの位置です。ソケットに挿すので、その下にも部品が入ります。オレンジの枠の中は次のページに拡大図があります。</p>
<h3>穴の番号の読み方</h3>
<ul><li>「12-7」は、左から12列目、下から7段目の穴です。基板の表に印刷された数字（5、10…35）が列、A・B・C・D・Eが5・10・15・20・25段目です。</li>
<li>基板は、印刷のある面を上に、数字が左から右へ増える向きに置きます。</li>
<li>裏の図は、<b>基板を本のページのように左右にめくった見え方</b>です。1列目が右に来ます。段の上下は変わりません。</li></ul>
<h3>進め方</h3>
<ol><li>3〜4ページの表の順に、部品を全部挿してはんだ付けする。余った足は2mmくらい残して切る。</li>
<li>5ページから、段階ごとに裏の線をつなぐ。1つの段階が終わったら、「部品リストと作り方」の同じ段階の確認をしてから次へ進む。</li></ol>
<div class=pg><h2>表の拡大図（23〜36列）</h2><p>Pro MicroとJ4〜J8は、<b>穴のすぐ上</b>の字がその穴の名前です。J4は27列の21〜24段、J5は27列の18〜20段、J6は28列の14〜17段、メーター用のJ7は36列の15〜18段、J8は25段の26〜27列です。J4からBluetooth基板へのつなぎ方は22ページです。TP1、TP2、TPGは測定用の輪です。</p>{T2}</div>
<div class=pg><h2>部品を挿す場所</h2><p>上から順に、背の低い物から付けます。抵抗、C9、L1と「C」の小さいコンデンサ（C1〜C3以外）は、どちら向きでも同じです。</p>
<div class=two>
<h3>1. 寝かせて付ける抵抗</h3>{tab(Rh)}
<h3>2. ダイオード（帯の向きに注意）</h3>{tab(Di)}<p>Z1とZ2は、あとで買う部品です。場所だけ空けておきます。</p>
<h3>3. ソケット</h3>{tab(So)}<p>U1はソケットだけ付けます。1番ピンの角に切り欠きか印を合わせます。Pro Microのソケットは12穴を2本、{a0[1]}-{a0[2]}〜{a1[1]}-{a1[2]}（上がTXO）と{b0[1]}-{b0[2]}〜{b1[1]}-{b1[2]}（上がRAW）。</p><p>J7とJ8はメーターをつなぐ口で、あとからでも付けられます。J7はソケットではなく<b>ピンヘッダー4本</b>です。Pro Microの縁とすれすれなので、少し外側へ傾けて付けます。J8は余ったソケット2穴。足りなければ、線を直接はんだ付けしても同じです。</p>
<h3>4. 小さいコンデンサ</h3>{tab(Ce)}<p>1µFは「105」、0.1µFは「104」、1000pFは「102」と印刷されています。</p>
<h3>5. 立てて付ける抵抗</h3>{tab(Rv)}<p>最初に書いた穴に本体を立て、長い足を折り返して次の穴へ。折り返した足が隣に触れないようにします。</p>
<h3>6. トランジスタ</h3>{tab(Tr)}<p>平らな面を手前に、足を下にして、左からE、C、Bです。Q2だけ2SA1015、他は2SC1815。</p>
<h3>7. スイッチ、LED、可変抵抗</h3>{tab(Sw+['VR1'])}
<h3>8. 測定用の輪</h3>{tab(Tp)}<p>切った足をコの字に曲げて、2つの穴に挿します。テスターのクリップで挟む所です。</p>
<h3>9. 端子台と電解コンデンサ</h3>{tab(Te+El)}<p>端子台は、電線を入れる口を基板の外に向けます。</p>
<h3>10. 大きい部品</h3>{tab(['U2','D2','D3','R1','Q1','SCR1','L1','C9'])}
<ul><li>U2: 印字面を手前に、足を下にして左からIN、GND、OUT。</li><li>D2とD3: 印字面を手前に、足を下にして左がK、右がA。図1の灰色の帯が、背中の金属板の側です。</li><li>SCR1: 印字面を手前に、左からK、A、G。真ん中のAだけ手前へ2段折り曲げます。</li><li>Q1: 印字面を手前に、左からG、D、S。真ん中のDだけ手前へ2段折り曲げます。</li><li>放熱器: 底の針2本をニッパーで切り、Q1の背中にM3ねじで付けてから、一緒に基板へ。</li><li><b>D2とSCR1の背中の金属板は250Vになります。</b>付けたあと、ビニールテープを2周巻いて隠します。</li></ul></div></div>
'''
KN={'bj':'裸線と被覆線（図の点線）','b':'裸線（被覆をむいた線）','j':'被覆線（図の点線）'}
HAN='<b>白い丸</b>は部品の足、<b>色つきの四角</b>はほかの線の途中にはんだでつなぐ所です。灰色はここまでに付けた線、細い枠は表の部品です。'
for s,figs,n0,n1 in secs:
    first=True
    for kind,c,full,zm,c2 in figs:
        head=f'{SN(s)} {ST[s] if s!=5 else 'あとで付けるもの'}　{KN[kind]} {len(c)}本（裏から見た図）'; tip=TIPS[s]+' ' if first else ''; first=False
        if kind=='j': tip+='点線の曲がり方は目安です。両端の穴だけ合わせて、赤とピンクの線から5mm以上離して通します。' if s>=2 else '点線の曲がり方は目安です。両端の穴だけ合わせます。'
        if kind=='bj' and s==5: tip+='121だけ被覆線です。曲がり方は目安です。'
        if full:
            html+=f'<div class=pg><h2>{head}</h2><p>{tip}{HAN}</p>{full}<div class=two style="margin-top:2mm"><table>{"".join(row(t) for t in c)}</table></div></div>'
        if zm:
            h2=head if not full else f'{SN(s)} {KN[kind]}の拡大図（23〜36列、裏から見た図）'
            tb=''.join(row(t) for t in c) if not full else ''.join(row(t,'m',False) for t in c2)
            html+=f'<div class=pg><h2>{h2}</h2>'+(f'<p>{tip}{HAN}</p>' if not full else '')+f'<div class=side><div class=l>{zm}</div><div class=r><h3>{"線の一覧" if not full else "この図に出てくる線"}</h3><table>{tb}</table></div></div></div>'
html+=xiao.page(o)
html+=f'''<div class=pg><h2>原寸の図</h2><p>100%で印刷すると基板と同じ大きさ（95×72mm）になります。裏の図は裸線だけで、被覆線は省いてあります。</p><h3>表</h3>{realf(False)}<h3>裏（裸線を全部付けたところ）</h3>{realf(True)}
<svg width="60mm" height="8mm" viewBox="0 0 60 8"><path d="M5 2V5H55V2" fill="none" stroke="#111" stroke-width=".3"/><text x="30" y="4.3" font-size="2.6" text-anchor="middle" font-family="IPAGothic">50mm（印刷の大きさの確認用）</text></svg></div></html>'''
print("重なりの残り(裏)",[b for b in BAD if b[0][0]!="表"])
OUT=sys.argv[2] if len(sys.argv)>2 else 'sheet.pdf'
weasyprint.HTML(string=html).write_pdf(OUT)
# 印刷したリストそのものを読み直して、回路と照合する
class Z: pass
txt=re.findall(r'<tr><td class=n style="color:[^"]*">(\d+)</td><td>([^<]*)</td>',html); par={}
def fd(a):
    par.setdefault(a,a)
    while par[a]!=a:a=par[a]
    return a
for i,t in txt:
    cs=[tuple(map(int,q.split('-'))) for q in t.split(' → ')]; j=CONN[int(i)-1][3]=='j'
    for a,b in zip(cs,cs[1:]):
        for c in ([a,b] if j else seg(a,b)): par[fd(c)]=fd(a)
got=defaultdict(set);want=defaultdict(set)
for ref,nm,x,y,nn in o.pins: got[fd((x,y))].add((ref,nm,x,y)); want[gm(nn)].add((ref,nm,x,y))
same=sorted(map(sorted,got.values()))==sorted(map(sorted,want.values()))
# 部品表に印刷した穴も、置いた場所と一致するか
print('リスト',len(txt),'本','被覆線',sum(c[3]=='j' for c in CONN),'リストの通りにつなぐと回路と一致:',same); assert same and not err
