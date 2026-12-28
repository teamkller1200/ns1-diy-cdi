// 信号の見分け（tracker.h）を、何万通りもの「乱れ」で試す。クランクの角度に対して、いつ火が飛ぶかを数える。
//   g++ -std=c++17 -O2 -I ns1_cdi test/test_tracker.cpp -o t && ./t [1種類あたりの回数]
#ifndef TRK
#define TRK "tracker.h"
#endif
#include TRK
#include <cstdio>
#include <cstdlib>
#include <cmath>
#include <random>
#include <string>
using namespace std; static mt19937 R; static double U(double a, double b) { return a + (b - a) * (R() / 4294967296.0); }
static int16_t DC(double r) { int i = r / 500; if (i >= 30) return cfg::DEFAULT_CURVE[30]; return cfg::DEFAULT_CURVE[i] + (cfg::DEFAULT_CURVE[i + 1] - cfg::DEFAULT_CURVE[i]) * (r / 500 - i); }
struct Res { int early = 0, late = 0, half = 0; double worst = -99, back = 0; bool stuck = false, silent = false; int endState = 0; double rpmSeen = 0; };
static bool verbose = false;
// kind: 0=回転を一瞬で飛ばす 1=急な空吹かし 2=D7が一時的に来ない 3=D4が間引かれる 4=D4にノイズ 5=両方が一時的に切れる 6=D7にノイズ 7=全部まぜる
static Res one(int kind, bool noD7, uint32_t seed) {
  R.seed(seed); Tracker k{}; k.reset(); k.miss = k.noise = 0; Res z; double t = 0.01, ang = U(0, 360), rpm = 400, r0 = U(1300, 11000), r1 = U(1300, 13500); if (kind == 0) { static const double S[] = {600, 1500, 3000, 6000, 12000}; r0 = S[R() % 5]; r1 = S[R() % 5]; }
  double f = double(cfg::REF_ANGLE - DC(1500)) / 3600, fire = -1, lastFire = -1; int phase = 0; double tPhase = 0; int revs = 0, dist = 1 + R() % 60, okRun = 0, distRev = 0; int every = 2 + R() % 3, nn = 1 + R() % 3; double na[3] = {U(0, 360), U(0, 360), U(0, 360)}, nd = U(0, 360); bool rnd = R() % 2, fixedN = R() % 2;
  double blipA = U(5000, 36000); double tEnd = 1e9; uint32_t lastEv = 0;
  auto tick = [&](double s) { return (uint32_t)(uint64_t)(s * 2e6); };
  auto doFire = [&](double at) { if (lastFire >= 0 && at - lastFire < cfg::MIN_SPARK_GAP_US * 1e-6) return; if (fire >= 0) return; fire = at; lastFire = at; };
  auto lead = [&](double s) { uint32_t q = tick(s); if (q == lastEv) q++; lastEv = q; Act a = k.lead(q); if (a == A_NONE) return; if (a == A_STATIC && k.period > TICKS_PER_MIN / 300) return; 
#ifdef NS1_V2
    if (k.redo && fire > s) { fire = lastFire = -1; } else if (k.redo && lastFire > 0) return;
#endif
    double fr = a != A_RUN ? double(cfg::REF_ANGLE - cfg::STATIC_ANGLE) / 3600 : f; doFire(s + k.predict() / 2e6 * fr); };
  auto trail = [&](double s) { uint32_t q = tick(s); if (q == lastEv) q++; lastEv = q; if (k.trail(q) == A_STATIC) doFire(s); };
#ifdef NS1_V2
  double tck = 0;
#endif
  auto upd = [&] { if (k.period) f = double(cfg::REF_ANGLE - DC(TICKS_PER_MIN / (double)k.period)) / 3600; };
  const double DA = 2.5;
  while (t < tEnd) {
    if (phase == 0) { rpm += (r0 > rpm ? 3000 : -3000) * (DA / 6 / rpm); if (fabs(rpm - r0) < 60) { rpm = r0; if (!tPhase) tPhase = t; if (t - tPhase > .35 + 0.02 * (seed % 7)) { phase = 1; tPhase = t; distRev = 0; if (kind == 0) { rpm = r1; } } } }
    else if (phase == 1) { bool sp = kind == 1 || kind == 2 || kind == 5 || kind == 7; if (sp) { double A = r1 > rpm ? blipA : -blipA / 2; double n = rpm + A * (DA / 6 / rpm); rpm = (A > 0) == (n > r1) ? r1 : n; } if (distRev >= dist && (!sp || rpm == r1)) { phase = 2; tPhase = t; tEnd = t + max(1.2, 330 * 60 / rpm); } }
    double a1 = ang + DA, dt = DA / 6 / rpm, t1 = t + dt; bool D = phase == 1; auto at = [&](double x) { return t + (x - ang) / DA * dt; };
    struct Ev { double t; int k; } ev[8]; int n = 0; auto cross = [&](double x) { return (ang <= x && x < a1) || (ang <= x + 360 && x + 360 < a1); }; auto tm = [&](double x) { return at(x >= ang ? x : x + 360); };
    bool cut = D && (kind == 5 || (kind == 7 && revs % 11 < 3)); bool noL = cut || (D && (kind == 3 || kind == 7) && (rnd ? R() % 144 == 0 || revs % every : revs % every) && (kind == 3 || revs % 5 == 0)); bool noT = noD7 || cut || (D && (kind == 2 || (kind == 7 && revs % 7 < 3)));
    if (cross(325) && !noL) ev[n++] = {tm(325), 0}; if (cross(350) && !noT) ev[n++] = {tm(350), 1};
    if (D && (kind == 4 || kind == 7)) for (int i = 0; i < nn; i++) if (cross(na[i])) { ev[n++] = {tm(na[i]), 0}; if (!fixedN) na[i] = U(0, 360); }
    if (D && (kind == 6 || kind == 7) && !noD7 && cross(nd)) { ev[n++] = {tm(nd), 1}; if (!fixedN) nd = U(0, 360); }
    for (int i = 0; i < n; i++) for (int j = i + 1; j < n; j++) if (ev[j].t < ev[i].t) swap(ev[i], ev[j]);
    auto spark = [&](double lim) { if (fire >= 0 && fire <= lim) { double a = 360 - (ang + (fire - t) / dt * DA); if (a < 0) a += 360; if (a > 180) a -= 360; fire = -1; upd(); double want = DC(rpm) / 10.; bool okA = a > cfg::STATIC_ANGLE / 10. - 1.5 && a < max(want, cfg::STATIC_ANGLE / 10.) + 1.5; bool exact = fabs(a - want) < .6 || (rpm < cfg::CRANK_EXIT_RPM + 100 && fabs(a - 10) < .6);
        if (phase >= 1 || k.state == ST_RUN) { if (a > 25.5) { z.early++; if (a > z.worst) z.worst = a; } else if (a < 3) z.late++; else if (!okA) z.half++; }
        if (phase == 2) { if (exact) okRun++; else okRun = 0, z.back = t - tPhase; if (verbose) printf("  t=%.4f 点火%.1f度 実際%.0f回転 見立て%.0f state=%d absent=%d\n", t - tPhase, a, rpm, k.period ? 1.2e8 / k.period : 0, k.state, k.absent); } } };
    for (int i = 0; i < n; i++) { spark(ev[i].t); if (ev[i].k) trail(ev[i].t); else lead(ev[i].t); }
    spark(t1); t = t1;
#ifdef NS1_V2
    if (t - tck > .032768) { tck = t; k.tick(); }   // この試験では、始動時のD7の幅の確認は入れない（長いノイズとして扱う）
#endif
    ang = a1; if (ang >= 360) { ang -= 360; revs++; if (phase == 1) distRev++; }
    if (k.state != ST_STOP && k.state != ST_LOST && tick(t) - k.c1 >= k.patience()) { bool l = k.state == ST_RUN; k.reset(); if (l) k.state = ST_LOST; }
  }
  z.endState = k.state; z.rpmSeen = k.period ? 1.2e8 / k.period : 0; if (okRun < 15) { z.stuck = lastFire > t - 10 * 60 / rpm; z.silent = !z.stuck; } return z;
}
int main(int c, char** v) {
  int N = c > 1 ? atoi(v[1]) : 20000; if (c > 3) { verbose = true; Res z = one(atoi(v[2]), atoi(v[3]), atoi(v[4])); printf("stuck=%d silent=%d 見立て%.0f\n", z.stuck, z.silent, z.rpmSeen); return 0; }
  const char* nm[] = {"回転を一瞬で飛ばす", "急な空吹かし", "D7が一時的に来ない", "D4が間引かれる", "D4にノイズ", "両方が一時的に切れる", "D7にノイズ", "全部まぜる"}; int bad = 0;
  printf("%-34s %8s %8s %10s %12s %10s %12s\n", "乱れ", "固着", "無点火", "早すぎ/回", "1通りの最多", "最も早い", "遅すぎ/回");
  #ifdef NS1_V2
  const int ND = 1;   // 次の版はD7なしでは始動しない。走行中にD7がなくなる場合は test_early の limp で見る
#else
  const int ND = 2;
#endif
  for (int d = 0; d < ND; d++) for (int k = 0; k < 8; k++) { if (d && (k == 2 || k == 6)) continue; int st = 0, si = 0, mx = 0, ex = -1; long e = 0, l = 0; double w = -99, bk = 0; for (int i = 0; i < N; i++) { Res z = one(k, d, i + 1); st += z.stuck; si += z.silent; if ((z.stuck || z.silent) && ex < 0) ex = i + 1; e += z.early; l += z.late; if (z.early > mx) mx = z.early; if (z.worst > w) w = z.worst; if (!z.stuck && !z.silent && z.back > bk) bk = z.back; }
    printf("%s%s: 固着%d 無点火%d 早すぎ計%ld 最多%d 最も早い%.0f度 遅すぎ計%ld 復帰まで最長%.2f秒%s\n", d ? "[D7なし] " : "", nm[k], st, si, e, mx, w, l, bk, ex > 0 ? (" 例" + to_string(ex)).c_str() : ""); bad += st + si; }
  printf("固着と無点火の合計 %d\n", bad); return bad != 0; }
