#!/usr/bin/env python3
"""XIAO(橋渡し)に残っている走行ログを、PCのUSBから取り出す（要 pyserial）。XIAOのUSBにつなぐ（Pro Microではない）。

  python ns1_log.py COM6 list              走行の一覧（新しい順）
  python ns1_log.py COM6 get 1             1番を取り出して、CSVとまとめを作る
  python ns1_log.py COM6 get 1 --every 0.5 CSVを0.5秒ごとに減らす
  python ns1_log.py - summary 走行.csv     手元のCSVからまとめだけ作る

まとめは短いので、そのままAIとの会話に貼れる。形は LOG_FORMAT.md。"""
import base64, csv, math, os, re, sys, time
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import ns1_curve as nc
FAULT = [(1, '走行中に信号切れ'), (2, 'ノイズを拾った'), (4, '保存データの破損'), (8, 'カーブの破損'), (16, '電圧不足'), (32, '電源が切れずに再起動'), (64, '割り込みの遅れ'), (128, 'コンデンサの過電圧'), (256, '停止入力'), (512, 'D7のパルスなし'), (1024, 'サイリスタが切れず充電できない')]
COL = ['t_s', 'rpm', 'adv_deg', 'curve', 'state', 'fault', 'bat_v', 'cap_v', 'miss', 'noise', 'speed_kmh', 'odo_km']
g = lambda b, i, n: int.from_bytes(b[i:i + n], 'little')

class Log(nc.Cdi):
    def lines(self, cmd, rest, end, wait=4):       # 返事が終わりの行まで来るのを待つ
        self.id += 1; body = f'{cmd},{self.id}{rest}'.encode(); self.s.write(b'$' + body + b'*%04X\n' % nc.crc(body)); lim = time.time() + wait; out = []
        while time.time() < lim:
            self.buf += self.s.read(4096)
            while b'\n' in self.buf:
                l, self.buf = self.buf.split(b'\n', 1); m = re.search(rb'\$([^$*]*)\*([0-9A-F]{4})\s*$', l)
                if not m or b'%04X' % nc.crc(m[1]) != m[2]: continue
                f = m[1].decode().split(',')
                if f[0] in 'LDE' and f[1] == str(self.id):
                    if f[0] == 'E': raise SystemExit({11: 'ログ機能がない相手です。XIAOのUSBにつないでください', 12: 'その記録はありません'}.get(int(f[2]), f'断られました（理由{f[2]}）'))
                    out.append(f); lim = time.time() + wait
                    if f[0] == end: return out
        return out
    def one(self, cmd, rest):
        for _ in range(3):
            r = self.lines(cmd, rest, 'L', 1.5)
            if r and r[-1][0] == 'L': return r[-1]
        raise SystemExit('XIAOから返事がない')
    def rides(self):
        n = int(self.one('LI', f',{int(time.time())}')[3]); o = []
        for k in range(n): f = list(map(int, self.one('LL', f',{k}')[2:])); o.append(dict(zip(['ride', 'boot', 'first', 'last', 'used', 'start', 'end', 'epoch', 'cut'], f)))
        by = {r['boot']: r['epoch'] - r['start'] // 1000 for r in o if r['epoch']}
        for r in o:
            if not r['epoch'] and r['boot'] in by: r['epoch'] = by[r['boot']] + r['start'] // 1000
        return o
    def fetch(self, r, show=lambda p: None):
        out = bytearray()
        for q in range(r['first'], r['last'] + 1):
            b = bytearray(); stall = 0
            while True:
                n0 = len(b); used = None
                for f in self.lines('LR', f',{q},{len(b)},16', 'L'):
                    if f[0] == 'L': used = int(f[3])
                    elif int(f[2]) == len(b): b += base64.b64decode(f[3])
                if used is not None and len(b) >= used: break
                stall = stall + 1 if len(b) == n0 else 0
                if stall > 5: raise SystemExit('途中で返事が来なくなりました')
            if q < r['last']: b += b'\xff' * (4096 - len(b))
            out += b; show((q - r['first'] + 1) / (r['last'] - r['first'] + 1))
        return bytes(out)

def decode(v):
    rows = []; t = 0; st = [0] * 6; spd = odo = None; t0 = None
    for s in range(0, len(v), 4096):
        h = v[s:s + 32]
        if len(h) < 32 or h[:4] != b'NLG1' or g(h, 30, 2) != nc.crc(h[:30]): continue
        t = g(h, 20, 4); t0 = g(h, 16, 4) if t0 is None else t0; a = s + 32; e = min(len(v), s + 4096)
        while a + 3 <= e:
            n = v[a]
            if n == 0 or n > 250 or a + n + 3 > e or g(v, a + 1 + n, 2) != nc.crc(v[a:a + n + 1]): break
            i = a + 1
            while i <= a + n:
                k = v[i]
                if k < 240: w = g(v, i + 1, 4); t += k; rows.append(((t - t0) / 1000, w & 16383, (w >> 14 & 255) / 10, 'ABC?'[st[0] & 3], st[0] >> 2, st[1], st[2] / 1000, w >> 22, st[3], st[4], spd, odo)); i += 5
                elif k == 0xF1: st = [v[i + 1], g(v, i + 2, 2), g(v, i + 4, 2), g(v, i + 6, 2), g(v, i + 8, 2)]; i += 10
                elif k == 0xF2: t += g(v, i + 1, 4); i += 5
                elif k == 0xF3:
                    x = int.from_bytes(v[i + 2:i + 6], 'little', signed=True)
                    if v[i + 1] == 1: spd = None if x < 0 else x / 10
                    elif v[i + 1] == 2: odo = x / 10
                    i += 6
                elif k == 0xF4: i += 9
                else: i = a + n + 1
            a += n + 3
    return rows

def r1(x, d=1): m = 10 ** d; return f'{math.floor(x * m + .5) / m:.{d}f}'
def hms(s): s = int(s); return f'{s // 60}分{s % 60:02d}秒'
def summary(rows, epoch=0, cut=False):            # 画面の summary() と同じ文になる（試験で比べている）
    run = [r for r in rows if r[1] > 0]
    if not run: return '点火の記録がありません'
    o = ['NS-1 走行ログのまとめ（NS1-LOG 1）', f"開始 {time.strftime('%Y-%m-%d %H:%M', time.localtime(epoch)) if epoch else '時刻なし'}、長さ {hms(rows[-1][0] - rows[0][0])}" + ('、頭の方は消えている' if cut else '')]
    use = {}; [use.__setitem__(r[3], use.get(r[3], 0) + 1) for r in run]
    o.append('カーブ ' + '、'.join(f'{k} {math.floor(100 * use[k] / len(run) + .5)}%' for k in sorted(use)))
    sp = [r[10] for r in rows if r[10] is not None]; od = [r[11] for r in rows if r[11] is not None]
    o.append(f'最高 {max(r[1] for r in run)}回転' + (f'、最高速 {r1(max(sp))}km/h' if sp else '') + (f'、距離 {r1(od[-1] - od[0])}km' if od else ''))
    o.append(f'電池 {r1(min(r[6] for r in run))}〜{r1(max(r[6] for r in run))}V')
    B = {}; prev = rows[0]; j = 0
    for i, r in enumerate(rows):
        dt = r[0] - prev[0]
        if 0 < dt < .5 and r[1] > 0:
            b = B.setdefault(r[1] // 500, [0, 0, 0, 9999, 0, 0, []]); b[0] += dt; b[1] += r[2]; b[2] += 1; b[3] = min(b[3], r[7]); b[4] += max(0, r[8] - prev[8]); b[5] += max(0, r[9] - prev[9])
            while rows[j][0] < r[0] - .3: j += 1
            q = rows[j]; w = r[0] - q[0]
            if w > .15 and q[1] > 0: b[6].append((r[1] - q[1]) / w)
        prev = r
    o += ['', '回転域ごと: 回転,秒,点火時期の平均,強い加速(回転/秒 上位1割の平均),点火前コンデンサ最低V,読み落とし,ノイズ']
    for k in sorted(B):
        b = B[k]; u = sorted((x for x in b[6] if x > 0), reverse=True); u = u[:max(1, len(b[6]) // 10)]
        o.append(f'{k * 500},{r1(b[0])},{r1(b[1] / b[2])},{math.floor(sum(u) / len(u) / 10 + .5) * 10 if u else 0},{b[3]},{b[4]},{b[5]}')
    P = []; s = lo = 0
    for i in range(1, len(rows) + 1):
        if i == len(rows) or rows[i][1] < rows[s][1] * .97 or rows[i][0] - rows[i - 1][0] > .5 or rows[i][1] == 0:
            a, b = rows[lo], rows[s]
            if b[1] - a[1] >= 3000 and b[0] - a[0] < 15: P.append((lo, s))
            lo = s = min(i, len(rows) - 1)
        elif rows[i][1] > rows[s][1]: s = i
        if i < len(rows) and rows[i][1] < rows[lo][1]: lo = s = i
    P.sort(key=lambda p: (rows[p[1]][1] - rows[p[0]][1]) / max(.05, rows[p[1]][0] - rows[p[0]][0]), reverse=True)
    if P: o += ['', '3000回転以上続けて伸びた所（速い順に6つまで）: 時刻,始め→終わり,秒']
    for a, b in P[:6]: o.append(f'{hms(rows[a][0])},{rows[a][1]}→{rows[b][1]},{r1(rows[b][0] - rows[a][0], 2)}')
    F = []; pf = 0
    for r in rows:
        for m, n in FAULT:
            if r[5] & m and not pf & m: F.append(f'{hms(r[0])},{r[1]}回転,{n}')
        pf = r[5]
    o += ['', '異常の始まり: ' + ('なし' if not F else '')] + F[:20]
    return '\n'.join(o)

def write_csv(path, rows, every=0):
    with open(path, 'w', newline='', encoding='utf-8') as f:
        w = csv.writer(f); w.writerow(COL); last = -9
        for r in rows:
            if every and r[0] - last < every - .01: continue
            last = r[0]; w.writerow([f'{r[0]:.2f}', r[1], f'{r[2]:.1f}', r[3], r[4], f'{r[5]:04X}', f'{r[6]:.1f}', r[7], r[8], r[9], '' if r[10] is None else f'{r[10]:.1f}', '' if r[11] is None else f'{r[11]:.1f}'])
def read_csv(path):
    n = lambda x: float(x) if x else None
    with open(path, encoding='utf-8-sig') as f: return [(float(r['t_s']), int(r['rpm']), float(r['adv_deg']), r['curve'], int(r['state']), int(r['fault'], 16), float(r['bat_v']), int(r['cap_v']), int(r['miss']), int(r['noise']), n(r['speed_kmh']), n(r['odo_km'])) for r in csv.DictReader(f)]

def main(port, argv):
    l = Log(port); R = l.rides()
    if argv[0] == 'list':
        if not R: print('走行の記録はまだありません')
        for i, r in enumerate(R): print(f"{i + 1}. {time.strftime('%m/%d %H:%M', time.localtime(r['epoch'])) if r['epoch'] else '時刻なし'}  {hms((r['end'] - r['start']) / 1000)}" + ('（頭の方は消えています）' if r['cut'] else ''))
    elif argv[0] == 'get':
        k = int(argv[1]) - 1 if len(argv) > 1 else 0
        if not 0 <= k < len(R): raise SystemExit(f'{k + 1}番はありません（{len(R)}番まで）')
        ev = float(argv[argv.index('--every') + 1]) if '--every' in argv else 0; r = R[k]
        rows = decode(l.fetch(r, lambda p: print(f'\r{p:4.0%}', end='', file=sys.stderr))); print(file=sys.stderr)
        name = 'ns1-log-' + (time.strftime('%Y%m%d-%H%M', time.localtime(r['epoch'])) if r['epoch'] else f"no{r['ride']}"); s = summary(rows, r['epoch'], r['cut'])
        write_csv(name + '.csv', rows, ev); open(name + '.txt', 'w', encoding='utf-8').write(s + '\n'); print(s); print(f'\n{name}.csv（{len(rows)}行）と {name}.txt を作りました')
    else: raise SystemExit(__doc__)

if __name__ == '__main__':
    if len(sys.argv) < 3: raise SystemExit(__doc__)
    if sys.argv[1] == '-': print(summary(read_csv(sys.argv[3]))); sys.exit()
    import serial
    with serial.Serial(sys.argv[1], 115200, timeout=0.05) as port:
        time.sleep(0.3); port.reset_input_buffer(); main(port, sys.argv[2:])
