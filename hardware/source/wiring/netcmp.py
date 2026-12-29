# 回路図の絵から取り出したつながり と 配線図のネットリスト を比べる
# 配線図のほうは、印刷する線のリスト(sheet.html)を読み、穴の導通だけからつながりを作る。先に sheet.py を動かす
import sys,os,re; _H=os.path.dirname(os.path.abspath(__file__)); os.chdir(_H+'/..'); sys.path[:0]=[_H+'/..',_H]
from collections import defaultdict
import netx; from parts_geo import F,M
from ext import M2
M=M+M2
fd=netx.fd
def nm(x):
    r=fd(x); return r
S=defaultdict(set)  # schematic: net-> pins
def add(net,ref,pin): S[net].add((ref,pin))
tag={}
def N(v):
    r=fd(v)
    if isinstance(r,str): return re.sub(r' \(.*\)','',r.replace('NET:',''))
    return r
cnt=0
for fi,k,L,A in netx.allp:
    ref=L.split()[0]; 
    if k=='Ic' and L.startswith('Pro'):
        for a,p in {'l0':'4','l1':'7','l2':'5','l3':'6','l4':'A0','l5':'A1','r0':'9','r1':'10','r2':'TXO','r3':'RX1','r4':'VCC','r5':'GND'}.items(): add(N(A[a]),'PM',p)
        d5=N(A['l2']); vcc=N(A['r4']); tx=N(A['r2'])
    elif k=='Ic' and ref=='U1':
        for a,ps in {'V+':'6','CT':'3','GND':'4','Ipk':'7','CS+CD':'18','ES':'2','FB':'5'}.items():
            for p in ps: add(N(A[a]),'U1',p)
    elif k=='Ic': [add(N(A[a]),'U2',a) for a in('IN','GND','OUT')]
    elif k=='NFet': add(N(A['source']),ref,'S');add(N(A['drain']),ref,'D');add(N(A['gate']),ref,'G')
    elif k.startswith('Bjt'): add(N(A['base']),ref,'B');add(N(A['collector']),ref,'C');add(N(A['emitter']),ref,'E')
    elif k=='SCR': add(N(A['start']),ref,'A');add(N(A['end']),ref,'K');add(N(A['gate']),ref,'G')
    elif k=='FuseIEEE': add(N(A['end']),'J1','+12V')
    elif k=='Transformer': add(N(A['p1']),'J2','コイル')
    elif k in('SparkGap',): pass
    else:
        a,b=N(A['start']),N(A['end'])
        if L.startswith('1k×2'): continue
        if ref=='1k×2並列': continue
        if '∥' in ref or ref in('C6','C7','C17'):
            rs=ref.split('∥') if '∥' in ref else [ref+'a',ref+'b']
            for r in rs: add(a,r,'1');add(b,r,'2')
        elif '+' in ref and ref[0]=='R':
            r1,r2=ref.split('+')[::-1] if ref=='R22+R23' else ref.split('+'); cnt+=1; m=f'mid{cnt}'; add(a,r1,'1');add(m,r1,'2');add(m,r2,'1');add(b,r2,'2')
        elif k in('Diode','Schottky','LED'): add(a,ref,'A');add(b,ref,'K')
        elif k=='Zener': add(a,ref,'K');add(b,ref,'A')   # 車体+側が帯(カソード)
        elif k.startswith('ResistorVar'): add(a,ref,'1');[add(b,ref,p) for p in('2','2*','3')]
        elif k in('Switch',): add(a,ref,'共通');add(b,ref,'ON')
        elif k=='Button': add(a,ref,'a');add(b,ref,'b')
        elif ref in('C1','C2','C3'): add(a,ref,'+');add(b,ref,'−')
        else: add(a,ref,'1');add(b,ref,'2')
# 図の中の文字で書いた部品
add(vcc,'R26','1');add(d5,'R26','2');add(d5,'C15','1');add('GND','C15','2');add(vcc,'C16','1');add('GND','C16','2')
def pin(r,p): return next(n for n,s in S.items() if (r,p) in s)
# 端子(図の端の名前)
for r,p,net in [('J3','信号',pin('R16','1')),('J6','A',pin('Q4','C')),('J6','B',pin('Q5','C')),('J6','D4',pin('PM','4')),('J6','D7',pin('PM','7')),('J5','STOP',pin('R25','2')),('J5','MAP',pin('R27','2')),('J4','TX',pin('R28','2')),('J4','RX',pin('R31','2')),('J7','CDI',pin('R43','2')),('J7','X4',pin('R44','2')),('J7','X5',pin('R45','2')),('J8','X4',pin('R44','1')),('J8','X5',pin('R45','1')),('J4','5V',pin('U2','OUT')),
  ('TP_HV','a',pin('C9','1')),('TP_HV','b',pin('C9','1')),('TP_COIL','a',pin('C9','2')),('TP_COIL','b',pin('C9','2')),('TP1','a',pin('PM','A0')),('TP1','b',pin('PM','A0')),('TP2','a',pin('R39','1')),('TP2','b',pin('R39','1'))]+[(j,'GND','GND') for j in('J1','J2','J3','J4','J5','J7')]+[('TPG','a','GND'),('TPG','b','GND')]: add(net,r,p)
from fin import final
os.chdir(_H); _o,_=final('final2.txt'); _t=open('sheet.html').read(); par={}
def f2(a):
    par.setdefault(a,a)
    while par[a]!=a: a=par[a]
    return a
_w=re.findall(r'<tr><td class=n style="color:[^"]*">(\d+)</td><td>([^<]*)</td><td>[^<]*</td>(<td)?',_t); assert [int(q[0]) for q in _w]==list(range(1,len(_w)+1))
for i,t,ins in _w:
    c=[tuple(map(int,q.split('-'))) for q in t.split(' → ')]
    for a,b in zip(c,c[1:]):
        if ins: par[f2(a)]=f2(b); continue
        assert a[0]==b[0] or a[1]==b[1]; m=max(abs(a[0]-b[0]),abs(a[1]-b[1]))
        for k in range(1,m+1): par[f2((a[0]+(b[0]-a[0])*k//m,a[1]+(b[1]-a[1])*k//m))]=f2(a)
g=defaultdict(set)
for r,a,x,y,n in _o.pins: g[f2((x,y))].add((r,a,n))
gnd=f2(next((x,y) for r,a,x,y,n in _o.pins if (r,a)==('J1','GND')))
B=defaultdict(set)
for k,q in g.items():
    for r,a,n in q:
        if n.startswith('nc_'): assert len(q)==1,q; continue
        B['GND' if k==gnd else k].add((r,a))
print('線のリスト',len(_w),'本から作った つながり',len(B),'組')
sym=lambda s:frozenset(s)
# 抵抗・コンデンサ・コイルは向きがないので、部品ごとに向きを合わせてから比べる
flip={r for r in {p['ref'] for p in F+M} if r[0] in 'RCL' and r not in('C1','C2','C3','LED1')}
def canon(D):
    own={}
    for n,s in D.items():
        for r,p in s: own.setdefault(r,{})[p]=n
    return own
A_,B_=canon(S),canon(B)
# ネットの対応を部品の足から作る(向きのある部品から決めて、残りを順に)
mp={};bad=[]
def link(a,b,why):
    if mp.get(a,b)!=b: bad.append((why,a,mp[a],b))
    mp.setdefault(a,b)
link('GND','GND','')
for r in B_:
    if r not in A_: bad.append(('回路図にない',r)); continue
    if r not in flip:
        if set(A_[r])!=set(B_[r]): bad.append(('足の名前',r,A_[r],B_[r]))
        for p in B_[r]:
            if p in A_[r]: link(A_[r][p],B_[r][p],f'{r}.{p}')
for r in A_:
    if r not in B_: bad.append(('配線図にない',r))
todo=[r for r in B_ if r in flip and r in A_]
for _ in range(20):
    rest=[]
    for r in todo:
        a=list(A_[r].values()); b=list(B_[r].values()); 
        if len(a)!=2 or len(b)!=2: bad.append(('足の数',r,a,b)); continue
        rv={v:k for k,v in mp.items()}
        done=False
        for i in range(2):
            if a[i] in mp:
                if mp[a[i]] in b:
                    j=b.index(mp[a[i]]); link(a[1-i],b[1-j],r); done=True
                else: bad.append((r,a[i],mp[a[i]],b)); done=True
                break
        if not done: rest.append(r)
    todo=rest
if todo: bad.append(('未対応',todo))
if len(set(mp.values()))!=len(mp): bad.append(('2つのネットが1つに',[k for k in mp if list(mp.values()).count(mp[k])>1]))
if set(mp.values())!=set(B): bad.append(('ネット数',set(B)-set(mp.values())))
print('部品',len(B_),'ネット',len(B),'足',sum(map(len,B.values()))); print('\n'.join(map(str,bad)) if bad else '回路図と配線図のネットリストは一致')
