"""XIAO ESP32C3 のつなぎ方のページ。基板の外の線なので番号は付けない"""
import re,os
INO=os.path.dirname(os.path.abspath(__file__))+'/../../../software/bridge/ns1_ble_bridge/ns1_ble_bridge.ino'
# USBを下、部品面を上にしたとき、下から上の順(メーカーの表の図は、USBが上で左が上からD0〜D6、右が上から5V,GND,3V3,D10,D9,D8,D7)
LF=['5V','GND','3V3','D10','D9','D8','D7']; RT=['D0','D1','D2','D3','D4','D5','D6']
W=[('ア','5V','J4','5V','5V','橙','#e07b00'),('イ','GND','J4','GND','GND','黒','#222'),('ウ','CDI → XIAO','J4','TX','D7','黄','#b89000'),
 ('エ','XIAO → CDI','J4','RX','D6','緑','#15803d'),('オ','XIAO → メーター','J8','X4','D4','青','#1d4ed8'),('カ','メーター → XIAO','J8','X5','D5','紫','#7c3aed')]
def verify(o):
    "基板の足のネットと、プログラムのbegin()の足から、つなぐ相手を作り直して表と比べる"
    s=open(INO).read(); g=lambda n:re.search(n+r'\.begin\(38400, SERIAL_8N1, (D\d+), (D\d+)\)',s).groups()
    crx,ctx=g('Cdi'); mrx,mtx=g('Meter')
    net={(r,nm):n for r,nm,x,y,n in o.pins}
    want={('J4','5V'):'5V',('J4','GND'):'GND',('J4','TX'):crx,('J4','RX'):ctx,('J8','X4'):mtx,('J8','X5'):mrx}
    assert {(w[2],w[3]):w[4] for w in W}==want,want
    assert net['J4','5V']=='P5' and net['J4','GND']=='GNDL' and net['J4','TX']=='TX33'==net['R28','2'] and net['R28','1']==net['PM','TXO'] and net['J4','RX']=='RXE'==net['R31','1'] and net['R31','2']==net['PM','RX1'],net
    assert net['J8','X4']==net['R44','1'] and net['R44','2']==net['J7','X4'] and net['J8','X5']==net['R45','1'] and net['R45','2']==net['J7','X5']
    print('XIAO: 基板、プログラム、表が一致',want)
def hole(o,ref,nm): return next((x,y) for r,n,x,y,_ in o.pins if r==ref and n==nm)
def T(x,y,t,sz=3,an='start',f='#111',b=False): return f'<text x="{x:.2f}" y="{y+sz*.36:.2f}" font-size="{sz}" text-anchor="{an}" fill="{f}"'+(' font-weight="bold"' if b else '')+f'>{t}</text>'
def chip(x,y,k,c): return f'<circle cx="{x}" cy="{y}" r="2.7" fill="#fff" stroke="{c}" stroke-width=".7"/>'+T(x,y,k,3.4,'middle',c,True)
def board(x,y,k,back=False):
    "XIAO本体。左上x,y、倍率k、USBが下"
    w,h=17.8*k,21*k; p=2.54*k; y0=y+(h-6*p)/2; s=f'<rect x="{x}" y="{y}" width="{w}" height="{h}" rx="{1.6*k}" fill="#26332d"/>'; P={}
    uy=y+h-(-.02 if back else 5.8*k)
    s+=f'<rect x="{x+w/2-4.3*k}" y="{uy}" width="{8.6*k}" height="{y+h+1.5*k-uy}" rx="{.5*k}" fill="#c9cdd3" stroke="#777" stroke-width=".4"/>'+T(x+w/2,y+h+1.5*k+2.4,'USBの口（下）',3,'middle')
    a,b=(RT,LF) if back else (LF,RT)
    for i in range(7):
        yy=y0+(6-i)*p
        for nm,xx,an,tx in((a[i],x+1.1*k,'start',x+2.4*k),(b[i],x+w-1.1*k,'end',x+w-2.4*k)):
            P[nm]=(x if xx<x+w/2 else x+w,yy); use=nm in [q[4] for q in W]
            s+=f'<circle cx="{xx}" cy="{yy}" r="{.75*k}" fill="{"#f2c14e" if use else "#8b8f8c"}"/><circle cx="{xx}" cy="{yy}" r="{.35*k}" fill="#fff"/>'
            t={'5V':'VUSB'}.get(nm,nm) if back else nm
            s+=T(tx,yy,t,1.35*k,an,'#fff' if use else '#9fb0a8',use)
    if not back:
        s+=f'<rect x="{x+w/2-3.6*k}" y="{y+5.2*k}" width="{7.2*k}" height="{8*k}" fill="#e3e6e8" stroke="#888" stroke-width=".3"/>'+T(x+w/2,y+9.2*k,'金属のふた',1.25*k,'middle')
        s+=f'<circle cx="{x+w/2}" cy="{y+2.4*k}" r="{1.1*k}" fill="#e8c56a" stroke="#fff" stroke-width=".4"/>'
        for q,t in((-2.9,'R'),(2.9,'B')): s+=f'<rect x="{x+w/2+(q-.85)*k}" y="{y+1.5*k}" width="{1.7*k}" height="{1.6*k}" fill="#777"/>'
    return s,P
def fig(o):
    # 基板の右端の窓: 32〜36列、12〜26段
    u=5.2; C0,C1,R0,R1=32,36,13,26; X=lambda c:36+(c-C0)*u; Y=lambda r:24+(R1-r)*u
    s=f'<path d="M{X(C0-.5)} {Y(R1+.5)}H{X(C1+.7)}V{Y(R0-.5)}H{X(C0-.5)}" fill="#eef5ef" stroke="none"/><path d="M{X(C1+.7)} {Y(R1+.5)}V{Y(R0-.5)}" stroke="#7a9a85" stroke-width=".9" fill="none"/>'
    for c in range(C0,C1+1):
        for r in range(R0,R1+1): s+=f'<circle cx="{X(c)}" cy="{Y(r)}" r=".9" fill="#fff" stroke="#bbb" stroke-width=".25"/>'
    H={r:[hole(o,r,n) for q,n in ((w[2],w[3]) for w in W) if q==r] for r in('J4','J8')}; J7=[(x,y) for r,n,x,y,_ in o.pins if r=='J7']
    assert all(C0<=x<=C1 and R0<=y<=R1 for q in(*H.values(),J7) for x,y in q)
    for q,f,d in((H['J4'],'#d3dcd7',''),(H['J8'],'#d3dcd7',''),(J7,'none',' stroke-dasharray="1"')):
        x0,x1=min(x for x,_ in q),max(x for x,_ in q); y0,y1=min(y for _,y in q),max(y for _,y in q)
        s+=f'<rect x="{X(x0-.45)}" y="{Y(y1+.45)}" width="{u*(x1-x0+.9)}" height="{u*(y1-y0+.9)}" fill="{f}" stroke="{"#333" if f!="none" else "#999"}" stroke-width=".4"{d}/>'
    lx=X(C0-.7); s+=T(lx,Y(sum(y for _,y in J7)/len(J7))-1.6,'J7（メーター用、',2.8,'end','#777')+T(lx,Y(sum(y for _,y in J7)/len(J7))+1.6,'ここでは使わない）',2.8,'end','#777')
    s+=T(2,8,'CDI基板の右端（J8とJ4）',3.4,b=True)+T(2,12.2,'表から見た図。数字は列',2.8)
    for c in range(C0,C1+1): s+=T(X(c),Y(R0-1),c,2.4,'middle','#555')
    s+=T(X(C1+.7)+1.2,Y(R0-1),'基板の右のふち',2.6,'start','#555')
    bx,P=board(124,40,2.4); path={}; mid={}; ex=X(C1+.7)
    # 右へ出す。基板の縦の順のまま折るので、線どうしの重なりは表の図のとおり最小
    top={'カ':(ex+13,8,186),'オ':(ex+9,13.5,180),'エ':(ex+26,19,174)}
    for k,_,ref,nm,d,cn,c in W:
        hx,hy=hole(o,ref,nm); a=(X(hx),Y(hy)); e=P[d]
        if k in'アイウ':
            l=ex+{'ア':8,'イ':14,'ウ':20}[k]; p=[a,(l,a[1]),(l,e[1]),e]; mid[k]=(ex+{'ア':33,'イ':38,'ウ':43}[k],e[1])
        else:
            l,t,r=top[k]; p=[a,(l,a[1]),(l,t),(r,t),(r,e[1]),e]; mid[k]=({'エ':120,'カ':104,'オ':112}[k],t)
        path[k]=(p,c)
    for k in 'オカエウイア':
        p,c=path[k]; q=' '.join(f'{x:.2f},{y:.2f}' for x,y in p); ds=' stroke-dasharray="2.6 1.4"' if k in 'オカ' else ''
        s+=f'<polyline points="{q}" fill="none" stroke="#fff" stroke-width="2.6"/><polyline points="{q}" fill="none" stroke="{c}" stroke-width="1.15" stroke-linejoin="round"{ds}/>'
    for k,_,ref,nm,d,cn,c in W:
        hx,hy=hole(o,ref,nm); s+=f'<circle cx="{X(hx)}" cy="{Y(hy)}" r="1.15" fill="{c}"/>'+T(lx,Y(hy),f'<tspan font-weight="bold">{ref} {nm}</tspan>　{hx}-{hy}',3.2,'end')
    # アンテナ
    s+='<path d="M145.4 45.8 C145.4 36 138 37 138 30" fill="none" stroke="#fff" stroke-width="2"/><path d="M145.4 45.8 C145.4 36 138 37 138 30" fill="none" stroke="#444" stroke-width=".9"/><rect x="112" y="24.5" width="32" height="6.5" rx="1" fill="#3a3a3a"/>'+T(128,27.7,'付属のアンテナ',3,'middle','#fff')+T(147,33.2,'丸い金具をはめる',2.7)
    s+=bx+'<circle cx="145.4" cy="45.8" r="2.1" fill="#d8a93a" stroke="#fff" stroke-width=".4"/>'
    dy=P['5V'][1]; s+=f'<rect x="103" y="{dy-2}" width="10" height="4" fill="#444"/><rect x="110" y="{dy-2}" width="1.7" height="4" fill="#fff"/>'+T(108,dy+5,'PG2010',3,'middle',b=True)+T(108,dy+8.8,'帯はXIAOの側',3,'middle')
    for k,*_,c in W: s+=chip(*mid[k],k,c)
    s+=T(145.4,102.5,'XIAO ESP32C3（部品の面が上）',3.2,'middle',b=True)
    return f'<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 3 190 102" width="190mm" height="102mm" font-family="IPAGothic">{s}</svg>'
def backfig():
    s,_=board(2,4,2.3,True); return f'<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 2 45 58" width="45mm" height="58mm" font-family="IPAGothic">{s}</svg>'
def rows(o,back=True):
    h='<tr><th>線</th><th>CDI基板</th><th>穴</th><th>XIAO</th>'+('<th>裏の印字</th>' if back else '')+'<th>役目</th><th>色の例</th></tr>'
    for k,use,ref,nm,d,cn,c in W:
        x,y=hole(o,ref,nm); m='（メーターを付けるときだけ）' if ref=='J8' else ''
        h+=f'<tr><td style="color:{c};font-weight:bold">{k}</td><td>{ref} の {nm}</td><td>{x}-{y}</td><td><b>{d}</b></td>'+(f'<td>{"VUSB" if d=="5V" else d}</td>' if back else '')+f'<td>{use}{"。途中にPG2010を1本" if k=="ア" else ""}{m}</td><td>{cn}</td></tr>'
    return h
USB='''<div class=w><b>XIAOにUSBを挿すとき</b><p>一番確実なのは、<b>J4とJ8の線を抜いてから</b>USBを挿すことです。プログラムを書くのは、基板につなぐ前に済ませます。</p>
<p>つないだまま挿してよいのは、3つとも当てはまるときだけです。</p><ul><li>アの線にダイオードが入っている</li><li>CDI基板に12Vが来ている</li><li>点火コイルで火花を飛ばしていない（エンジンも止まっている）</li></ul>
<p>ダイオードがないと、USBの5VとCDIの5Vがじかにぶつかります。メーカーの資料でも、外から5Vを入れるときはダイオードを入れることになっています。</p><p>12Vを切ってPro MicroのUSBだけを挿すときも、XIAOの線は抜いておきます。</p></div>'''
STEP='''<li><b>TXの電圧を先に測る。</b>12Vも点火コイルもつながず、Pro MicroのUSBだけを挿して、J4のTXとGNDの間が約3V。<b>3.6Vを超えたらXIAOをつながない</b>（XIAOの足は3.3V用）。測ったらUSBを抜く。</li>
<li><b>アンテナを先に付ける。</b>付属品です。丸い金具を真上から押して、カチッとはめる。</li>
<li><b>アの線にダイオードを入れる。</b>PG2010は10本入りで、基板に使うのは7本。余りの1本を使います。帯をXIAOの側にして、継ぎ目ごとビニールテープで巻く。</li>
<li><b>XIAOの側ははんだ付け、基板の側はソケットに挿す。</b>基板用の0.65mmの線で足ります。車体に付けるときは、抜けないように基板の側もはんだ付けか接着で固める。</li>
<li>XIAOの3V3、BAT、色の薄い足には何もつながない。裏はビニールテープで隠す。</li>'''
def page(o):
    verify(o)
    return f'''<h2>段階5 Bluetooth基板（XIAO ESP32C3）のつなぎ方</h2><p>スマホとつなぐための基板です。火花を試すだけなら要りません。<b>USBの口を下、金属のふたが見える面を上</b>に置くと、この図と同じ向きです。基板の外の線なので、番号の代わりにア〜カと呼びます。点線のオとカは、メーターを付けるときだけです。</p>
{fig(o)}
<div class=side style="margin-top:1mm"><div style="flex:1"><table>{rows(o)}</table><p style="font-size:8.6pt">色は例です。手元の色で構いませんが、250Vの線と間違えないよう赤は避けます。TXとRXは名前が入れ替わります（TXはD7、RXはD6）。</p><ol style="font-size:8.9pt">{STEP}</ol></div>
<div style="flex:0 0 46mm;text-align:center;font-size:8.4pt">{backfig()}<b>裏から見た足の名前</b><br>足の名前の印字は裏にあります。5Vは「VUSB」と書いてあります。</div></div>
{USB}<p><b>置き場所:</b> アンテナは平らに貼り、金属の板から離します。L1、C9、D2、D3、SCR1と、点火コイルへ行く線からも離します。</p>'''
