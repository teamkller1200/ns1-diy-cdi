// 早すぎる点火を、回転域とノイズの種類ごとに数える。
//   g++ -std=c++17 -O2 -I ns1_cdi test/test_early.cpp -o t && ./t noise|accel|kick|calib [回数]
//   別の版を試す時は -I の前のフォルダを変える。判定: 上限25度 + 0.5度を超えたら「早すぎ」
#ifndef WID7
#define WID7 4.0   // 本物のD7の幅（度）。仮
#endif
#include "tracker.h"
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <cmath>
#include <random>
#include <vector>
#include <algorithm>
#include <functional>
using namespace std; static mt19937 R; static double U(double a, double b) { return a + (b - a) * (R() / 4294967296.0); }
static double DC(double r) { int i = r / 500; if (i >= 30) return cfg::DEFAULT_CURVE[30]; return cfg::DEFAULT_CURVE[i] + (cfg::DEFAULT_CURVE[i + 1] - cfg::DEFAULT_CURVE[i]) * (r / 500 - i); }
struct Spark { double adv, want, rpm; bool noisy; };
struct Sim {
  Tracker k{}; double t = 0.01, th = 200, rpm, f, fire = -1, lastFire = -1; uint32_t lastEv = 0; vector<Spark> out; double refA, statA; bool d7 = true; long revs = 0; bool mark = false;
  Sim(double r) : rpm(r), refA(cfg::REF_ANGLE / 10.), statA(cfg::STATIC_ANGLE / 10.) { k.reset(); k.miss = k.noise = 0; setf(1500); }
  void setf(double r) { double a = DC(r); f = (cfg::REF_ANGLE - a) / 3600;
#ifdef NS1_V2
    k.margin = margin_for((int16_t)a);
#endif
  }
  uint32_t tk(double s) { uint32_t q = (uint32_t)(uint64_t)(s * 2e6); if ((int32_t)(q - lastEv) <= 0 && lastEv) q = lastEv + 1; return lastEv = q; }
  void arm(double at) { if (fire >= 0) return; if (lastFire >= 0 && at - lastFire < cfg::MIN_SPARK_GAP_US * 1e-6) return; fire = lastFire = at; }
  void lead(double s) { Act a = k.lead(tk(s)); if (a == A_NONE) return; if (a == A_STATIC && k.period > TICKS_PER_MIN / 300) return;
    double d = k.predict() / 2e6 * (a != A_RUN ? double(cfg::REF_ANGLE - cfg::STATIC_ANGLE) / 3600 : f);
#ifdef NS1_V2
    if (k.redo && fire > s) { fire = -1; lastFire = -1; }
    if (k.redo && fire < 0 && lastFire > 0) return;   // もう飛んだ後
#endif
    arm(s + d); }
  double tick = 0;
  void trail(double s, double w) {                    // w = パルスの幅
#ifdef NS1_V2
    double h = k.hold7((uint32_t)(uint64_t)(s * 2e6)) / 2e6; if (w < h) return;
    if (h > 0) { q.push_back({s + h, 2, 0}); return; }
#endif
    if (k.trail(tk(s)) == A_STATIC) arm(s); }
  void late7(double s, double t0) { uint32_t u = (uint32_t)(uint64_t)(t0 * 2e6); if (k.trail(u) == A_STATIC) arm(s); }
  struct Ev { double t; int k; double w = 30e-6; }; vector<Ev> q, hold;                     // ノイズ（絶対時刻）
  // 1歩進める。rpmは呼ぶ側が変える。ノイズは noiseAt(角度) で入れる
  bool noL = false, noT = false; double tDone = 0;
  void step(double DA, function<void(double, double, double)> noise) {
    double dt = DA / 6 / rpm; Ev ev[16]; int n = 0; auto cr = [&](double x) { while (x < th) x += 360; return x < th + DA ? t + (x - th) / DA * dt : -1; };
    double a = cr(360 - refA), b = cr(360 - statA); if (a >= 0 && !noL) ev[n++] = {a, 0}; if (b >= 0 && d7 && !noT) ev[n++] = {b, 1, WID7 / 6. / rpm};
    if (noise) noise(th, t, dt);
    for (size_t i = 0; i < q.size();) if (q[i].t < t + dt) { if (n < 16) ev[n++] = q[i]; q.erase(q.begin() + i); } else i++;
    sort(ev, ev + n, [](const Ev& x, const Ev& y) { return x.t < y.t; });
    auto chk = [&](double lim) { if (fire >= 0 && fire <= lim) { double a = 360 - (th + (fire - t) / dt * DA); if (a < -180) a += 360; if (a > 180) a -= 360; fire = -1; if (k.period) setf(1.2e8 / k.period); out.push_back({a, DC(rpm) / 10., rpm, mark}); } };
    for (int i = 0; i < n; i++) { chk(ev[i].t); if (ev[i].k == 0) lead(ev[i].t); else if (ev[i].k == 1) { trail(ev[i].t, ev[i].w); while (q.size() && q.back().k == 2) { Ev h = q.back(); q.pop_back(); h.w = ev[i].t; hold.push_back(h); } } }
    for (size_t i = 0; i < hold.size();) if (hold[i].t < t + dt) { chk(hold[i].t); late7(hold[i].t, hold[i].w); hold.erase(hold.begin() + i); } else i++;
    chk(t + dt); t += dt; th += DA;
#ifdef NS1_V2
    if (t - tick > .032768) { tick = t; k.tick(); }
#endif
    if (th >= 360) th -= 360, revs++;
    if (k.state != ST_STOP && k.state != ST_LOST && (uint32_t)(uint64_t)(t * 2e6) - k.c1 >= k.patience()) k.reset();
  }
};
static const double RP[] = {400, 700, 1100, 1500, 2000, 3000, 5000, 7000, 9000, 11000, 13000};
static const char* NK[] = {"D4に1発だけ（全部の位置）", "D4に毎回転1発、位置ばらばら", "D4に毎回転1発、位置固定", "D4とD7に同時、毎回転1発、位置ばらばら", "D4の本物が時々抜け、ノイズもばらばら", "D7だけに毎回転1発、位置ばらばら", "D4とD7に同時、1発だけ（全部の位置）"};
static double jit(double r) { return r < 1300 ? .03 : r < 3000 ? .01 : .003; }
int main(int c, char** v) {
  const string m = c > 1 ? v[1] : "noise"; const int N = c > 2 ? atoi(v[2]) : 300; double miscal = c > 3 ? atof(v[3]) : 0; int bad = 0;
  if (m == "noise") for (int d = 1; d >= (miscal ? 1 : 0); d--) for (int kind = 0; kind < 7; kind++) { if (!d && (kind == 3 || kind == 5 || kind == 6)) continue;
      printf("\n%s%s\n  回転   最も早い  25度超/ノイズ1000発  抜けた火花%%  カーブどおり%%\n", d ? "" : "[D7なし] ", NK[kind]);
      for (double rp : RP) { double worst = -99; long early = 0, nz = 0, ok = 0, tot = 0; double need = 0; int runs = kind == 0 || kind == 6 ? max(N, 720) : N;
        for (int s = 0; s < runs; s++) { R.seed(s * 977 + kind); Sim z(rp); z.refA += miscal; z.d7 = d; double base = rp; int REV = kind == 0 || kind == 6 ? 12 : 60, W = max(45., d ? 0 : 0.6 * rp / 60); double pos = kind == 0 || kind == 6 ? s * 360. / runs : U(0, 360); long lastR = -1; bool hit = false;
          while (z.revs < W + REV) { bool on = z.revs >= W && (kind == 0 || kind == 6 ? z.revs == W : z.revs < W + REV - 5); z.mark = z.revs >= W;
            if (z.revs != lastR) { lastR = z.revs; z.rpm = base * (1 + U(-1, 1) * jit(rp)); hit = false; if (kind != 0 && kind != 6 && kind != 2) pos = U(0, 360); z.noL = on && kind == 4 && R() % 4 == 0; }
            z.step(2.5, [&](double th, double t, double dt) { if (on && !hit && pos >= th && pos < th + 2.5) { hit = true; nz++; double x = t + (pos - th) / 2.5 * dt; if (kind != 5) z.q.push_back({x, 0}); if (kind == 3 || kind == 5 || kind == 6) z.q.push_back({x + (kind == 5 ? 0 : U(-2e-6, 60e-6)), 1}); } }); }
          for (auto& o : z.out) if (o.noisy) { tot++; if (o.adv > worst) worst = o.adv; if (o.adv > 25.5) early++; if (fabs(o.adv - o.want) < 1.5) ok++; } need += REV; }
        printf("%6.0f %8.1f度 %12.1f %14.1f %14.1f\n", rp, worst, early * 1000. / nz, 100 * (1 - tot / need), 100. * ok / tot); bad += early > 0; } }
  if (m == "accel") { for (int d = 1; d >= 0; d--) for (double A : {2000., 5000., 10000., 20000., 36000.}) for (double r0 : {1300., 3000., 6000.}) { long tot = 0, late = 0; double worst = 0, sum = 0, need = 0, early = -99;
        for (int s = 0; s < N; s++) { R.seed(s + 5); Sim z(r0); z.d7 = d; z.th = U(0, 360); long h = 45; long r1 = 0; while (z.rpm < 12500) { if (z.revs >= h) { if (!z.mark) r1 = z.revs; z.mark = true; z.rpm += A * (2.5 / 6 / z.rpm); } z.step(2.5, nullptr); } need += z.revs - r1;
          for (auto& o : z.out) if (o.noisy) { tot++; double e = o.want - o.adv; if (e > 1.5) late++; worst = max(worst, e); early = max(early, o.adv); sum += e; } }
        printf("%s毎秒%5.0f回転で加速 %4.0fから: カーブより1.5度以上遅い回 %5.1f%%  最大%.1f度遅れ  平均%.2f度  最も早い%.1f度  抜け%.1f%%\n", d ? "" : "[D7なし] ", A, r0, 100. * late / tot, worst, sum / tot, early, 100 * (1 - tot / need)); } }
  if (m == "kick") for (double dens : {.05, .2}) for (int wc = 0; wc < 4; wc++) for (int kind = wc ? 2 : 0; kind < 4; kind++) { if (!wc && kind) continue; double worst = -99; long e18 = 0, tot = 0, ns = 0, first = 0; const char* K[] = {"なし", "D4", "D7", "D4とD7同時"}; const char* W[] = {"", "15〜60us", "60〜500us", "0.5〜3ms"};
      if (!wc && dens > .1) continue;
      for (int s = 0; s < N * 10; s++) { R.seed(s + 9); Sim z(150); z.th = U(0, 360); double pk = U(300, 900), nx = z.t + U(0, 2 * dens), t0 = z.t; while (z.t - t0 < 0.7) { double u = z.t - t0, e0 = u < .12 ? 120 + (pk - 120) * u / .12 : pk * (1 - (u - .12) / .6); double x = z.th > 180 ? z.th - 360 : z.th; z.rpm = max(60., e0 * (1 - .45 * exp(-x * x / 1200))); z.mark = true;
          z.step(2.5, [&](double, double t, double dt) { if (kind && nx < t + dt) { ns++; double w = wc == 1 ? U(15e-6, 60e-6) : wc == 2 ? U(60e-6, 500e-6) : U(500e-6, 3e-3); if (kind != 2) z.q.push_back({nx, 0, w}); if (kind != 1) z.q.push_back({nx + U(-2e-6, 60e-6), 1, w}); nx += U(.1, 1.9) * dens; } }); }
        for (auto& o : z.out) { tot++; if (o.adv > 15) e18++; worst = max(worst, o.adv); } if (z.out.size()) first++; }
      printf("ノイズ %s %s 平均%.2f秒に1発: 火花の出たキック%5.1f%%  1000キックあたり 火花%5.0f  15度より早い%4.0f  最も早い%.1f度\n", K[kind], W[wc], dens, 10. * first / N, 100. * tot / N, 100. * e18 / N, worst); }
  if (m == "catch") for (double A : {2000., 4000., 8000., 15000.}) for (double r0 : {300., 500., 900.}) { long rv = 0, sp = 0; double hi = -99; int none = 0;   // エンジンがかかって回転が上がる時の抜け。3000回転まで
      for (int s = 0; s < N; s++) { R.seed(s + 3); Sim z(r0); z.th = U(0, 360); while (z.revs < 4) z.step(2.5, nullptr); long r1 = z.revs; z.mark = true; while (z.rpm < 3000) { z.rpm += A * (2.5 / 6 / z.rpm); z.step(2.5, nullptr); } rv += z.revs - r1; long k = 0; for (auto& o : z.out) if (o.noisy) { k++; hi = max(hi, o.adv); } sp += k; none += !k; }
      printf("%4.0f回転から毎秒%5.0f回転で3000まで: %.1f回転のうち点火%.1f回  最も早い%.1f度  1回も飛ばない%d/%d\n", r0, A, (double)rv / N, (double)sp / N, hi, none, N); }
  if (m == "sway") { long rv = 0, sp = 0; double hi = -99;   // 回し続ける始動: 500回転を中心に、圧縮で±25%揺れる
      for (int s = 0; s < N; s++) { R.seed(s + 3); Sim z(500); z.th = U(0, 360); double w = U(20, 60), t0 = z.t; z.mark = true; while (z.t - t0 < 1.5) { z.rpm = 500 + 125 * sin((z.t - t0) * w); z.step(2.5, nullptr); } rv += z.revs; for (auto& o : z.out) { sp++; hi = max(hi, o.adv); } }
      printf("揺れる始動: %.1f回転のうち点火%.1f回  最も早い%.1f度\n", (double)rv / N, (double)sp / N, hi); }
  if (m == "limp") for (int kind = 0; kind < 4; kind++) for (double rp : {1400., 2000., 3000., 5000., 8000., 11000.}) { const char* K[] = {"ノイズなし", "D4にノイズ（毎回転1発）", "D4の本物が10回に1回抜ける", "本物が10回に1回抜け、ノイズも毎回転"}; long tot = 0, e = 0, l = 0, gap = 0; double worst = -99, w2 = 99, need = 0, stop = 0, tend = 0;
      for (int s = 0; s < N; s++) { R.seed(s + 77); Sim z(rp); z.th = U(0, 360); long r0 = -1, lr = -1; double pos = U(0, 360), base = rp, t0 = 0; bool hit = false; while (z.revs < 45 || z.t < .5) { if (z.revs != lr) lr = z.revs, z.rpm = base * (1 + U(-1, 1) * jit(rp) * .5); z.step(2.5, nullptr); } r0 = z.revs; t0 = z.t; z.noT = true; z.mark = true; double T = 4;   // D7がなくなって4秒。回転は火花が出ない分だけ落ちる
        size_t ns0 = z.out.size(); long miss = 0; double lastS = z.t; while (z.t - t0 < T) { if (z.revs != lr) { lr = z.revs; hit = false; pos = U(0, 360); z.noL = kind >= 2 && R() % 10 == 0; bool sp = z.out.size() > ns0; ns0 = z.out.size(); base += (sp ? (base < rp ? 1000 : 0) : -1000) * (60 / base) ; if (base < 700) break; z.rpm = base * (1 + U(-1, 1) * jit(base) * .5); need++; if (!sp) miss++; }
          z.step(2.5, [&](double th, double t, double dt) { if ((kind == 1 || kind == 3) && !hit && pos >= th && pos < th + 2.5) { hit = true; z.q.push_back({t + (pos - th) / 2.5 * dt, 0}); } }); }
        for (auto& o : z.out) if (o.noisy) { tot++; worst = max(worst, o.adv); w2 = min(w2, o.adv); if (o.adv > 25.5) e++; if (o.adv < 0) l++; } if (base < 700 || z.k.state != ST_RUN) stop++; tend += base; }
      printf("%s %5.0f回転でD7なし: 火花%.0f%%  最も早い%.1f度 25度超 1000回転に%.2f回  最も遅い%.1f度  4秒後%.0f回転  止まった%.1f%%\n", K[kind], rp, 100 * tot / need, worst, 1000. * e / need, w2, tend / N, 100. * stop / N); }
  return 0;
}
