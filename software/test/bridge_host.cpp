// 通し試験の中継ぎ: 画面やPCの道具 ⇔ XIAOの橋渡し(本物のbridge_core) ⇔ simavrで動くCDI。 bridge_host 模擬器 elf [見本ログの秒数]
// -DMETER -I メーターのリポジトリ（ns1-diy-meter）の firmware と、その firmware/core/*.cpp を付けると、本物のメーターのプログラムもつながる。速度（km/h）か reboot（電源の入れ直し）か btn（書いてある間、ハンドルのボタンを押す）を、環境変数 METER_CTL のファイルに書いて動かす
#include "../bridge/ns1_ble_bridge/bridge_core.h"
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>
#include <unistd.h>
#include <fcntl.h>
#include <signal.h>
#include <time.h>
using namespace std;
#ifdef METER
#include "core/meter.h"
static ns1::Meter mtr; static ns1::Saved flash_; static bool wrote; static double wheel;
#endif
struct Mem : LogFlash { vector<uint8_t> m = vector<uint8_t>(560 * 4096, 0xFF); uint32_t size() override { return m.size(); } bool read(uint32_t a, void* d, uint32_t n) override { memcpy(d, &m[a], n); return true; } bool write(uint32_t a, const void* d, uint32_t n) override { for (uint32_t i = 0; i < n; i++) m[a + i] &= ((const uint8_t*)d)[i]; return true; } bool erase(uint32_t a) override { memset(&m[a], 0xFF, 4096); return true; } } mem;
static int to[2], from[2];
struct Io : BridgeIo { string o; void cdi(const char* b, uint32_t n) override { if (write(to[1], b, n) < 0) exit(1); } uint32_t room(int p) override { return p || o.size() > 3000 ? 0 : 3072 - o.size(); } void host(int, const char* b, uint32_t n) override { o.append(b, n); } void meter(const char* p, uint32_t n) override { (void)p; (void)n;
#ifdef METER
  while (n--) mtr.rx((uint8_t)*p++);
#endif
} } io;
static uint32_t ms() { timespec t; clock_gettime(CLOCK_MONOTONIC, &t); static time_t s0 = t.tv_sec; return (t.tv_sec - s0) * 1000 + t.tv_nsec / 1000000 + 1000; }
int main(int, char** v) {
  if (pipe(to) || pipe(from)) return 1; pid_t pid = fork(); if (!pid) { dup2(to[0], 0); dup2(from[1], 1); close(to[1]); close(from[0]); execl(v[1], v[1], v[2], "serve", "0", nullptr); _exit(1); } close(to[0]); close(from[1]);
  Bridge b; b.begin(&mem, &io); if (v[3]) { RideLog l; l.begin(&mem); uint32_t t = 500, r = 1500; l.sync(t, 1798476455 - 7200); for (int i = 0; i < atoi(v[3]) * 20; i++) { t += 50; r = 1500 + (i * 37) % 10000; Tel x{}; x.ms = t; x.rpm = r; x.st = 3; x.adv = 100 + r / 200; x.cap = 250; x.bat = 13800; x.fault = i > 5000 ? 2 : 0; x.miss = i / 4000; l.tel(t, x); if (i % 4 == 0) l.aux(t, 1, i % 700); if (i % 20 == 0) l.aux(t, 2, 254378 + i / 200); l.service(t, true, false); } Tel z{}; for (int i = 0; i < 90; i++) { t += 50; z.ms = t; l.tel(t, z); l.service(t, true, false); } b.log.begin(&mem); }
#ifdef METER
  { ns1::Saved s = mtr.saved(); s.dist_mm = 300000000; s.odo_add_mm = 25137800000ll; s.trip_from_mm = s.dist_mm - 12340000; s.trip_ms = 72 * 60000; s.ver = getenv("METER_V2") ? 2 : 3; if (s.ver == 3) { s.trip_b_from_m = 300000 - 104650; s.trip_b_ms = 202 * 60000; }
    s.wheel_ppr = 6; s.crc = ns1::crc16((const uint8_t*)&s, (int)sizeof s - 2); flash_ = s; mtr.power_on((uint64_t)ms() * 1000, &flash_); if (mtr.load_failed()) { fprintf(stderr, "保存を読めない\n"); return 1; } }
#endif
  fcntl(0, F_SETFL, O_NONBLOCK); fcntl(from[0], F_SETFL, O_NONBLOCK); char q[4096]; for (;;) { int n; uint32_t now = ms(); while ((n = read(from[0], q, sizeof q)) > 0) for (int i = 0; i < n; i++) b.fromCdi(q[i], now); if (n == 0) break; n = read(0, q, sizeof q); if (n == 0) break; for (int i = 0; i < n; i++) b.fromHost(0, q[i], now); b.poll(now);
#ifdef METER
    { static uint32_t last = now, look = 0; static double v = 0; static bool btn = false; const uint64_t us = (uint64_t)now * 1000;
      if (now > look + 20) { look = now; if (FILE* f = fopen(getenv("METER_CTL") ? getenv("METER_CTL") : "/dev/null", "r")) { char t[32] = ""; if (fgets(t, sizeof t, f)) { if (!strncmp(t, "reboot", 6)) { mtr.power_on(us, &flash_); wheel = 0; if (FILE* g = fopen(getenv("METER_CTL"), "w")) fclose(g); v = 0; } else { btn = !strncmp(t, "btn", 3); v = btn ? 0 : atof(t); } } fclose(f); } }
      if (now != last) { const double d = mtr.config().wheel_mm / 6.0; for (; last < now; last++) { wheel += v / 3.6; if (wheel >= d) { wheel -= d; mtr.motion().on_pulse((uint64_t)last * 1000); } } ns1::Inputs in = {68, 13.8f, 9, __builtin_nanf(""), -1, ns1::Dim::Day, ns1::Layout::Ride}; in.button = btn; mtr.update(us, in); if (mtr.take_save(&flash_)) wrote = true; for (int c; (c = mtr.tx()) >= 0;) b.fromMeter((char)c, now); } }
#endif
    if (!io.o.empty()) { n = min<size_t>(io.o.size(), 240); if (write(1, io.o.data(), n) < 0) break; io.o.erase(0, n); } usleep(1000); } kill(pid, SIGKILL); return 0; }
