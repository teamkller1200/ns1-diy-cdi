# 実物用の bench_check.py を、simavrで動く本物のプログラムにつないで試す: test_bench_check.py 模擬器 elf [jump|steady|curve|noise]
import sys, os, subprocess, time
sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', 'tools')); import bench_check as bc
fw = subprocess.Popen([sys.argv[1], sys.argv[2], 'serve', '0'], stdin=subprocess.PIPE, stdout=subprocess.PIPE, bufsize=0); os.set_blocking(fw.stdout.fileno(), False)
class P:
    def write(s, b): fw.stdin.write(b)
    def read(s, n): time.sleep(.005); return fw.stdout.read(n) or b''
time.sleep(1)
try: r = bc.run(P(), sys.argv[3] if len(sys.argv) > 3 else None)
finally: fw.kill()
sys.exit(r)
