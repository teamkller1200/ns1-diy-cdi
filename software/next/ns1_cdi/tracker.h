// ピックアップの信号が本物かどうかを見分けて、回転数と「次にどう点火するか」を決める。
// 時間の単位は 0.5us（Timer1を8分周）。割り込みの中で動くので、割り算はここに置かない。
#pragma once
#define NS1_V2    // 試験用の印: 次の版の見分け方
#include "core.h"

constexpr uint32_t TICKS_PER_MIN = 120000000UL;
constexpr uint32_t P_MIN = TICKS_PER_MIN / cfg::RPM_VALID_MAX, P_MAX = TICKS_PER_MIN / cfg::RPM_VALID_MIN;
constexpr uint32_t P_FAST = TICKS_PER_MIN / 1500;   // これより速ければ「回っている最中の再同期」
constexpr uint32_t P_EXIT = TICKS_PER_MIN / cfg::CRANK_EXIT_RPM, P_ENTER = TICKS_PER_MIN / cfg::CRANK_ENTER_RPM;
constexpr uint32_t P_800 = TICKS_PER_MIN / 800, P_1800 = TICKS_PER_MIN / 1800;
constexpr uint32_t P_LIMP_MIN = TICKS_PER_MIN / cfg::LIMP_MIN_RPM, P_LIMP = TICKS_PER_MIN / cfg::LIMP_MAX_RPM;
constexpr uint16_t frac16(int16_t a) { return ((uint32_t)a * 65536UL + 1800) / 3600; }
constexpr uint32_t F_GAP = ((uint32_t)(cfg::REF_ANGLE - cfg::STATIC_ANGLE) * 65536UL) / 3600;   // D4からD7までの角度

// 予想よりこれ以上早く来たD4は、カーブで飛ばさずD7を待つ。早く飛んでも ADV_MAX を超えない幅。狭すぎると普通の揺れで引っかかるので下限を付ける
constexpr int16_t EARLY_MIN = 30, EARLY_MAX = 80;         // 0.1度
constexpr uint16_t margin_for(int16_t adv) { return frac16(cfg::ADV_MAX - adv < EARLY_MIN ? EARLY_MIN : cfg::ADV_MAX - adv > EARLY_MAX ? EARLY_MAX : cfg::ADV_MAX - adv); }
constexpr uint32_t F_LIMP = frac16(cfg::LIMP_WINDOW);

enum Act : uint8_t { A_NONE, A_STATIC, A_RUN, A_LIMP };   // A_STATIC: D7の瞬間に点火  A_RUN: D4から計ってカーブで点火  A_LIMP: D4から計って固定の遅い角度で点火

// D4 = 先に来るパルス、D7 = 後から来るパルス。
//  始動と低回転: 「D4の後、決まった角度でD7が来た」時だけ本物とみなし、D7の瞬間に点火する。D7なしでは始動しない。
//  回っている時: D4から時間を計って点火し、後から来るD7で答え合わせをする。
//    予想より早いD4、前の回がD7で確かめられていないD4では飛ばさず、その回はD7の瞬間に点火する（早すぎることがない）。
//    飛ばす前に、予想にもっと近いD4が来たら、そちらから計り直す。
//  走っている途中でD7が1つも来なくなった時: D7で確かめた位置を引き継いでいる間だけ、固定の遅い角度で点火を続け、回転の上限をゆっくり下げる。
//    位置を見失ったら、D7が戻るまで点火しない。
struct Tracker {
  uint32_t last;      // 基準にしているD4の時刻
  uint32_t period, prev;
  uint32_t t7;        // 最後にD7が来た時刻
  uint32_t e7, raw7;  // D7が立ち上がった時刻（短すぎて捨てた分も含む）と、その間隔
  uint32_t c0, c1;    // 直近2つのD4の時刻（まだ信用していない分も含む）
  uint32_t t7c, p7, q7; // 答えの合ったD7の時刻と、その間隔（今回、前回）。D4のノイズの影響を受けない
  uint32_t lc, pc;    // 最後にD7で確かめたD4の時刻と、その時の1回転
  uint32_t cand;      // D7なしの時: 予想から外れて来たD4の時刻
  uint32_t cap;       // D7なしの時の回転の上限（1回転の時間）
  int32_t off;        // 基準にしたD4が、予想から何ティックずれていたか
  uint16_t margin;    // 早さの許し幅（1回転に対する1/65536）。点火のたびに入れ直す
  uint16_t miss, noise; bool noisy;
  uint8_t state, out, rej, bad, sus, hold, absent;
  uint8_t even7, drop7; // D7の間隔がそろっている回数 / 短すぎて捨て続けている回数
  uint8_t alt;        // 今の見立てとは違うが、D4の間隔とD7の位置どうしはそろっている回数
  uint8_t both;       // 始動と低回転: D4とD7がほぼ同時に来た回が続いた数
  uint8_t skip;       // 1つ読み落とした、とみなした回が続いた数
  uint8_t lost7;      // D7が1つも来なかった回が続いた数
  uint8_t wait, strike; // D7なしの時: 点火を再開するまでの回数 / 予想から外れた回数
  bool have, seen, any7; // have: 基準あり  seen: 前のD4の後に、合うD7が来た  any7: 前のD4の後に、何でもいいからD7が来た
  bool near, defer;   // near: この1回転の後ろ半分に余分なパルスが来た  defer: D4では点火せず、D7が合うのを待っている
  bool redo;          // 予約した点火を、今のD4から計り直す
#ifdef NS1_BENCH
  bool naive;         // 机上のノイズの試験だけ: 守りを切って、早い点火を計れることを確かめる
#else
  static constexpr bool naive = false;
#endif
  Act act;            // 基準にしたD4で返した答え

  void clear() { have = seen = any7 = near = defer = redo = false; period = prev = p7 = q7 = 0; out = rej = bad = alt = skip = lost7 = wait = strike = 0; cand = 0; act = A_NONE; }
  // 「D7なし」は、知らせたら数え直す（記録はXで消すまで残る）。まだ知らせていない途中の数は残す（短いキックを繰り返しても気づけるように）
  void reset() { clear(); noisy = false; sus = hold = both = 0; if (absent >= NO_D7) absent = 0; margin = margin_for(cfg::ADV_MAX); cap = P_MIN; state = ST_STOP; }
  void unlock() { clear(); state = ST_SYNC; }
  bool limp() const { return state == ST_RUN && lost7 >= LIMP_AFTER; }
  static constexpr uint8_t NO_D7 = 8;                     // D7が1つも来ないままD4がこれだけ来たら「D7なし」を知らせる
  static constexpr uint32_t NO_D7_TIME = 600000;          // 0.3秒。D4にノイズが多い時、数だけで決めないため
  static constexpr uint8_t LIMP_AFTER = 8;                // これだけ続いたら、回転の上限を下げ始める
  static constexpr uint32_t BOTH = 300;                   // 150us。一番速く回っていても、本物の間は260us以上ある

  // 回っている時に「早すぎる」とみなす境目。急加速で本物が引っかかっても、D7が来た瞬間に点火できる。
  uint32_t lower() const { const uint32_t p = period; return sus ? p - (p >> 4) : p - (p >> 3); }
  // いまの1回転にかかりそうな時間。前の2回転の変化をのばす（±1/8まで）
  uint32_t predict() const {
    int32_t d = (int32_t)(period - prev) / 2; const int32_t m = period >> 3;
    return period + (d > m ? m : d < -m ? -m : d);
  }
  static uint32_t ahead(uint32_t p, uint32_t q) {         // 前の2回転の変化をそのままのばした、次の1回転
    int32_t d = q ? (int32_t)(p - q) : 0; const int32_t m = p >> 3;
    if (d < 0 && p > P_1800) return p;                    // アイドルの揺れを「加速中」と取らない
    return p + (d > m ? m : d < -m ? -m : d);
  }
  static uint32_t part(uint32_t p, uint32_t f) { return (p >> 2) * f >> 14; }   // 1回転のf/65536
  // 予想より何ティック早いか（許し幅を引いた残り）。D4の間隔と、D7からの間隔の両方で見て、大きい方
  uint32_t too_early(uint32_t t) const {
    const uint32_t m = part(period, margin);
    const uint32_t e = ahead(period, prev), a = t - last + m;
    uint32_t x = a < e ? e - a : 0;
    if (p7) { const uint32_t e7 = ahead(p7, q7), b = t - t7c + part(e7, F_GAP) + m; if (b < e7 && e7 - b > x) x = e7 - b; }
    return x;
  }
  void good7(uint32_t t, bool again) {                    // 答えの合ったD7。1回転に2つ来たら後の方
    const uint32_t d = t - t7c;
    if (again && p7) p7 += d;
    else { q7 = p7; p7 = d > period >> 1 && d < period + (period >> 1) ? d : d > period + (period >> 1) && d < period * 2 + (period >> 1) ? d >> 1 : 0; }   // 1回転分か、1つ抜けた2回転分だけ使う
    t7c = t; lc = last; pc = period;
  }
  static bool gap_ok(uint32_t w, uint32_t p, bool tight) {
    const uint32_t g = part(p, F_GAP);
    return tight ? w > g - (g >> 2) && w < g + (g >> 2) : w > g - (g >> 2) - (g >> 3) && w < g * 2 + (g >> 1);
  }
  // D7の立ち上がりごとに1回呼ぶ。始動と低回転の時、D7がこれだけ続いて初めて本物とみなす（800回転以下は CRANK_HOLD 度ぶん、上はその半分。60us〜2ms）。0なら待たない
  uint32_t hold7(uint32_t t) {
    const uint32_t raw = t - e7, r = raw7; e7 = t; raw7 = raw;
    if (raw > r - (r >> 2) && raw < r + (r >> 2)) { if (even7 < 255) even7++; } else even7 = 0;
    if (state == ST_RUN || state == ST_STOP || state == ST_LOST) return 0;
    if (drop7 < 255) drop7++;                             // 本物と認めたら0に戻る
    // この組だけでつじつまが合う（D4どうしの間隔 = D7どうしの間隔で、D4からD7までも合う）なら、かかって急に速くなった時
    const uint32_t d4 = c1 - c0;
    const bool fit = d4 > raw - (raw >> 3) && d4 < raw + (raw >> 3) && gap_ok(t - c1, raw, false);
    if (period && drop7 > 4 && even7 >= 3 && raw < period) { have = false; period = 0; }   // 基準が古すぎる
    // まだ分からない時は、D7の間隔がそろうまで400回転とみなす
    const uint32_t p = fit && (!period || raw < period) ? raw : period ? period : even7 >= 2 || raw > P_800 * 2 ? raw : P_800 * 2;
    if (p < P_FAST) return 0;
    const uint32_t h = part(p > P_800 ? p : p >> 1, frac16(cfg::CRANK_HOLD));
    return h > 4000 ? 4000 : h < 120 ? 120 : h;
  }

  Act lead(uint32_t t) {
    redo = false;
    c0 = c1; c1 = t;
   
    if (state == ST_STOP || state == ST_LOST) { state = ST_SYNC; have = false; c0 = t; if (!absent) t7 = t; }
    const uint32_t g = c1 - c0;                           // 止まっている時のぽつぽつとしたノイズ（0.3秒より空く = 200回転より遅い）は数えない
    if (g >= P_MIN && g <= P_MAX >> 1 && absent < NO_D7 && (absent < NO_D7 - 1 || t - t7 > NO_D7_TIME)) absent++;   // 知らせるだけ。D7が来れば0に戻る
    if (state != ST_RUN) return A_NONE;                   // 判断はD7が来た時にする
    const uint32_t dt = t - last;
    uint32_t win = part(period, lost7 ? F_LIMP : margin); win += win >> 1;   // 点火までは10度以上あるので、間に合う
    if (dt < win && off < 0 && !naive) {                            // 基準にしたD4は予想より早かった。こちらの方が予想に近ければ、計り直す
      const int32_t o = off + (int32_t)dt;
      if ((o < 0 ? -o : o) < -off) { last = t; period += dt; off = o; noise++; redo = act != A_NONE; return act; }
    }
    if (dt < lower()) {                                   // 早すぎる = ノイズ
      noise++;
      if (rej < 255) rej++;
      if (dt > period >> 1) near = true;
      return A_NONE;
    }
    if (!seen && (!any7 || limp())) {
      if (!lost7 && defer) { last = lc; prev = period = pc; wait = 2; }   // 前の回のD4は怪しいまま。最後にD7で確かめた位置まで戻って数える
      return act = lead_alone(t, t - last);
    }
    // 早すぎる、遅すぎる、前の回がD7で確かめられていない、のどれかならD7を待つ
    const uint32_t e = ahead(period, prev);
    const bool lt = dt > e + (period >> 4) && dt > period + (period >> 4);
    defer = too_early(t) || lt || !seen || !p7; near = false;
    if (naive) defer = false;
    if (!seen && ++bad >= 3) { unlock(); noisy = true; return A_NONE; }
    seen = any7 = false; rej = 0; wait = 0; off = (int32_t)(dt - e);
    if (dt > period + (period >> 1)) {
      miss++;
      if (++skip >= 3) { unlock(); noisy = true; return A_NONE; }   // 毎回なら、見立ての方が2倍速い
      const uint32_t h = dt >> 1;                         // 1つ読み落としただけか
      defer = true; act = A_NONE;
      if (h > period - (period >> 2) && h < period + (period >> 2)) { last = t; prev = period = h; return A_NONE; }
      unlock(); return A_NONE;
    }
    last = t; prev = period; period = dt; skip = 0;
    if (sus) sus--;
    if (dt > P_ENTER) { state = ST_CRANK; out = 0; return act = A_NONE; }
    return act = defer ? A_NONE : A_RUN;
  }
  // D7が来なくなった時。D7で確かめた位置から、予想どおりにD4が続いている間だけ点火する
  Act lead_alone(uint32_t t, uint32_t dt) {
    const uint32_t e = ahead(period, prev), w = part(period, F_LIMP);
    const uint32_t l = period >> 4;   // 遅い側は+22度まで許す（失火の後の急な減速。遅く飛ぶ分には壊さない）
    const bool in = dt + w > e && dt < e + l, two = dt + w > e * 2 && dt < e * 2 + l;
    if (lost7 < 255) lost7++;
    defer = near = any7 = false; bad = rej = 0; off = 0;
    if (dt > period * 3) { unlock(); noisy = true; return A_NONE; }
    if (!in && !two) {                                    // 予想から外れた。基準は動かさず、次も同じ間隔で来たらそちらへ移る
      const uint32_t g = t - cand; const bool again = cand && g > period - (period >> 3) && g < period + (period >> 3);
      cand = t; act = A_NONE;
      if (dt > e) wait = 2;
      if (!again) return A_NONE;
      strike += 4; if (strike >= 20) { unlock(); noisy = true; return A_NONE; }
      last = t; prev = period = g; wait = 2; cand = 0; return A_NONE;
    }
    cand = 0; last = t; off = (int32_t)(dt - (in ? e : e * 2));
    if (two) { miss++; prev = period = dt >> 1; if (strike) wait = 2; strike += 3; if (strike >= 20) { unlock(); noisy = true; return A_NONE; } }   // 1つ読み落としただけ
    else { prev = period; period = dt; }
    if (period > P_LIMP_MIN) { unlock(); return A_NONE; }
    if (strike) strike--;
    if (wait) { wait--; return A_NONE; }
    if (lost7 >= LIMP_AFTER && period < cap) return A_NONE;                          // 回転の上限
    return A_LIMP;
  }
  // 32.8msごとに呼ぶ。D7なしの間は、その時の回転から上限を毎秒約12%ずつ、LIMP_MAX_RPMまで下げる
  void tick() {
    if (!limp()) cap = P_MIN;
    else if (cap == P_MIN) cap = period < P_LIMP ? period - (period >> 4) : P_LIMP;
    else if (cap < P_LIMP) cap += cap >> 8;
  }
  Act trail(uint32_t t) {
    absent = 0; drop7 = 0;
    if (t - c1 < BOTH && state != ST_RUN) {               // D4とD7がほぼ同時 = 両方の線に乗ったノイズ。毎回なら、D4だけにノイズが重なっている
      if (both < 8) { both++; noise++; t7 = t; return A_NONE; }
    } else both = 0;
    // 今の見立てとは別に、「D4の間隔」と「D4からD7まで」がつじつまの合う組になっているか
    const uint32_t now = c1 - c0;
    const bool pair = state != ST_STOP && state != ST_LOST && now >= P_MIN && now <= P_MAX && gap_ok(t - c1, now, true);
    t7 = t; any7 = true;
    if (state == ST_RUN) {
      if (gap_ok(t - last, period, true)) { good7(t, seen); const bool f = defer; defer = false; seen = true; bad = 0; alt = 0; lost7 = 0; strike = 0; return f ? A_STATIC : A_NONE; }
      if (pair && ++alt >= 2) return relock();            // 違う回転数でそろっている = 見立ての方が間違い
      if (!pair) alt = 0;
      if (c1 == last || limp()) return A_NONE;
      const uint32_t dt = c1 - last;
      if (seen && dt >= P_MIN && gap_ok(t - c1, dt, true)) {   // 両方本物 = 急に加速しただけ。まだ点火していない
        prev = period = dt; last = c1; bad = 0; rej = 0; near = defer = false; off = 0; good7(t, false);
        return A_STATIC;
      }
      if (gap_ok(t - c1, period, true)) {                 // 点火した方がノイズで、捨てた方が本物だった
        period += c1 - last; last = c1; good7(t, seen); seen = true; bad = 0; rej = 0; noisy = true; prev = period; off = 0;
        if (!defer && (sus += 24) >= 64) { state = ST_CRANK; hold = 200; sus = 0; out = 0; have = true; }
        const bool f = defer; defer = near = false; return f ? A_STATIC : A_NONE;
      }
      return A_NONE;
    }
    if (state != ST_SYNC && state != ST_CRANK) return A_NONE;
    if (!have) {                                          // 最初の組は覚えるだけ
      if (t - c1 < P_MAX >> 2) { have = true; last = c1; period = 0; rej = 0; }
      return A_NONE;
    }
    for (uint8_t k = 0; k < 2; k++) {
      const uint32_t c = k ? c0 : c1, dt = c - last;
      if (dt < P_MIN || dt > P_MAX || !gap_ok(t - c, dt, dt < P_FAST)) continue;
      const uint32_t tol = period >> 2;
      const bool same = period && dt + tol >= period && dt <= period + tol;
      rej = 0;
      if (!same && dt < P_FAST) { last = c; period = dt; out = 0; noise++; return A_NONE; }  // 速くてばらばらなら待つ
      last = c; prev = same ? period : dt; period = dt; state = ST_CRANK;
      if (hold) { hold--; out = 0; }
      else if (dt < P_EXIT && same) { if (++out >= 2) { state = ST_RUN; seen = true; bad = 0; alt = 0; off = 0; act = A_NONE; p7 = 0; lost7 = 0; good7(t, false); } }
      else out = 0;
      return A_STATIC;
    }
    noise++;
    if (++rej >= 2 && t - c1 < P_MAX >> 2) { last = c1; period = 0; out = 0; rej = 0; }   // 古い基準にこだわらず、取り直す
    return A_NONE;
  }
  // つじつまの合っている方に乗り換える。この回はD7の瞬間に点火する（早すぎることがない）
  Act relock() {
    const uint32_t c = c1, p = c1 - c0; clear(); last = c; prev = period = p; have = seen = noisy = true; state = ST_CRANK;
    return A_STATIC;
  }
  uint32_t patience() const { return state == ST_RUN ? period * 3 + 20000 : P_MAX + 20000; }  // これだけ来なければ終わり
};
