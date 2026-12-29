"""新しい配置のための部品の一覧(回路とネットは今までのparts_geo/extのまま)。配置と配線を同時に最適化するpr.cppへ渡す"""
import sys,itertools; sys.path.insert(0,__import__('os').path.dirname(__import__('os').path.abspath(__file__)))
from parts_geo import F,M,W,H,MISSING,HVN
from ext import M2
P={p['ref']:p for p in F+M+M2}
# LED1のGND側は、近くのGNDのまとまりにつなぐ(回路は同じGND)
P['LED1']['pins']=[(a,x,y,'GNDL' if n=='GNDS' else n) for a,x,y,n in P['LED1']['pins']]
COLS=[('R3','R4'),('R33','R35'),('R34','R36'),('R37','R38'),('R11','R12')]
DIVS=[r for c in COLS for r in c]
UN=[[COLS[0]],[COLS[1],COLS[2]],[COLS[3]],[COLS[4]]]
def divvar():
    out=[]
    for p in itertools.permutations(range(4)): out.append([c for i in p for c in UN[i]])
    return out
DV=divvar()
def divpins(v):
    o=[]
    for i,(a,b) in enumerate(DV[v]):
        pa,pb=P[a]['pins'],P[b]['pins']; o+=[(a+'.1',i,9,pa[0][3]),(a+'.2',i,5,pa[1][3]),(b+'.1',i,4,pb[0][3]),(b+'.2',i,0,pb[1][3])]
    return o
PARTS=[]
for r,p in P.items():
    if r in DIVS: continue
    vs=[(p['pins'],p.get('bodies') or [p['body']])]
    if 'alt' in p: vs.append((p['alt']['pins'],[p['alt']['body']]))
    if r=='PM': vs=[(p['pins'],p['bodies'])]
    PARTS.append((r,p['kind'],p.get('low',0),vs))
PARTS.append(('DIV','DIV',1,[(divpins(v),[(-.5,-.35,4.5,9.35)]) for v in range(24)]))
if __name__=='__main__':
    out='prob.txt'
    if len(sys.argv)>2: keep=set(open(sys.argv[2]).read().split()); PARTS=[q for q in PARTS if q[0] in keep]; out=sys.argv[1]
    nets=[];idx={}
    def ni(n):
        if n not in idx: idx[n]=len(nets); nets.append(n)
        return idx[n]
    for r,k,l,vs in PARTS:
        for _,_,_,n in vs[0][0]: ni(n)
    wt=dict(SW=2.5,G=2,FB=2.5,FBV=1.5,CT=2,SG=1.5,ES=1.6,VP=1.2,GNDP=1.6,GNDU=1.1,GNDL=.8,GNDS=1.6,DRN=3,X=2.5,HV=1.3,COIL=1.5,BATT=1.3)
    jc=dict(SW=90,G=90,FB=90,GNDP=120,DRN=300,X=300,HV=300,COIL=300,M34=300,M37=300,MLED=300,M1112=300,CT=60,SG=50,ES=60,FBV=35,BATT=60,VP=40,GNDS=260,GNDU=50,GNDL=25,P5=22,VCC=22)
    ok={frozenset(('DRN','X'))}|{frozenset(q) for q in itertools.combinations(('M34','M37','M1112','MLED'),2)}
    o=[str(len(nets))]
    for n in nets:
        nc=n.startswith('nc_'); o.append(f"{n} {0 if nc else wt.get(n,1)} {jc.get(n,20)} {int(n in HVN)} {int(n in('GNDS','GNDU','GNDL'))}")
    pr=[(idx[a],idx[b]) for a in nets for b in nets if frozenset((a,b)) in ok]; o.append(str(len(pr))); o+=[f'{a} {b}' for a,b in pr]
    o.append(str(len(PARTS)))
    for r,k,l,vs in PARTS:
        o.append(f'{r} {k} {l} {len(vs)}')
        for pins,bs in vs:
            o.append(f'{len(pins)} {len(bs)}'); o+=[f'{x} {y} {ni(n)}' for _,x,y,n in pins]; o+=[' '.join(map(str,b)) for b in bs]
    pi={r:(i,{a:j for j,(a,*_) in enumerate(vs[0][0])}) for i,(r,k,l,vs) in enumerate(PARTS)}
    PR=[('C1.+','R1.1',2.5),('C1.−','Q1.S',2.5),('R1.2','L1.a',1),('L1.b','Q1.D',1),('C5.1','U1.6',1.5),('C5.2','U1.4',1),('C8.1','U1.5',2),('C8.2','U1.4',1),('R5.1','U1.5',1.5),('C6a.1','U1.3',1.2),('C6b.1','U1.3',1.2),('C6a.2','U1.4',1),
     ('C10.1','SCR1.G',1.2),('R8.1','SCR1.G',.8),('C10.2','SCR1.K',1),('D4.K','Q1.G',1),('Q2.E','Q1.G',1.5),('Q2.C','Q1.S',1),('D4.A','U1.2',.5),('R2.1','U1.2',.6),('C16.1','PM.VCC',1.2),('C4.1','U2.OUT',1.5),('C3.+','U2.OUT',.8),('C2.+','U2.IN',.8),('C11.1','PM.A0',1.2),('C12.1','PM.A1',.8),('C13.1','Q4.B',.8),('C14.1','Q5.B',.8),
     ('C7a.1','Q1.D',3),('C7b.1','Q1.D',1),('D1.A','Q1.S',3),('D1.K','C7a.2',3),('D2.A','C7a.2',1),('D2.K','C9.1',.7),('SCR1.A','C9.1',1.2),('SCR1.K','J2.GND',1.2),('C9.2','J2.コイル',1),('D3.A','C9.2',.8),('C17a.1','C17b.1',.4),('C17a.1','D11.A',.4),('C15.1','PM.5',.5),
     ('J8.X4','J4.RX',.6),('LED1.A','DIV.R35.2',1.2)]
    PR=[q for q in PR if q[0].split('.')[0] in pi and q[1].split('.')[0] in pi]; o.append(str(len(PR)))
    for a,b,w in PR:
        ra,pa=a.split('.',1); rb,pb=b.split('.',1); o.append(f'{pi[ra][0]} {pi[ra][1][pa]} {pi[rb][0]} {pi[rb][1][pb]} {w}')
    # 離す組: 小さい信号 と 大電流・高圧の振れる所
    qs=['R5','C8','VR1','C6a','Q4','Q5','C13','C14','C11','R13']; nz=['Q1.D','L1.b','SCR1.A','J2.コイル','D3.A']
    RP=[(a,b,7) for a in qs for b in nz if a in pi and b.split('.')[0] in pi]; o.append(str(len(RP)))
    for a,b,d in RP: rb,pb=b.split('.',1); o.append(f'{pi[a][0]} {pi[rb][0]} {pi[rb][1][pb]} {d}')
    # まとまり
    GR=[['J1','D8','C1','C2','U2','C3','C4','D9','Z1','Z2'],['U1','C5','C6a','C6b','C8','R5','VR1','R2','D4','Q2','R1','D5','D10'],['R16','R17','D6','C13','R18','Q4','R19'],['R20','R21','D7','C14','R22','R23','Q5','R24'],['J4','J8','R28','R29','R30','R31'],['J5','R25','R26','R27','C15'],['SCR1','C10','R8','R7','Q3','R9','R10'],['SW2','R40','C17a','C17b','R41','D11'],['J7','R43','R44','R45'],['R14','R15','C12'],['R13','C11','TP1']]
    GR=[g for g in ([r for r in g if r in pi] for g in GR) if len(g)>1]; o.append(str(len(GR)))
    for g in GR: o.append(str(len(g))+' '+' '.join(str(pi[r][0]) for r in g))
    open(out,'w').write('\n'.join(o)+'\n'); print(len(nets),len(PARTS))
