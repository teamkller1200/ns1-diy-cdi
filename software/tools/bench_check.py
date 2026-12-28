#!/usr/bin/env python3
"""Pro Microの単体を、USBだけで一通り試して合否を出す（要 pyserial、机上モードのプログラム）。

  python bench_check.py COM5                 全部（約6分）。結果は bench_check_日時.json にも残す
  python bench_check.py COM5 --only jump     1つだけ: jump steady curve noise

始める前に3本のカーブと使用中の番号を控え、終わりに（途中で失敗しても）元へ戻す。
0.1版（実物確認済み）でも動く。その場合、ノイズの試験は飛ばす。
点火コイルや高圧の部品をつないだ基板では使わない。"""
import argparse, json, os, re, sys, time
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from ns1_curve import Cdi, crc, STEP

class Dev(Cdi):
    def __init__(self, port): super().__init__(port); self.t = None
    def last(self, wait=.25):                    # いちばん新しいT行
        end = time.time() + wait; t = None
        while time.time() < end:
            self.buf += self.s.read(256)
            while b'\n' in self.buf:
                l, self.buf = self.buf.split(b'\n', 1); m = re.search(rb'\$(T,[^$*]*)\*([0-9A-F]{4})\s*$', l)
                if m and b'%04X' % crc(m[1]) == m[2]: t = m[1].decode().split(',')
        if not t: raise SystemExit('T行が来ない')
        return dict(rpm=int(t[2]), adv=int(t[3]) / 10, slot=int(t[4]), state=int(t[5]), fault=int(t[6], 16), miss=int(t[9]), noise=int(t[10]))
    def noise(self, *a):
        self.id += 1; body = ('N,%d' % self.id + ''.join(',%d' % x for x in a)).encode()
        for _ in range(3):
            self.s.write(b'$' + body + b'*%04X\n' % crc(body)); end = time.time() + 1
            while time.time() < end:
                self.buf += self.s.read(256)
                while b'\n' in self.buf:
                    l, self.buf = self.buf.split(b'\n', 1); m = re.search(rb'\$([^$*]*)\*([0-9A-F]{4})\s*$', l)
                    if not m or b'%04X' % crc(m[1]) != m[2]: continue
                    f = m[1].decode().split(',')
                    if f[1] != str(self.id): continue
                    if f[0] == 'E': raise SystemExit('ノイズの試験を断られた: ' + ','.join(f))
                    if f[0] == 'A': return None
                    if f[0] == 'N': return dict(revs=int(f[3]), sparks=int(f[4]), over=int(f[5]), lo=int(f[6]) / 10, hi=int(f[7]) / 10)
        raise SystemExit('N命令に返事がない')
    def rpm(self, r): self.ask('G', f',{r}')

out = []
def T(ok, name, detail): out.append(dict(ok=bool(ok), name=name, detail=detail)); print(('OK  ' if ok else 'NG  ') + name + ': ' + detail, flush=True); return ok
def curve_at(p, r): i = min(r // STEP, 29); return (p[i] + (p[i + 1] - p[i]) * (r - i * STEP) / STEP) / 10

def jump(d, fw, c, n=30):
    bad, wa, adv, no = [], 0, set(), []
    for k in range(n):
        for r, w in ((600, .25 + .0137 * (k % 15)), (3000, .25 + .0171 * (k % 15)), (12000, .5)): d.rpm(r); time.sleep(w)
        t = d.last(); adv.add(t['adv']); no.append(t['noise'])
        if not 11880 <= t['rpm'] <= 12120 or t['state'] != 3: bad.append(t['rpm'])
        if t['fault'] & 512: wa += 1
        d.ask('X')
    want = curve_at(c[d.last()['slot']], 12000)
    T(not bad and not wa and all(abs(a - want) <= .15 for a in adv), '600→3000→12000', f'{n}回中 読み違い{len(bad)}回{bad or ""}、「D7なし」{wa}回、点火時期{sorted(adv)}度（カーブ{want:.1f}度）、ノイズの数{min(no)}〜{max(no)}')
def stop(d): d.rpm(0); time.sleep(3.2)
def steady(d, fw, c):
    for s in range(3):
        stop(d); d.ask('S', f',{s}', 4, 1); worst = 0; bad = []
        for r in (600, 1000, 1400, 1700, 2000, 2500, 3000, 4000, 5000, 6000, 7000, 8000, 9000, 10500, 12000):
            d.rpm(r); time.sleep(.6 if r > 1500 else .9); t = d.last()
            want = curve_at(c[s], r) if r >= (1000 if fw == '0.1' else 1600) else 10.0
            if fw == '0.1' and r == 600: want = 10.0
            e = abs(t['adv'] - want); worst = max(worst, e)
            if e > .15 or abs(t['rpm'] - r) > r * .01 + 2: bad.append((r, t['rpm'], t['adv'], round(want, 1)))
        T(not bad and t['slot'] == s, f'一定回転 カーブ{"ABC"[s]}', f'15点、ずれ最大{worst:.1f}度' + (f' 外れた点{bad}' if bad else ''))
def curve(d, fw, c):
    stop(d); p = c[2][:]; k = 12; p[k] += 3 if p[k] + 3 <= 250 and abs(p[k] + 3 - p[k - 1]) <= 40 and abs(p[k] + 3 - p[k + 1]) <= 40 else -3
    d.write(2, p); a = d.read(2) == p; d.write(2, c[2]); b = d.read(2) == c[2]; T(a and b, 'カーブの保存', 'Cの1点を0.3度変えて保存、読み返して一致、元に戻して一致' if a and b else '合わない')
    d.rpm(3000); time.sleep(.6); i = d.info(); d.id += 1; no = False
    try: d.ask('S', ',1', 1, 1)
    except SystemExit as e: no = 'エンジン' in str(e)
    T(no, '回っている間の切り替え', '断った' if no else '断らなかった'); stop(d)
    if fw != '0.1': T(d.info()[3].startswith('0.2'), '版', d.info()[3])

NK = {0: 'ノイズなし', 1: 'D4にノイズ', 2: 'D7にノイズ', 3: 'D4とD7に同時', 4: 'D7が来ない', 5: 'D7が来ない＋D4にノイズ', 6: 'D4の本物が抜ける'}
def noise(d, fw, c):
    if fw == '0.1': print('--  ノイズの試験は0.2版から'); return
    s = d.last()['slot']
    def one(kind, r, pos, every, width, sec, settle=.7):
        d.noise(kind & 7 if kind & 7 == 0 else 0, 0, 1, 0); d.rpm(r); time.sleep(settle); d.noise(kind, int(pos * 10), every, width); time.sleep(sec); x = d.noise(); return x
    # 計り方の確認: 乱れなしなら、計った角度がカーブと合う
    bad = []
    for r in (600, 1000, 1700, 3000, 6000, 9000, 12000):
        x = one(0, r, 0, 1, 0, .8); want = curve_at(c[s], r) if r >= 1600 else 10 - (2.1 if r < 800 else 1.05)
        if x['sparks'] < 3 or abs(x['sparks'] - x['revs']) > 1 or not (want - 1.2 < x['lo'] and x['hi'] < want + .6): bad.append((r, x, round(want, 1)))
    T(not bad, '計った角度', f'乱れなしの7点で、タイマーが点火した瞬間がカーブと合う（遅れ1.2度、早さ0.6度まで）{bad or ""}')
    # 計り方の確認: 守りを切れば、早い点火がちゃんと見える
    x = one(9, 6000, 30, 40, 0, 2.5); T(x['over'] >= 3 and x['hi'] > 40, '守りを切った時', f'D4にノイズで{x["hi"]:.1f}度まで早くなるのが見える（25度超{x["over"]}回）')
    cases = [(k, r, p, e, w) for k, w in ((1, 0), (3, 300), (3, 3000)) for r in (1000, 3000, 6000, 12000) for p in (3, 6, 9, 12, 20, 30, 42) for e in ((31,) if k == 3 else (31, 1))]
    cases += [(2, r, p, 7, w) for r, w in ((600, 60), (600, 500), (1000, 200), (6000, 300)) for p in (15, 200, 335 - 0, 350, 356)]
    top, over, sp, rv, bad = {}, 0, 0, 0, []
    for k, r, p, e, w in cases:
        x = one(k, r, p, e, w, max(.35, (e * 1.6 + 4) * 60 / r), max(.35, 20 * 60 / r)); over += x['over']; sp += x['sparks']; rv += x['revs']
        if x['hi'] > top.get((k, r), (-99,))[0]: top[k, r] = (x['hi'], p, e)
        lim = 25.5 if r > 1500 else 16
        if x['hi'] > lim or x['lo'] < -5: bad.append((NK[k], r, p, e, w, x))
    for k in (1, 2, 3): print('    ' + NK[k] + ': ' + '、'.join(f'{r}回転で最大{v[0]:.1f}度' for (q, r), v in sorted(top.items()) if q == k))
    T(not bad, 'ノイズ', f'{len(cases)}通り、{rv}回転で点火{sp}回、25.5度を超えたのは{over}回' + (f' 外れ{bad[:4]}' if bad else ''))
    # 走行中にD7がなくなる
    d.noise(0, 0, 1, 0); d.rpm(4000); time.sleep(.6); d.noise(4, 0, 1, 0); time.sleep(1.5); x = d.noise(); t = d.last()
    T(x['sparks'] >= x['revs'] - 2 and x['hi'] <= 25.5 and t['fault'] & 512, 'D7が消えた（4000回転）', f'{x["revs"]}回転で{x["sparks"]}回点火、{x["lo"]:.1f}〜{x["hi"]:.1f}度、「D7なし」の通知{"あり" if t["fault"] & 512 else "なし"}')
    d.noise(0, 0, 1, 0); d.rpm(4000); time.sleep(.6); d.noise(5, 9, 1, 0); time.sleep(1.5); x = d.noise(); T(x['hi'] <= 25.5 and x['sparks'] > x['revs'] * .8, 'D7が消えてD4にノイズ', f'{x["revs"]}回転で{x["sparks"]}回、最大{x["hi"]:.1f}度')
    d.noise(0, 0, 1, 0); d.rpm(9000); time.sleep(.6); d.noise(4, 0, 1, 0); time.sleep(.25); a = d.noise(); time.sleep(8); d.noise(4, 0, 1, 0); time.sleep(.5); b = d.noise()
    T(a['sparks'] > a['revs'] * .4 and b['sparks'] == 0, '回転の上限', f'9000回転でD7が消えた直後は{a["sparks"]}/{a["revs"]}回点火、8秒後は{b["sparks"]}/{b["revs"]}回（上限5000回転まで下がったので、9000回転のままなら点火しない）')
    d.noise(0, 0, 1, 0); d.rpm(4000); time.sleep(1); x = d.noise(); t = d.last(); T(t['state'] == 3 and x['sparks'] > 20, 'D7が戻る', f'元の点火に戻る（{t["adv"]:.1f}度）')
    d.noise(4, 0, 1, 0); d.rpm(0); time.sleep(3); d.noise(4, 0, 1, 0); d.rpm(600); time.sleep(3); x = d.noise(); T(x['sparks'] == 0, 'D7なしで始動', f'{x["revs"]}回転で点火{x["sparks"]}回')
    d.noise(7, 0, 1, 0); stop(d); a = d.last()['fault']; d.ask('X'); time.sleep(1.5); b = d.last()['fault']
    if fw != '0.2': T(a & 512 and not b & 512, '「D7なし」の記録', f'止まった後も残り（{a:04X}）、X命令で消えたまま（{b:04X}）')   # 0.2は電源を入れ直すまで消えない

def run(port, only=None):
    d = Dev(port); i = d.info(); fw = i[3]
    if i[4] != 'B': raise SystemExit('机上モードのプログラムではない')
    stop(d); act = d.last()['slot']; c = [d.read(k) for k in range(3)]; print(f'版 {fw}、使用中 {"ABC"[act]}'); d.ask('X'); ok = False
    save = 'bench_check_' + time.strftime('%m%d_%H%M%S') + '.json'
    def dump(): json.dump(dict(fw=fw, active=act, curves=c, results=out), open(save, 'w'), ensure_ascii=False, indent=1)
    dump()
    try:
        for n, f in (('jump', jump), ('steady', steady), ('curve', curve), ('noise', noise)):
            if not only or n == only: f(d, fw, c)
        ok = True
    finally:
        try:
            if fw != '0.1': d.noise(7, 0, 1, 0)
            stop(d)
            for k in range(3):
                if d.read(k) != c[k]: d.write(k, c[k])
            d.ask('S', f',{act}', 4, 1); print('カーブと使用中の番号は元どおり')
        except SystemExit as e: print('元に戻せなかった:', e, '控えは', save); ok = False
        dump()
    ng = [o['name'] for o in out if not o['ok']]; print('合格' if ok and not ng else '不合格: ' + '、'.join(ng), ' 記録', save); return 0 if ok and not ng else 1
if __name__ == '__main__':
    a = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter); a.add_argument('port'); a.add_argument('--only', choices=['jump', 'steady', 'curve', 'noise']); a = a.parse_args()
    import serial
    s = serial.Serial(); s.port = a.port; s.baudrate = 115200; s.timeout = .05; s.dtr = True; s.open(); time.sleep(1); sys.exit(run(s, a.only))
