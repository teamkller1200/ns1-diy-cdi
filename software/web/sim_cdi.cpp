// 画面の中で動く「模擬CDI」。カーブの検査・保存・通信はマイコンと同じ core.cpp をそのまま使う。
// 点火のタイマー部分だけは無く、回転数から状態と点火時期を作る。
// スマホとの間には、XIAOに入れるものと同じ橋渡し（bridge_core、ridelog）を通す。
#include "../ns1_cdi/core.h"
#include "../bridge/ns1_ble_bridge/bridge_core.h"
#define EXPORT extern "C" __attribute__((visibility("default")))
extern "C" void* memcpy(void* d, const void* s, __SIZE_TYPE__ n) { auto a = (char*)d; auto b = (const char*)s; while (n--) *a++ = *b++; return d; }
extern "C" void* memset(void* d, int v, __SIZE_TYPE__ n) { auto a = (char*)d; while (n--) *a++ = v; return d; }
extern "C" void* memmove(void* d, const void* s, __SIZE_TYPE__ n) { auto a = (char*)d; auto b = (const char*)s; if (a < b) while (n--) *a++ = *b++; else while (n--) a[n] = b[n]; return d; }
extern "C" int memcmp(const void* x, const void* y, __SIZE_TYPE__ n) { auto a = (const uint8_t*)x, b = (const uint8_t*)y; for (; n--; a++, b++) if (*a != *b) return *a - *b; return 0; }
extern "C" __SIZE_TYPE__ strlen(const char* s) { __SIZE_TYPE__ n = 0; while (s[n]) n++; return n; }
extern "C" void __cxa_pure_virtual() { __builtin_trap(); }
static uint8_t flash[64 * 4096];
struct Mem : LogFlash {
  uint32_t size() override { return sizeof flash; }
  bool read(uint32_t a, void* d, uint32_t n) override { memcpy(d, flash + a, n); return true; }
  bool write(uint32_t a, const void* d, uint32_t n) override { auto s = (const uint8_t*)d; while (n--) flash[a++] &= *s++; return true; }
  bool erase(uint32_t a) override { memset(flash + a, 0xFF, 4096); return true; }
};
static Mem mem; static Bridge br; static Core* corep;
template <int N> struct Q { char b[N]; uint32_t r = 0, w = 0; uint32_t room() { return N - (w - r); } void put(const char* s, uint32_t n) { if (n <= room()) while (n--) b[w++ % N] = *s++; } int get() { return r == w ? -1 : (uint8_t)b[r++ % N]; } };
static Q<8192> toHost; static Q<2048> toMeter;
struct SimIo : BridgeIo {
  void cdi(const char* b, uint32_t n) override { while (n--) corep->rx(1, *b++); }
  uint32_t room(int p) override { return p ? 0 : toHost.room(); }
  void host(int, const char* b, uint32_t n) override { toHost.put(b, n); }
  void meter(const char* b, uint32_t n) override { toMeter.put(b, n); }
};
static SimIo sio;
static uint8_t ee[1024]; static Core core; static Curve used; static uint32_t now, busy, still = 1; static uint16_t rpm;
uint8_t plat_ee_read(uint16_t a) { return ee[a & 1023]; }
bool plat_ee_ready() { return (int32_t)(now - busy) >= 0; }
void plat_ee_write(uint16_t a, uint8_t v) { ee[a & 1023] = v; busy = now + 4; }
bool plat_stopped() { return still && now - still >= cfg::STOPPED_AFTER_MS; }
bool plat_power_ok() { return true; }
void plat_live(Live* l) { *l = {rpm, 0, ST_STOP, 13800, 0, 0, 0}; if (rpm) { l->state = rpm < cfg::CRANK_EXIT_RPM ? ST_CRANK : ST_RUN; l->adv = l->state == ST_RUN ? curve_at(used, rpm) : cfg::STATIC_ANGLE; l->vcap = 250; } }
void plat_use_curve(const Curve& c) { used = c; }
bool plat_curve_intact() { return true; }
void plat_emergency_curve(const Curve& c) { used = c; }
EXPORT void sim_rpm(uint32_t r) { if (r > cfg::RPM_VALID_MAX) r = cfg::RPM_VALID_MAX; if (r && r < cfg::RPM_VALID_MIN) r = 0; if (!r && rpm) still = now ? now : 1; if (r) still = 0; rpm = r; }
bool plat_sim_rpm(uint16_t r) { sim_rpm(r); return true; }
void plat_clear_counters() {}
EXPORT uint8_t* sim_ee() { return ee; }
extern "C" void __wasm_call_ctors();
EXPORT void sim_boot() { __wasm_call_ctors(); corep = &core; now = 5000; still = 1; rpm = 0; busy = 0; core.begin(false); br.begin(&mem, &sio); }
EXPORT void sim_rx(uint32_t b) { br.fromHost(0, b, now); }
EXPORT int sim_tx() { return toHost.get(); }
EXPORT void sim_mrx(uint32_t b) { br.fromMeter(b, now); }
EXPORT int sim_mtx() { return toMeter.get(); }
EXPORT void sim_tick(uint32_t ms) { while (ms--) { now++; core.poll(now); while (core.tx_peek(0) >= 0) core.tx_pop(0); int c; while ((c = core.tx_peek(1)) >= 0) { core.tx_pop(1); br.fromCdi(c, now); } br.poll(now); } }
// 見本の走行を1つ作って、ログに入れる。本物の走行ではない
EXPORT void sim_ride(uint32_t sec, uint32_t seed, uint32_t epoch) {
  RideLog l; if (epoch < 2) memset(flash, 0xFF, sizeof flash); l.begin(&mem); uint32_t t = 3000, x = seed * 2654435761u + 1, miss = 0, noise = 0, hold = 0; auto R = [&](uint32_t n) { x ^= x << 13; x ^= x >> 17; x ^= x << 5; return x % n; };
  l.sync(t, epoch); static const float G[] = {180, 118, 90, 74, 64, 58}; float v = 0, cruise = 40; int g = 0, ph = 0; uint32_t odo = 254378; float km = 0;
  for (uint32_t end = t + sec * 1000; t < end;) {
    t += 50; uint32_t r; if (ph == 0) { r = 1500 + R(120); if (++hold > 60 + R(200)) { ph = 1; g = 0; hold = 0; cruise = 35 + R(45); } }
    else { float rr = v * G[g] + (g || v * G[0] > 4000 ? 0 : 4000 - v * G[0]); if (ph == 1) { float k = rr > 7000 ? 1.f : .45f; v += k * (g == 0 ? .38f : .30f / (g * .55f + .7f)); if (rr > 11300 && g < 5) g++; if (v > cruise) { ph = 2; hold = 0; while (g < 5 && v * G[g] > 7800) g++; } }
      else if (ph == 2) { v += ((int)R(100) - 50) * .004f; if (++hold > 200 + R(400)) ph = R(3) ? 3 : 1, hold = 0, cruise = v + 12 > 82 ? 82 : v + 12; }
      else { v -= .45f; if (v * G[g] < 3500 && g) g--; if (v <= 0) { v = 0; ph = 0; hold = 0; } }
      rr = v * G[g]; if (g == 0 && rr < 4000 && ph == 1) rr = 4000; if (rr < 1500) rr = 1500; r = rr + R(60); if (r > 12600) r = 12600; }
    km += v / 72000.f; if (R(9000) == 0) noise++; if (R(12000) == 0) miss++;
    Tel e; e.ms = t; e.rpm = r; e.st = r < 1000 ? ST_CRANK : ST_RUN; e.adv = curve_at(used, r); e.slot = core.active(); e.fault = noise ? 2 : 0; e.bat = 13900 + R(120) - (r < 2000 ? 500 : 0); e.cap = 262 - r / 700 + R(6); e.miss = miss; e.noise = noise;
    l.tel(t, e); if (t % 200 == 0) l.aux(t, AUX_SPEED, (int32_t)(v * 10)); if (t % 1000 == 0) l.aux(t, AUX_ODO, odo + (uint32_t)(km * 10)); l.service(t, true, false);
  }
  Tel z = {}; z.bat = 12800; for (int i = 0; i < 90; i++) { t += 50; z.ms = t; l.tel(t, z); l.service(t, true, false); }
  br.log.begin(&mem);
}
