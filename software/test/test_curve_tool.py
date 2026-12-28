# PC用の道具を、simavrで動く本物のプログラムにつないで試す: test_curve_tool.py 模擬器 elf
import sys, os, subprocess, io, contextlib, time
sys.path.insert(0, os.path.join(os.path.dirname(__file__), '..', 'tools')); import ns1_curve as nc
fw = subprocess.Popen([sys.argv[1], sys.argv[2], 'serve', '0'], stdin=subprocess.PIPE, stdout=subprocess.PIPE, bufsize=0); os.set_blocking(fw.stdout.fileno(), False)
class P:
    def write(s, b): fw.stdin.write(b)
    def read(s, n): time.sleep(.01); return fw.stdout.read(n) or b''
ng = 0
def run(*a, want):
    global ng; o = io.StringIO()
    try:
        with contextlib.redirect_stdout(o): nc.main(P(), list(a))
        r = o.getvalue()
    except SystemExit as e: r = str(e)
    ok = want in r; ng += not ok; print('OK  ' if ok else 'NG  ', ' '.join(a)[:60], '→', r.strip().split('\n')[0][:80])
time.sleep(1)
run('show', want='使用中 A'); run('write', 'B', '5000-6000 +0.5', '11000-12000 -1.0', want='読み返しも一致'); run('write', 'B', '5000-6000 +1.5', want='1.0度を超えて')
run('write', 'C', '--all', ' '.join(['12'] * 10 + ['30'] + ['12'] * 20), want='上限か下限の外（5000回転）'); run('write', 'C', '--all', '1,2,3', want='31個必要'); run('use', 'B', want='Bを使う'); run('show', want='使用中 B')
c = nc.Cdi(P()); c.ask('G', ',3000'); time.sleep(1); run('write', 'A', '5000 +0.1', want='エンジンが動いている'); fw.kill(); sys.exit(ng)
