#!/usr/bin/env python3
"""PCからUSBでCDIのカーブを読み書きする（要 pyserial）。

  python ns1_curve.py COM5 show                         3本のカーブと使用中の表示
  python ns1_curve.py COM5 write B --from A "5000-6000 +0.5" "11000-12000 -1.0"
                                                        Aをもとに変えたものをBに保存（1点±1.0度まで）
  python ns1_curve.py COM5 write B --all "10,10,...31個"  全部入れ替え（実測カーブを入れる時）
  python ns1_curve.py COM5 use B                        使うカーブを選ぶ

保存と切り替えは、エンジンが止まって2秒たってから。点火コイルで火花を飛ばしている間はUSBをつながない。
上限・下限・段差の検査はCDIの中でもう一度行われ、外れたものは保存されない。"""
import argparse, re, sys, time
N, STEP, NAMES = 31, 500, 'ABC'
ERR = {1:'命令の形', 2:'カーブの番号', 3:'上限か下限の外', 4:'段差が急', 5:'エンジンが動いているか、止まって2秒たっていない', 6:'照合の値が違う', 7:'仮置きがない', 8:'保存後の読み返しが違う', 9:'保存中', 10:'電圧が低い', 11:'知らない命令'}

def crc(b):
    c = 0xFFFF
    for x in b:
        c ^= x << 8
        for _ in range(8): c = (c << 1 ^ 0x1021) & 0xFFFF if c & 0x8000 else c << 1 & 0xFFFF
    return c
def chash(p): return '%04X' % crc(b''.join(v.to_bytes(2, 'little') for v in p))

class Cdi:
    def __init__(self, port): self.s, self.id, self.buf = port, 0, b''
    def ask(self, cmd, rest='', wait=1.5, tries=3):
        for _ in range(tries):
            self.id += 1; body = f'{cmd},{self.id}{rest}'.encode()
            self.s.write(b'$' + body + b'*%04X\n' % crc(body)); end = time.time() + wait
            while time.time() < end:
                self.buf += self.s.read(256)
                while b'\n' in self.buf:
                    l, self.buf = self.buf.split(b'\n', 1); m = re.search(rb'\$([^$*]*)\*([0-9A-F]{4})\s*$', l)
                    if not m or b'%04X' % crc(m[1]) != m[2]: continue
                    f = m[1].decode().split(',')
                    if f[0] in 'ACEI' and f[1] == str(self.id):
                        if f[0] == 'E': raise SystemExit(f'CDIが断りました: {ERR.get(int(f[2]), f[2])}' + (f'（{int(f[3])*STEP}回転）' if f[2] in '34' else ''))
                        return f
        raise SystemExit('CDIから返事がない')
    def info(self): return self.ask('I')
    def read(self, i):
        f = self.ask('R', f',{i}'); p = [int(x) for x in f[4:]]
        if len(p) != N or chash(p) != f[3]: raise SystemExit('読み取りが合わない')
        return p
    def write(self, i, p):
        if self.ask('W', f',{i},' + ','.join(map(str, p)))[2] != chash(p): raise SystemExit('送った中身が変わった')
        self.ask('K', f',{i},{chash(p)}', 4, 1)
        if self.read(i) != p: raise SystemExit('保存されたカーブが違う')

def change(base, items):
    p = base[:]
    for t in items:
        m = re.fullmatch(r'\s*(\d+)(?:-(\d+))?\s+([+-]\d+(?:\.\d+)?)\s*', t)
        if not m: raise SystemExit(f'変更の形が違う: {t}')
        a, b, d = int(m[1]), int(m[2] or m[1]), round(float(m[3]) * 10)
        for k in range(N):
            if a <= k * STEP <= b: p[k] += d
    far = [k * STEP for k in range(N) if abs(p[k] - base[k]) > 10]
    if far: raise SystemExit(f'1.0度を超えて動く所がある: {far}回転')
    return p

def main(port, argv):
    a = argparse.ArgumentParser(); s = a.add_subparsers(dest='c', required=True); s.add_parser('show')
    w = s.add_parser('write'); w.add_argument('slot', choices=NAMES); w.add_argument('--from', dest='src', choices=NAMES); w.add_argument('--all'); w.add_argument('items', nargs='*')
    s.add_parser('use').add_argument('slot', choices=NAMES)
    o = a.parse_args(argv); c = Cdi(port); f = c.info()
    if f[2] != '1' or f[9] != str(N) or f[10] != str(STEP): raise SystemExit('CDIのプログラムの版が違う')
    act = int(f[12])
    if o.c == 'show':
        print(f"モード {'机上' if f[4]=='B' else '実車'}、上限 {int(f[6])/10}度、使用中 {NAMES[act]}")
        for i in range(3): print(NAMES[i], ' '.join(f'{v/10:.1f}' for v in c.read(i)))
    elif o.c == 'write':
        i = NAMES.index(o.slot)
        if o.all: p = [round(float(x) * 10) for x in re.split(r'[,\s]+', o.all.strip())]
        elif o.items: p = change(c.read(NAMES.index(o.src) if o.src else act), o.items)
        else: raise SystemExit('変更か --all が要る')
        if len(p) != N: raise SystemExit(f'{len(p)}個ある。31個必要')
        c.write(i, p); print(f'{o.slot}に保存して、読み返しも一致')
    else:
        i = NAMES.index(o.slot); c.ask('S', f',{i}', 2.5)
        if c.info()[12] != str(i): raise SystemExit('切り替わっていない')
        print(f'{o.slot}を使う')

if __name__ == '__main__':
    if len(sys.argv) < 3: raise SystemExit(__doc__)
    import serial
    with serial.Serial(sys.argv[1], 38400, timeout=0.05) as port:
        port.dtr = True; time.sleep(0.3); port.reset_input_buffer(); main(port, sys.argv[2:])
