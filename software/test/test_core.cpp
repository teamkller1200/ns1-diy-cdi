// カーブの検査・保存・通信をPCで試す。電源が途中で落ちる場合と、でたらめな受信も含む。
#include <cstdio>
#include <cstring>
#include <cstdlib>
#include <string>
#include <vector>
#include "core.h"   // 版は -I で選ぶ
static uint8_t ee[1024]; static bool stopped = true, power = true, intact = true; static Curve used; static int uses = 0, cut = -1, writes = 0; static uint32_t busy = 0, now = 0;
uint8_t plat_ee_read(uint16_t a) { return ee[a]; }
bool plat_ee_ready() { return now >= busy; }
void plat_ee_write(uint16_t a, uint8_t v) { if (cut >= 0 && writes >= cut) { if (writes == cut) ee[a] = rand(); writes++; return; } writes++; ee[a] = v; busy = now + 4; }
bool plat_stopped() { return stopped; } bool plat_power_ok() { return power; }
void plat_live(Live* l) { *l = {8400, 170, ST_RUN, 13800, 250, 1, 2}; }
void plat_use_curve(const Curve& c) { used = c; uses++; } bool plat_curve_intact() { return intact; }
void plat_emergency_curve(const Curve& c) { used = c; intact = true; } bool plat_sim_rpm(uint16_t) { return false; }
#ifdef PLAT_NOISE
bool plat_noise(uint8_t, uint16_t, uint8_t, uint16_t) { return false; }
struct BenchStat plat_noise_stat() { return BenchStat(); }
#endif
 void plat_clear_counters() {}
static int n = 0, ng = 0;
#define T(c) do { n++; if (!(c)) { ng++; printf("NG %d行目: %s\n", __LINE__, #c); } } while (0)
static Core core;
static std::string drain(int p = 1) { std::string s; int c; while ((c = core.tx_peek(p)) >= 0) { s += (char)c; core.tx_pop(p); } return s; }
static void feed(const std::string& s, int p = 1) { for (char c : s) core.rx(p, c); }
static std::string frame(const std::string& b) { char t[8]; snprintf(t, 8, "*%04X\n", crc16((const uint8_t*)b.data(), b.size())); return "$" + b + t; }
static void idle(int ms) { while (ms--) { now++; core.poll(now); } }
static std::string ask(const std::string& b, int ms = 0) { drain(); feed(frame(b)); idle(ms); std::string s = drain(), r; size_t i = 0; while (i < s.size()) { size_t e = s.find('\n', i); if (e == std::string::npos) break; if (s[i + 1] != 'T') r += s.substr(i, e - i - 5) + "|"; i = e + 1; } return r; }
static std::string pts(const Curve& c) { std::string s; for (int v : c.p) s += "," + std::to_string(v); return s; }
static Curve def() { Curve c; for (int i = 0; i < cfg::POINTS; i++) c.p[i] = cfg::DEFAULT_CURVE[i]; return c; }
static std::string hx(uint16_t v) { char t[5]; snprintf(t, 5, "%04X", v); return t; }
static bool eq(const Curve& a, const Curve& b) { return !memcmp(&a, &b, sizeof a); }
static bool save(int slot, const Curve& c, int ms = 600) { std::string r = ask("W,1," + std::to_string(slot) + pts(c)); if (r != "$A,1," + hx(curve_hash(c)) + "|") return false; return ask("K,2," + std::to_string(slot) + "," + hx(curve_hash(c)), ms) == "$A,2,0000|"; }
int main() {
  T(crc16((const uint8_t*)"123456789", 9) == 0x29B1);
  memset(ee, 0xFF, sizeof ee); core.begin(false); T(core.faults() == 0); T(eq(used, def()));
  Curve a = def(), b = def(); for (int i = 12; i < 16; i++) a.p[i] += 10; for (int i = 8; i < 20; i++) b.p[i] -= 7;
  T(save(0, a)); T(eq(used, a)); T(save(1, b)); T(eq(used, a));                 // 使っていない所を書いても今のは変わらない
  T(ask("S,3,1", 100) == "$A,3,0000|"); T(eq(used, b));
  core.begin(false); T(core.active() == 1 && eq(used, b) && core.faults() == 0); // 電源を入れ直しても残る
  // 範囲と段差
  Curve x = def(); x.p[10] = cfg::ADV_MAX + 1; T(ask("W,4,0" + pts(x)) == "$E,4,3,10|"); x = def(); x.p[10] = -1; T(ask("W,4,0" + pts(x)) == "$E,4,3,10|"); x = def(); x.p[20] += 50; T(ask("W,4,0" + pts(x)) == "$E,4,4,20|");
  T(ask("K,5,0,0000") == "$E,5,7,0|"); T(ask("R,6,3") == "$E,6,2,0|"); T(ask("Z,7") == "$E,7,11,0|"); T(ask("W,8,0,1,2") == "$E,8,1,2|"); T(ask("G,9,3000") == "$E,9,11,0|");
  T(ask("R,6,0") == "$C,6,0," + hx(curve_hash(a)) + pts(a) + "|");
  // 回っている間・電圧不足
  T(ask("W,1,0" + pts(b)) != ""); stopped = false; T(ask("K,2,0," + hx(curve_hash(b))) == "$E,2,5,0|"); T(ask("S,3,0") == "$E,3,5,0|"); stopped = true; power = false; T(ask("K,2,0," + hx(curve_hash(b))) == "$E,2,10,0|"); power = true;
  // 1文字でも化けたら無視
  { std::string f = frame("S,9,0"); int hits = 0; for (size_t i = 0; i < f.size(); i++) for (int k = 0; k < 8; k++) { std::string g = f; g[i] ^= 1 << k; drain(); feed(g); feed("\n"); idle(100); hits += drain().find("$A") != std::string::npos; } T(hits == 0); T(core.active() == 1); }
  // 書いている途中でエンジンがかかったら、止まるまで切り替えない
  { uint16_t h = curve_hash(a); ask("W,1,1" + pts(a)); drain(); feed(frame("K,2,1," + hx(h))); idle(20); stopped = false; idle(600); T(drain().find("$A,2,0001") != std::string::npos); T(eq(used, b)); stopped = true; idle(5); T(eq(used, a)); }
  // どの1バイトで電源が落ちても、前のカーブか新しいカーブのどちらかが完全に残る
  { int oldc = 0, newc = 0; Curve p = a, z; for (int i = 0; i < cfg::POINTS; i++) z.p[i] = 40 + i; for (int k = 0; k <= 70; k++) { memset(ee, 0xFF, sizeof ee); core.begin(false); T(save(0, z)); T(save(0, p)); writes = 0; cut = k; ask("W,1,0" + pts(b)); ask("K,2,0," + hx(curve_hash(b)), 700); cut = -1; core.begin(false); bool o = eq(used, p), w = eq(used, b); T(o || w); oldc += o; newc += w; } printf("書き込み中の電源断 71通り: 前のカーブが残った %d、新しい方になった %d、壊れた %d\n", oldc, newc, 71 - oldc - newc); }
  // 保存が両方壊れたら見本カーブ＋警告
  { ee[16 + 30] ^= 1; ee[16 + 70 + 30] ^= 1; core.begin(false); T(eq(used, def())); T(core.faults() & F_EEPROM); }
  // でたらめな保存内容でも必ず範囲内
  for (int k = 0; k < 20000; k++) { for (auto& v : ee) v = rand(); core.begin(false); uint8_t bad; T(check_curve(used, &bad) == OK); }
  intact = false; idle(300); T(core.faults() & F_RAM); T(eq(used, def()));
  // でたらめな受信。落ちない、カーブが変わらない
  { memset(ee, 0xFF, sizeof ee); core.begin(false); T(save(0, a)); uint8_t before[1024]; memcpy(before, ee, 1024); const char* al = "$*,\n0123456789ABCDEFIRWKSXG-"; for (int k = 0; k < 3000000; k++) { core.rx(k & 1, rand() % 5 ? al[rand() % 27] : rand()); if (k % 64 == 0) { idle(1); drain(0); drain(1); } } T(!memcmp(before, ee, 1024)); T(eq(used, a)); }
  // 検査が合っている、でたらめな中身
  for (int k = 0; k < 200000; k++) { std::string s; const char* al = "IRWKSXG"; s += al[rand() % 7]; int m = rand() % 40; for (int i = 0; i < m; i++) s += ",,,-0123456789AF"[rand() % 16]; feed(frame(s)); idle(1); drain(0); drain(1); uint8_t bad; if (check_curve(used, &bad) != OK) T(false); }
  // 補間
  Curve d = def(); for (int r = 0; r < 65536; r++) { int v = curve_at(d, r); if (v < cfg::ADV_MIN || v > cfg::ADV_MAX) T(false); } T(curve_at(d, 3000) == 140); T(curve_at(d, 3250) == 145); T(curve_at(d, 65535) == 120);
  // メーター向けの行
  { core.begin(false); drain(); idle(60); std::string s = drain(); T(s.rfind("$T,", 0) == 0 && s.find(",8400,170,0,3,") != std::string::npos && s.size() < 64); }
  printf("%d項目、NG %d\n", n, ng); return ng != 0;
}
