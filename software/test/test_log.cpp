// 走行ログの試験。本物と同じ ridelog.cpp / bridge_core.cpp を、書き直しや途中の電源断まで真似る模擬フラッシュで動かす
#include "../bridge/ns1_ble_bridge/bridge_core.h"
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>
#include <map>
#include <random>
#include <cmath>
using namespace std;
static int ng = 0, okN = 0; static mt19937 R(7);
#define CK(c, ...) do { if (c) okN++; else { ng++; if (ng < 20) { printf("NG  "); printf(__VA_ARGS__); puts(""); } } } while (0)
struct Cut {};
struct Flash : LogFlash {
  vector<uint8_t> m; long cutAt = -1, ops = 0; vector<int> wear; int erRun = 0; bool bad = false; int badWrites = 0;
  Flash(uint32_t n) : m(n * 4096), wear(n) { for (auto& x : m) x = R(); }     // 出荷時や前の中身はでたらめ
  uint32_t size() override { return m.size(); }
  bool read(uint32_t a, void* d, uint32_t n) override { CK(a + n <= m.size(), "範囲外の読み"); memcpy(d, &m[a], n); return true; }
  bool write(uint32_t a, const void* d, uint32_t n) override {
    CK(a + n <= m.size(), "範囲外の書き"); auto b = (const uint8_t*)d;
    for (uint32_t i = 0; i < n; i++) { if (cutAt >= 0 && ops++ >= cutAt) { m[a + i] &= b[i] | R(); throw Cut(); } if (m[a + i] != 0xFF && !bad) badWrites++; m[a + i] &= b[i]; }
    if (bad && R() % 50 == 0) m[a + R() % n] &= R(); return true; }
  bool erase(uint32_t a) override { CK(a % 4096 == 0, "消す場所のずれ"); if (cutAt >= 0 && (ops += 300) >= cutAt) { for (int i = 0; i < 4096; i++) m[a + i] |= R() & R(); throw Cut(); }
    memset(&m[a], 0xFF, 4096); wear[a / 4096]++; return true; }
};
struct Row { uint32_t t; int rpm, adv, cap, slot, st, fault, bat, miss, noise, spd; };
static uint32_t g(const uint8_t* b, int n) { uint32_t v = 0; while (n--) v = v << 8 | b[n]; return v; }
static vector<Row> decode(const vector<uint8_t>& v, uint32_t* epoch = nullptr) {   // 仕様書から別に書いた読み手
  vector<Row> o; Row c{}; c.spd = -1;
  for (size_t s = 0; s < v.size(); s += 4096) { const uint8_t* h = &v[s]; size_t e = min(v.size(), s + 4096); if (e - s < 32 || g(h, 4) != 0x31474C4E || g(h + 30, 2) != log_crc(h, 30)) continue; c.t = g(h + 20, 4);
    for (size_t a = s + 32; a + 3 <= e;) { int n = v[a]; if (!n || n > 250 || a + n + 3 > e || g(&v[a + 1 + n], 2) != log_crc(&v[a], n + 1)) break;
      for (size_t i = a + 1; i <= a + n;) { int k = v[i]; if (k < 240) { uint32_t w = g(&v[i + 1], 4); c.t += k; c.rpm = w & 16383; c.adv = w >> 14 & 255; c.cap = w >> 22; o.push_back(c); i += 5; }
        else if (k == 0xF1) { c.slot = v[i + 1] & 3; c.st = v[i + 1] >> 2; c.fault = g(&v[i + 2], 2); c.bat = g(&v[i + 4], 2); c.miss = g(&v[i + 6], 2); c.noise = g(&v[i + 8], 2); i += 10; }
        else if (k == 0xF2) { c.t += g(&v[i + 1], 4); i += 5; } else if (k == 0xF3) { if (v[i + 1] == 1) c.spd = g(&v[i + 2], 4); i += 6; } else if (k == 0xF4) { if (epoch) *epoch = g(&v[i + 1], 4); i += 9; } else { CK(false, "知らない印"); return o; } }
      a += n + 3; } }
  return o;
}
static vector<uint8_t> dump(RideLog& l, const RideInfo& r) { vector<uint8_t> v; for (uint32_t s = r.firstSeq; s <= r.lastSeq; s++) { size_t at = v.size(); uint32_t u = l.used(s); if (s < r.lastSeq) v.resize(at + 4096, 0xFF); else v.resize(at + u); if (u) l.read(s, 0, &v[at], u); } return v; }
struct Gen { uint32_t now = 1000; int rpm = 0, miss = 0, noise = 0; double tgt = 3000, r = 3000; uint16_t ms0 = R();
  Tel next(bool run) { now += 50 + (R() % 7) - 3; if (R() % 40 == 0) now += 50; if (R() % 60 == 0) tgt = 1500 + R() % 11000; r += (tgt - r) * .08; Tel t{}; t.ms = now + ms0 + R() % 3; t.rpm = run ? r : 0; t.st = run ? 3 : 0; t.adv = run ? 100 + t.rpm / 150 : 0; t.cap = run ? 240 + R() % 20 : 5; t.bat = 13500 + R() % 300; t.slot = 1; if (R() % 500 == 0) miss++; if (R() % 900 == 0) { noise++; t.fault = 2; } t.miss = miss; t.noise = noise; return t; } };
static void basic() {
  Flash f(560); RideLog l; l.begin(&f); Gen a; vector<Row> want; uint32_t calls = 0;
  auto feed = [&](bool run) { Tel t = a.next(run); l.tel(a.now, t); l.service(a.now, true, false); if (run) want.push_back({a.now, t.rpm, t.adv, t.cap, t.slot, t.st, t.fault, t.bat, t.miss, t.noise, 0}); calls++; };
  for (int i = 0; i < 400; i++) feed(false); CK(l.rides() == 0, "止まっている間は残さない");
  uint32_t t0 = a.now; int spd = 0; for (int i = 0; i < 72000; i++) { feed(true); if (i % 4 == 0) l.aux(a.now, AUX_SPEED, spd = (i / 40) % 900); }
  for (int i = 0; i < 100; i++) feed(false); l.sync(a.now, 1798476455);
  RideInfo r; CK(l.rides() == 1 && l.ride(0, &r), "走行が1つ"); auto v = dump(l, r); uint32_t ep = 0; auto o = decode(v, &ep); CK(ep == 1798476455, "時計"); CK(abs((int)(r.epoch - (1798476455 - (a.now - t0) / 1000))) <= 1, "始まりの時刻");
  size_t n = 0; while (n < o.size() && o[n].rpm) n++; CK(n == want.size(), "点の数 %zu %zu", n, want.size()); int mt = 0, mb = 0;
  for (size_t i = 0; i < min(n, want.size()); i++) { auto &x = o[i], &y = want[i]; CK(x.rpm == y.rpm && x.adv == y.adv && x.cap == y.cap && x.slot == y.slot && x.st == y.st && x.fault == y.fault && x.miss == y.miss && x.noise == y.noise, "値 %zu", i); mt = max(mt, abs((int)(x.t - y.t))); mb = max(mb, abs(x.bat - y.bat)); }
  CK(mt <= 60, "時刻のずれ%d", mt); CK(mb <= 1000, "電池"); double h = 72000 / 20. / 3600; double per = v.size() / ((a.now - t0) / 1000.);
  printf("    %.0f分で%zuバイト = 毎秒%.0fバイト（速度つき）。2,293,760バイトの区画なら%.1f時間、既定の1,441,792なら%.1f時間。時刻のずれ最大%dms、電池%dmV\n", h * 60, v.size(), per, (560 - 32) * 4096 / per / 3600, (352 - 32) * 4096 / per / 3600, mt, mb); CK(!f.badWrites, "消さずに書いた %d", f.badWrites);
  // 60秒以内の止まりは同じ走行、超えたら次
  for (int i = 0; i < 300; i++) feed(false); for (int i = 0; i < 100; i++) feed(true); CK(l.rides() == 1, "短い停止で分かれた"); for (int i = 0; i < 1500; i++) feed(false); for (int i = 0; i < 100; i++) feed(true); CK(l.rides() == 2, "長い停止で分かれない"); l.ride(0, &r); CK(r.epoch > 1798476455, "2本目は最初から時刻つき");
  l.begin(&f); CK(l.rides() == 2, "起動し直しても残る"); l.ride(1, &r); CK(decode(dump(l, r)).size() >= 72000, "起動し直しても中身が同じ"); l.ride(0, &r); CK(r.epoch > 1798476455, "起動し直しても時刻");
  puts("OK  1時間の走行を残して、別に書いた読み手で全部の点が一致");
}
static void ring() {
  Flash f(24); RideLog l; l.begin(&f); Gen a; int maxEr = 0;
  for (int k = 0; k < 60; k++) { if (k % 5 == 4) { l.begin(&f); a.now = 500; a.ms0 = R(); } int n = 200 + R() % 5000; for (int i = 0; i < 1300; i++) { l.tel(a.now, a.next(false)); l.service(a.now, true, false); }
    for (int i = 0; i < n; i++) { l.tel(a.now, a.next(true)); l.service(a.now, true, false); } for (int i = 0; i < 80; i++) { l.tel(a.now, a.next(false)); l.service(a.now, true, false); }
    RideInfo r; CK(l.ride(0, &r), "新しい走行がない"); auto o = decode(dump(l, r)); size_t c = 0; for (auto& x : o) c += x.rpm > 0; if (!r.cut) CK(c == (size_t)n, "周回%d: %zu/%d", k, c, n); }
  for (int w : f.wear) maxEr = max(maxEr, w); int mn = 1e9; for (int w : f.wear) mn = min(mn, w); CK(maxEr - mn <= 8, "減り方の偏り %d〜%d", mn, maxEr); CK(!f.badWrites, "消さずに書いた %d", f.badWrites); CK(!l.lost, "失った塊");
  printf("OK  満杯で何周しても新しい走行は全部残る。消した回数は%d〜%d回でそろう\n", mn, maxEr);
}
static void power() {
  int cuts = 0, worst = 0, torn = 0; Flash f(16); 
  for (int k = 0; k < 6000; k++) {
    f.cutAt = -1; f.ops = 0; RideLog l; map<uint32_t, vector<Row>> have; 
    l.begin(&f); RideInfo r; for (uint32_t i = 0; l.ride(i, &r); i++) have[r.ride] = decode(dump(l, r));
    f.cutAt = R() % 9000; vector<Row> w; Gen a; a.now = 300; uint32_t cutT = 0;
    try { l.begin(&f); int pre = R() % 60; for (int i = 0; i < pre; i++) { l.tel(a.now, a.next(false)); l.service(a.now, true, false); } if (R() % 2) l.sync(a.now, 1798476455 + k); for (;;) { Tel t = a.next(true); w.push_back({a.now, t.rpm, t.adv, t.cap}); cutT = a.now; l.tel(a.now, t); l.service(a.now, true, false); } } catch (Cut&) { cuts++; }
    f.cutAt = -1; RideLog m; m.begin(&f); uint32_t newest = 0; bool same = false;
    for (uint32_t i = 0; m.ride(i, &r); i++) { auto o = decode(dump(m, r)); if (!i) newest = r.ride;
      if (have.count(r.ride)) { auto& h = have[r.ride]; bool ok = o.size() <= h.size(); size_t s = h.size() - o.size(); for (size_t j = 0; ok && j < o.size(); j++) ok = o[j].rpm == h[s + j].rpm && o[j].t == h[s + j].t; CK(ok, "前の走行が変わった"); }   // 古い側が消えるのはよい
      else { same = true; size_t s = 0; if (r.cut) s = 1e9; for (size_t j = 0; j < o.size() && !r.cut; j++) CK(j < w.size() && o[j].rpm == w[j].rpm && o[j].adv == w[j].adv, "切れた走行の点%zu", j); if (!r.cut && !w.empty()) worst = max(worst, (int)(cutT - (o.empty() ? w[0].t : o.back().t))); } }
    if (!same && w.size() > 25) torn++; }
  printf("OK  電源断%d回（書いている途中、消している途中も）: 前の走行は変わらず、失うのは最後の%dms以内。まるごと残らなかった%d回\n", cuts, worst, torn); CK(worst < 900, "失いすぎ"); CK(!torn, "残らない"); }
static void badflash() { Flash f(32); f.bad = true; RideLog l; l.begin(&f); Gen a; for (int i = 0; i < 9000; i++) { l.tel(a.now, a.next(true)); l.service(a.now, true, false); } RideInfo r; l.ride(0, &r); auto o = decode(dump(l, r)); printf("OK  2%%の書き込みが化けるフラッシュでも、点の%.1f%%が残り、化けた点は出ない\n", o.size() / 90.); CK(o.size() > 8900, "少ない"); for (auto& x : o) CK(x.adv == min(255, 100 + x.rpm / 150), "化けた点"); }
// 橋渡し
struct Io : BridgeIo { string mOut; void meter(const char* b, uint32_t n) override { mOut.append(b, n); } string cdiOut, out[2]; uint32_t cap = 4096; void cdi(const char* b, uint32_t n) override { cdiOut.append(b, n); } uint32_t room(int p) override { return out[p].size() > cap ? 0 : cap - out[p].size(); } void host(int p, const char* b, uint32_t n) override { CK(n <= room(p) , "あふれ"); out[p].append(b, n); } };
static string fr(const string& s) { char t[8]; snprintf(t, 8, "*%04X\n", log_crc((const uint8_t*)s.data(), s.size())); return "$" + s + t; }
static vector<string> lines(string& s) { vector<string> o; size_t i; while ((i = s.find('\n')) != string::npos) { string l = s.substr(0, i); s.erase(0, i + 1); CK(l.size() > 6 && fr(l.substr(1, l.size() - 6)) == l + "\n", "検査の合わない行"); o.push_back(l.substr(1, l.size() - 6)); } return o; }
static vector<string> sp(const string& s) { vector<string> o(1); for (char c : s) if (c == ',') o.push_back(""); else o.back() += c; return o; }
static void bridge() {
  Flash f(64); Io io; Bridge b; b.begin(&f, &io); uint32_t now = 1000; Gen a; auto T = [&](bool run) { Tel t = a.next(run); now = a.now; char s[120]; snprintf(s, 120, "T,%u,%u,%d,%u,%u,%04X,%u,%u,%u,%u", t.ms, t.rpm, t.adv, t.slot, t.st, t.fault, t.bat, t.cap, t.miss, t.noise); string l = fr(s); for (char c : l) b.fromCdi(c, now); return l; };
  string all; for (int i = 0; i < 6000; i++) { io.out[0].clear(); io.out[1].clear(); string l = T(true); CK(io.out[0] == l && io.out[1] == l && io.mOut == l, "T行がそのまま流れない"); io.mOut.clear(); }
  string cmd = fr("R,5,1") + fr("W,6,1,1,2,3") + "ごみ\n" + fr("S,7,2"); for (char c : cmd) b.fromHost(0, c, now); CK(io.cdiOut == cmd, "CDIへの命令が変わった"); io.cdiOut.clear();
  { string q = fr("MS,8,2,1"); for (char c : q) b.fromHost(0, c, now); CK(io.mOut == q && io.cdiOut.empty(), "$Mの行き先"); io.mOut.clear(); io.out[0].clear(); string a = fr("C,2,0,ABCD,100"); for (char c : a) b.fromCdi(c, now); CK(io.out[0] == a && io.mOut.empty(), "返事がメーターへ流れた"); io.out[0].clear(); io.out[1].clear(); string m = fr("MA,8"), g = "#ごみ\n" + fr("T,1,2"); for (char c : m + g) b.fromMeter(c, now); CK(io.out[0] == m && io.out[1] == m && io.cdiOut.empty(), "メーターの返事"); }
  string big(700, 'x'); big += "\n"; for (char c : big) b.fromHost(1, c, now); CK(io.cdiOut == big, "長い行"); io.cdiOut.clear();
  auto ask = [&](int port, const string& s) { io.out[port].clear(); for (char c : fr(s)) b.fromHost(port, c, now); vector<string> r; for (int k = 0; k < 200; k++) { b.poll(++now); for (auto& x : lines(io.out[port])) if (x[0] != 'T') r.push_back(x); } return r; };
  auto i = ask(0, "LI,1,1798476455"); CK(i.size() == 1 && sp(i[0])[3] == "1", "LI %s", i.empty() ? "" : i[0].c_str()); auto l = sp(ask(0, "LL,2,0")[0]); CK(l.size() == 11, "LL");
  vector<uint8_t> v; uint32_t s0 = stoul(l[4]), s1 = stoul(l[5]); static const string A = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
  for (uint32_t s = s0; s <= s1; s++) { vector<uint8_t> x; for (;;) { auto r = ask(0, "LR,9," + to_string(s) + "," + to_string(x.size()) + ",8"); auto z = sp(r.back()); CK(z[0] == "L", "LRの終わり"); for (size_t k = 0; k + 1 < r.size(); k++) { auto d = sp(r[k]); CK(d[0] == "D" && stoul(d[2]) == x.size(), "順番"); for (size_t q = 0; q < d[3].size(); q += 4) { uint32_t w = 0; int pad = 0; for (int e = 0; e < 4; e++) { char ch = d[3][q + e]; w = w << 6 | (ch == '=' ? (pad++, 0) : A.find(ch)); } for (int e = 0; e < 3 - pad; e++) x.push_back(w >> (16 - 8 * e)); } } if (x.size() >= stoul(z[3])) break; } if (s < s1) x.resize(4096, 0xFF); v.insert(v.end(), x.begin(), x.end()); }
  CK(decode(v).size() == 6000, "取り出した点 %zu", decode(v).size()); CK(io.cdiOut.empty(), "$LがCDIへ流れた"); CK(ask(0, "LR,3,99999,0,1")[0] == "E,3,12,0", "ない区切り"); CK(ask(0, "LZ,3")[0] == "E,3,11,0", "知らない命令"); CK(ask(1, "LL,4,7")[0] == "E,4,12,0", "ない走行（USB）");
  auto M = [&](const string& x) { for (char c : fr(x)) b.fromMeter(c, now); }; M("MD,d,453,254378,120,9000,0,0,3,1,1,0,-1"); for (int k = 0; k < 6; k++) T(true); M("MD,d,460,254378,120,9000,0,0,3,1,1,0,-1"); T(true); for (int k = 0; k < 30; k++) T(true); RideInfo r; b.log.ride(0, &r); auto o = decode(dump(b.log, r)); CK(o.back().spd == 460, "速度"); for (int k = 0; k < 6; k++) T(true); M("MD,d,-1,254378,120,9000,0,0,3,1,1,0,-1"); for (int k = 0; k < 30; k++) T(true); b.log.ride(0, &r); CK(decode(dump(b.log, r)).back().spd == -1, "速度が不明の時");
  { // 項目が増えた長い行（今の15項目が全部いっぱいの桁）と、もっと増えた時。中継で切れず、速度とオドも今までどおり
    for (string tail : {string(",13000,2,999999,10,255,2,2,1439,199,59999,400,6"), string(",13000,2,999999,10,255,2,2,1439,199,59999,400,6,1,1,0,1,100") + string(180, '7')}) { string m = fr("MD,d,1234,999999,99999" + tail); io.out[0].clear(); io.out[1].clear(); now += 400; for (char c : m) b.fromMeter(c, now); CK(io.out[0] == m && io.out[1] == m, "長いMDが切れた %zu字", m.size()); T(true); T(true); }
    for (int k = 0; k < 30; k++) T(true); b.log.ride(0, &r); CK(decode(dump(b.log, r)).back().spd == 1234, "長いMDの速度"); }
  for (long k = 0; k < 2000000; k++) { char c = k % 3 ? "$L,MDd0129*AF\n"[R() % 14] : (char)R(); int w = R() % 3; if (w == 0) b.fromHost(R() % 2, c, now); else if (w == 1) b.fromCdi(c, now); else b.fromMeter(c, now); if (k % 50 == 0) { b.poll(++now); io.out[0].clear(); io.out[1].clear(); io.cdiOut.clear(); io.mOut.clear(); } }
  puts("OK  橋渡し: CDIとのやりとりはそのまま、ログは取り出して全点一致、でたらめな受信200万文字で壊れない");
}
int main(int c, char** v) { string w = c > 1 ? v[1] : ""; if (w == "" || w == "basic") basic(); if (w == "" || w == "ring") ring(); if (w == "" || w == "power") power(); if (w == "" || w == "bad") badflash(); if (w == "" || w == "bridge") bridge(); printf("%d個の検査、NG %d\n", okN, ng); return ng ? 1 : 0; }
