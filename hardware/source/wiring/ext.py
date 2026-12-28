"""メーター用のつなぎ口。元の部品100個と線1〜121には触らず、あとから足す"""
from parts_geo import *
import layout
from layout import refresh
def RV(n,a,b,val): return dict(ref=n,val=val,kind='R',pins=[('1',0,0,a),('2',4,0,b)],body=(-.3,-.5,4.3,.5),alt=dict(pins=[('1',0,0,a),('2',1,0,b)],body=(-.5,-.5,1.2,.5)),low=1)
M2=[RV('R43','TX33','MCDI','10kΩ'),RV('R44','X4','MX4','1kΩ'),RV('R45','X5','MX5','1kΩ'),
 SOCK('J7',['X5','X4','CDI','GND'],['MX5','MX4','MCDI','GNDL']),SOCK('J8',['X5','X4'],['X5','X4'])]
POS={'R43':(26,27,2,True),'R45':(26,26,2,True),'R44':(34,27,3,False),'J7':(36,15,1,False),'J8':(26,25,0,False)}
B=lambda a,b:('b',a,b); J=lambda a,b:('j',a,b,[a,b])
# 番号, ネット, 線
NEW=[(122,'TX33',B((26,27),(27,27))),(123,'X5',B((26,25),(26,26))),(124,'X4',J((27,25),(34,27))),(125,'MX4',J((34,23),(36,16))),(126,'MCDI',J((25,27),(36,17))),(127,'MX5',J((25,26),(36,15))),(128,'GNDL',J((36,18),(36,21)))]
def add(o):
    for p in M2: o.parts[p['ref']]=(p,*POS[p['ref']]); layout.STAGE[p['ref']]=5
    refresh(o)
    for _,n,e in NEW: o.E[n].append(e)
    return [(i,'GND' if n.startswith('GND') else n,e[0],[e[1],e[2]],[e[1],e[2]]) for i,n,e in NEW]
if __name__=='__main__':
    from layout import *
    o=build(load('final.txt')); check(o); add(o); check(o)
