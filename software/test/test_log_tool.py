# PCのログの道具とカーブの道具を、橋渡し越しに本物のCDIのプログラムへつないで試す: test_log_tool.py bridge_host 模擬器 elf
import sys, os, subprocess, io, contextlib, time, tempfile
sys.path.insert(0, os.path.join(os.path.dirname(__file__), '..', 'tools')); import ns1_log as nl, ns1_curve as nc
fw = subprocess.Popen([*sys.argv[1:4], '600'], stdin=subprocess.PIPE, stdout=subprocess.PIPE, bufsize=0); os.set_blocking(fw.stdout.fileno(), False); os.chdir(tempfile.mkdtemp())
class P:
    def write(s, b): fw.stdin.write(b)
    def read(s, n): time.sleep(.005); return fw.stdout.read(n) or b''
ng = 0
def run(f, *a, want):
    global ng; o = io.StringIO()
    try:
        with contextlib.redirect_stdout(o), contextlib.redirect_stderr(io.StringIO()): f(P(), list(a))
        r = o.getvalue()
    except SystemExit as e: r = str(e)
    ok = all(w in r for w in want); ng += not ok; print('OK  ' if ok else 'NG  ', ' '.join(a)[:50], '→', r.strip().split('\n')[-1][:90] if ok else r); return r
time.sleep(1)
run(nl.main, 'list', want=['1. ', '10分0']); t = time.time(); r = run(nl.main, 'get', '1', want=['最高 11499回転', '続けて伸びた所', 'ノイズを拾った']); print('    取り出し', round(time.time() - t, 1), '秒'); f = [x for x in os.listdir() if x.endswith('.csv')][0]
rows = nl.read_csv(f); bad = sum(x[1] != 1500 + i * 37 % 10000 for i, x in enumerate(rows[:12000])); print('OK  ' if not bad and 12000 <= len(rows) < 12100 else 'NG  ', 'CSVの全部の点が元と同じ'); ng += bad > 0
a = nl.summary(rows).split('\n')[2:]; b = r.split('\n')[2:-3]; d = [(x, y) for x, y in zip(a, b) if x != y]; same = len(a) == len(b) and len(d) <= 1; print('    違う行', d) if d else 0; print('OK  ' if same else 'NG  ', 'CSVから作り直したまとめも同じ'); ng += not same
run(nl.main, 'get', '9', want=['ありません']); run(nc.main, 'show', want=['使用中 A']); run(nc.main, 'write', 'B', '5000-6000 +0.5', want=['読み返しも一致'])
c = nc.Cdi(P()); c.ask('G', ',5000'); time.sleep(2); c.ask('G', ',0'); time.sleep(1); run(nl.main, 'list', want=['2. ']); fw.kill(); sys.exit(ng)
