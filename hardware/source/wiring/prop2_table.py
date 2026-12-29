import re
from collections import defaultdict
def table(o):
    g=defaultdict(list)
    for r,(p,c,q,k,a) in o.parts.items():
        if (p['kind']=='R' and a) or p['kind']=='C': g[(p['kind'],p['val'].replace('Ω',''))].append(r)
    nk=lambda r:(int(re.sub(r'\D','',r) or 0),r)
    row=lambda kd:'　'.join(f'<b>{v}</b>: {" ".join(sorted(rs,key=nk))}' for (k,v),rs in sorted(g.items(),key=lambda t:-len(t[1])) if k==kd)
    return f'<div class=pt style="font-size:9.5pt;color:#1f2933;line-height:1.6;margin-top:1mm">立てて付ける抵抗（丸が本体側）　{row("R")}<br>コンデンサ　{row("C")}<br>つなぎ口の足　{socks(o)}</div>'
def socks(o):
    out=[]
    for r in('J4','J5','J6','J7','J8'):
        q=[(x,y,n) for a,n,x,y,_ in o.pins if a==r]; hz=len({y for x,y,n in q})==1; q.sort(key=lambda t:t[0] if hz else -t[1]); out.append(f'<span style="white-space:nowrap"><b>{r}</b> {"左" if hz else "上"}から {" ".join(n for *_,n in q)}</span>')
    return '　'.join(out)
