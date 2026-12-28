# 座標: 列c=1..36(左→右), 行r=1..27(下→上)。部品面から見た向き。単位は穴(2.54mm)
W,H=36,27
MISSING={(1,1),(2,1),(1,2),(36,1),(35,1),(36,2),(1,27),(2,27),(1,26),(36,27),(35,27),(36,26)}
HVN={'DRN','X','HV','M34','M1112','M37','MLED','COIL'}
def R2(n,a,b,val): # 低圧の抵抗: 横置きか立て置き
    return dict(ref=n,val=val,kind='R',pins=[('1',0,0,a),('2',4,0,b)],body=(-.3,-.5,4.3,.5),alt=dict(pins=[('1',0,0,a),('2',1,0,b)],body=(-.5,-.5,1.45,.5)),low=1)
def C1p(n,a,b,val,big=0):
    t=.65 if big else .5
    return dict(ref=n,val=val,kind='C',pins=[('1',0,0,a),('2',1,0,b)],body=(-.6,-t,1.6,t),low=1)
def D5(n,a,k,val,span=5): # 1=アノード 2=カソード(帯)
    h=.72 if span==5 else .55
    return dict(ref=n,val=val,kind='D',pins=[('A',0,0,a),('K',span,0,k)],body=(-.3,-h,span+.3,h),low=1)
def Q92(n,e,c,b,val): return dict(ref=n,val=val,kind='T92',pins=[('E',0,0,e),('C',1,0,c),('B',2,0,b)],body=(-.35,-.6,2.35,.95),low=0)
def SOCK(n,names,nets): return dict(ref=n,val='',kind='SOCK',pins=[(a,i,0,b) for i,(a,b) in enumerate(zip(names,nets))],body=(-.5,-.5,len(nets)-.5,.5),low=0)
def TP(n,net): return dict(ref=n,val='',kind='TP',pins=[('a',0,0,net),('b',1,0,net)],body=(-.4,-.45,1.4,.45),low=0)
def TERM(n,names,nets): return dict(ref=n,val='',kind='TERM',pins=[(names[0],0,0,nets[0]),(names[1],2,0,nets[1])],body=(-1.05,-1.7,3.05,1.7),low=0)
def SIC(n,k,a): return dict(ref=n,val='PCDP05120G1',kind='T220',pins=[('K',0,0,k),('A',2,0,a)],body=(-1.1,-.83,3.1,1.15),low=0) # 印字面を手前にして左がカソード。背中の金属板もカソード
def at(p,c,r,rot=0): p=dict(p); p['fix']=(c,r,rot); return p
def rotp(x,y,k):
    for _ in range(k): x,y=-y,x
    return x,y
F=[]  # 固定(高圧と大物)
F.append(at(dict(ref='Q1',val='TK10A60D',kind='FET',pins=[('S',0,0,'GNDP'),('D',1,2,'DRN'),('G',2,0,'G')],body=(-1.1,-9.0,3.1,.75),low=0),6,9))
F[-1]['bodies']=[(-1.1,-1.06,3.1,.7),(-2.94,-8.93,4.94,-1.06),(.7,.7,1.3,2.3)]
F.append(at(dict(ref='L1',val='100µH 9A',kind='L',pins=[('a',4,0,'SW'),('b',0,0,'DRN')],body=(-.17,-4.92,4.17,4.92),low=0),10,14))
F.append(at(C1p('C7a','DRN','X','1µF 50V',1),7,13,1)); F.append(at(C1p('C7b','DRN','X','1µF 50V',1),5,13,1))
F.append(at(D5('D1','GNDP','X','PG2010'),3,9,1)); F.append(at(SIC('D2','HV','X'),6,18,3))
F.append(at(dict(ref='C9',val='1µF 450V',kind='FILM',pins=[('1',0,0,'HV'),('2',8,0,'COIL')],body=(-.53,-2.76,8.53,2.76),low=0),3,24))
F.append(at(dict(ref='SCR1',val='8P4SMA',kind='SCR',pins=[('K',0,0,'GNDS'),('A',1,-2,'HV'),('G',2,0,'SG')],body=(-1.1,-.75,3.1,1.05),low=0),17,22))
F[-1]['bodies']=[(-1.1,-.75,3.1,1.05),(.7,-2.3,1.3,-.75)]
F.append(at(SIC('D3','GNDS','COIL'),13,24,1))
def R1M(n,a,b): return dict(ref=n,val='1MΩ',kind='R',pins=[('1',0,0,a),('2',4,0,b)],body=(-.3,-.48,4.3,.48),low=1)
F.append(at(R1M('R32','COIL','GNDS'),15,27,3))
F.append(at(TERM('J2',['コイル','GND'],['COIL','GNDS']),19,26))
F.append(at(dict(ref='TP_HV',val='',kind='TP',pins=[('a',0,0,'HV'),('b',2,0,'HV')],body=(-.4,-.45,2.4,.45),low=0),9,20))
F.append(at(TP('TP_COIL','COIL'),16,27))
for i,(a,b,m,lo) in enumerate([('R3','R4','M34','FB'),('R33','R35','MLED','LEDA'),('R34','R36','MLED','LEDA'),('R37','R38','M37','TP2'),('R11','R12','M1112','VCAP')]):
    F.append(at(R1M(a,'HV',m),19+i,20,3)); F.append(at(R1M(b,m,lo),19+i,15,3))
PL=[('TXO','TX'),('RX1','RX'),('GND','GNDL'),('GND','GNDL'),('2',None),('3',None),('4','D4'),('5','D5'),('6','D6'),('7','D7'),('8',None),('9','GATE')]
PR=[('RAW',None),('GND','GNDL'),('RST',None),('VCC','VCC'),('A3',None),('A2',None),('A1','VBAT'),('A0','VCAP'),('15',None),('14',None),('16',None),('10','HVOFF')]
F.append(at(dict(ref='PM',val='Pro Micro',kind='PM',pins=[(n,0,-i,t or 'nc_PML%d'%i) for i,(n,t) in enumerate(PL)]+[(n,6,-i,t or 'nc_PMR%d'%i) for i,(n,t) in enumerate(PR)],body=(-.5,-11.7,6.5,.9),low=0),29,26))
F[-1]['bodies']=[(-.5,-11.5,.5,.5),(5.5,-11.5,6.5,.5)]
# 手で引く高圧の線(裏の裸線)
HVW={'DRN':[[(7,11),(7,13)],[(5,13),(10,13)],[(10,13),(10,14)]],
 'X':[[(3,14),(7,14)],[(6,14),(6,16)]],
 'HV':[[(3,20),(23,20)],[(3,20),(3,24)],[(6,18),(6,20)]],
 'COIL':[[(11,24),(11,27)],[(11,27),(19,27)],[(19,27),(19,26)],[(13,26),(13,27)]],
 'M34':[[(19,16),(19,15)]],'M37':[[(22,16),(22,15)]],'M1112':[[(23,16),(23,15)]],'MLED':[[(20,16),(21,16)],[(20,16),(20,15)],[(20,15),(21,15)]],
 'GNDS':[[(13,24),(13,22)],[(13,22),(17,22)],[(15,22),(15,23)],[(17,22),(17,24)],[(17,24),(21,24)],[(21,24),(21,26)]]}
M=[] # 自動で置く
k10,k1,h=('10kΩ','1kΩ','100Ω')
M+= [TERM('J1',['+12V','GND'],['BATT','GNDP']),D5('D8','BATT','VP','SB340LS'),
 dict(ref='C1',val='470µF 35V',kind='EL',pins=[('+',0,0,'VP'),('−',2,0,'GNDP')],body=(-.97,-1.97,2.97,1.97),low=0),
 dict(ref='C2',val='100µF 35V',kind='EL',pins=[('+',0,0,'VP'),('−',1,0,'GNDP')],body=(-.74,-1.24,1.74,1.24),low=0),
 dict(ref='C3',val='100µF 35V',kind='EL',pins=[('+',0,0,'P5'),('−',1,0,'GNDP')],body=(-.74,-1.24,1.74,1.24),low=0),
 dict(ref='U2',val='L7805CV',kind='T220',pins=[('IN',0,0,'VP'),('GND',1,0,'GNDP'),('OUT',2,0,'P5')],body=(-1.05,-.75,3.05,1.05),low=0),
 dict(ref='R1',val='0.1Ω 3W',kind='R3W',pins=[('1',0,0,'VP'),('2',7,0,'SW')],body=(-.3,-1.1,7.3,1.1),low=0),
 dict(ref='U1',val='NJM2360AD',kind='DIP',pins=[('1',0,3,'VP'),('2',0,2,'ES'),('3',0,1,'CT'),('4',0,0,'GNDU'),('5',3,0,'FB'),('6',3,1,'VP'),('7',3,2,'SW'),('8',3,3,'VP')],body=(-.5,-.5,3.5,3.5),low=0),
 dict(ref='VR1',val='10kΩ 多回転',kind='VR',pins=[('1',0,0,'FBV'),('2',3,1,'GNDU'),('2*',3,-1,'GNDU'),('3',5,0,'GNDU')],body=(-1.2,-1.0,8.4,1.45),low=0,draw=(-1.2,-1.0,6.7,1.45)),
 C1p('C4','P5','GNDP','0.1µF'),C1p('C5','VP','GNDU','1µF 50V',1),C1p('C6a','CT','GNDU','1000pF'),C1p('C6b','CT','GNDU','1000pF'),C1p('C8','FB','GNDU','1000pF'),
 D5('D9','P5','VCC','1S4',4),D5('Z2','GNDP','ZZ','P4KE6.8A',4),D5('Z1','ZZ','BATT','P4KE15A',4),
 R2('R2','ES','GNDU',k1),D5('D4','ES','G','PG2010'),Q92('Q2','G','GNDP','ES','2SA1015'),
 R2('R5','FB','FBV',k10),D5('D5','HVOFF','FB','PG2010'),D5('D10','F','FB','PG2010'),R2('R6','P5','HVOFF',k10),R2('R42','HVOFF','SWC',k1),
 dict(ref='SW1',val='充電スイッチ',kind='SS',pins=[('OFF',0,0,'nc_SW1'),('共通',1,0,'SWC'),('ON',2,0,'GNDL')],body=(-.7,-.8,2.7,.8),low=0),
 dict(ref='SW2',val='点火ボタン',kind='TACT',pins=[('a',0,0,'P5'),('x',3,0,'nc_SW2a'),('y',0,2,'nc_SW2b'),('b',3,2,'FS')],body=(-.3,-.3,3.3,2.3),low=0),
 R2('R40','FS','F',h),C1p('C17a','F','GNDL','1µF 50V',1),C1p('C17b','F','GNDL','1µF 50V',1),R2('R41','F','GNDL',k10),D5('D11','F','GATE','PG2010'),
 R2('R9','GATE','Q3B',k1),R2('R10','GATE','GNDL',k10),Q92('Q3','Q3E','P5','Q3B','2SC1815'),R2('R7','Q3E','SG',h),R2('R8','SG','GNDS',k1),C1p('C10','SG','GNDS','0.1µF'),
 dict(ref='LED1',val='赤LED',kind='LED',pins=[('A',0,0,'LEDA'),('K',1,0,'GNDS')],body=(-.75,-1.2,1.75,1.2),low=0),
 R2('R13','VCAP','GNDL',k10),C1p('C11','VCAP','GNDL','1000pF'),R2('R39','TP2','GNDL',k10),TP('TP1','VCAP'),TP('TP2','TP2'),TP('TPG','GNDL'),
 R2('R14','VP','VBAT',k10),R2('R15','VBAT','GNDL',k1),C1p('C12','VBAT','GNDL','0.1µF'),C1p('C16','VCC','GNDL','0.1µF'),
 TERM('J3',['信号','GND'],['PU','GNDL']),
 R2('R16','PU','PAB',k10),R2('R17','PU','PAB',k10),D5('D6','GNDL','PAB','PG2010'),C1p('C13','PAB','GNDL','1000pF'),R2('R18','PAB','GNDL','1MΩ'),Q92('Q4','GNDL','PAO','PAB','2SC1815'),R2('R19','VCC','PAO',k10),
 R2('R20','PU','PBB',k10),R2('R21','PU','PBB',k10),D5('D7','GNDL','PBB','PG2010'),C1p('C14','PBB','GNDL','1000pF'),R2('R22','VCC','R2223',k10),R2('R23','R2223','PBB',k10),Q92('Q5','GNDL','PBO','PBB','2SC1815'),R2('R24','VCC','PBO',k10),
 SOCK('J6',['A','B','D4','D7'],['PAO','PBO','D4','D7']),
 SOCK('J5',['STOP','MAP','GND'],['STOP','MAP','GNDL']),R2('R25','STOP','D5',k10),R2('R26','VCC','D5',k10),C1p('C15','D5','GNDL','0.1µF'),R2('R27','MAP','D6',k1),
 SOCK('J4',['5V','GND','TX','RX'],['P5','GNDL','TX33','RXE']),R2('R28','TX','TX33',k1),R2('R29','TX33','R2930',k1),R2('R30','R2930','GNDL',k1),R2('R31','RXE','RX',k1)]
