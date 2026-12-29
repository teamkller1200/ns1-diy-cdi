"""照合: layout.checkを使い、Pro Microの場所だけ新しい位置に合わせる。大電流の輪の長さなども測る"""
import inspect,re
from load2 import *
src=inspect.getsource(layout.check)
a="if ref!='PM' and not low and min(b[2],34.5)-max(b[0],29.5)>0 and min(b[3],27)-max(b[1],14.5)>.05"
assert a in src
src=src.replace('def check(','def check2(').replace(a,"if ref!='PM' and not low and min(b[2],PMB[2])-max(b[0],PMB[0])>.02 and min(b[3],PMB[3])-max(b[1],PMB[1])>.02").replace('    err=[]\n',"    err=[]\n    q=[t for t in o.pins if t[0]=='PM']; PMB=(min(t[2] for t in q)-.5,min(t[3] for t in q)-.5,max(t[2] for t in q)+.5,max(t[3] for t in q)+.5)\n",1)
ns=dict(vars(layout)); exec(src,ns); check2=ns['check2']
def pin(o,r,n): return next((x,y) for a,b,x,y,_ in o.pins if a==r and b==n)
def loops(o):
    p=lambda s:pin(o,*s.rsplit('.',1)); d=lambda a,b:abs(p(a)[0]-p(b)[0])+abs(p(a)[1]-p(b)[1])
    def per(*q): return round(sum(d(a,b) for a,b in zip(q,q[1:]+q[:1]) if a.rsplit('.',1)[0]!=b.rsplit('.',1)[0])*2.54)
    return {'充電の輪(C1→R1→L1→Q1→C1)':per('C1.+','R1.1','R1.2','L1.a','L1.b','Q1.D','Q1.S','C1.−'),'切れた瞬間の輪(Q1→C7→D1→Q1)':per('Q1.D','C7a.1','C7a.2','D1.K','D1.A','Q1.S'),
     '高圧へ送る道(C7→D2→C9)':round((d('C7a.2','D2.A')+d('D2.K','C9.1'))*2.54),'放電の輪(C9→SCR1→J2→C9)':per('C9.1','SCR1.A','SCR1.K','J2.GND','J2.コイル','C9.2'),'ゲート(U1→Q2→Q1)':round((d('U1.2','Q2.B')+d('Q2.E','Q1.G'))*2.54),'見張り(U1の5番→DIV)':round(d('U1.5','R4.2')*2.54)}
def extra(o):
    "金属板と放熱器の間、電解コンデンサと放熱器の間(穴)"
    w=[]
    def bd(r,tab=False):
        p,c,rr,k,a=o.parts[r]; b=(p.get('bodies') or [p['body']])
        if tab: b0=b[0]; b=[(b0[0],b0[3]-.45,b0[2],b0[3])]
        return rects(dict(p,bodies=b),c,rr,k,a)
    g=lambda a,b:math.hypot(max(0,a[0]-b[2],b[0]-a[2]),max(0,a[1]-b[3],b[1]-a[3]))
    hs=bd('Q1')[1]
    for r in('D2','SCR1'): w.append(f'{r}の金属板と放熱器 {g(bd(r,True)[0],hs)*2.54:.1f}mm')
    for r in('C1','C2','C3','C9'): w.append(f'{r}と放熱器 {g(bd(r)[0],hs)*2.54:.1f}mm')
    return w
def full(o):
    e=check2(o); print(stats(o)); print(loops(o)); print(extra(o)); return e
if __name__=='__main__':
    for f in sys.argv[1:]:
        print('==',f); full(load2(f))
