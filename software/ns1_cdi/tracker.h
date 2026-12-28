// ピックアップの信号が本物かどうかを見分けて、回転数と「次にどう点火するか」を決める。
// 時間の単位は 0.5us（Timer1を8分周）。割り込みの中で動くので、割り算はここに置かない。
#pragma once
#include "core.h"

constexpr uint32_t TICKS_PER_MIN = 120000000UL;
constexpr uint32_t P_MIN = TICKS_PER_MIN / cfg::RPM_VALID_MAX, P_MAX = TICKS_PER_MIN / cfg::RPM_VALID_MIN;
constexpr uint32_t P_FAST = TICKS_PER_MIN / 1500;   // これより速ければ「回っている最中の再同期」
constexpr uint32_t P_EXIT = TICKS_PER_MIN / cfg::CRANK_EXIT_RPM, P_ENTER = TICKS_PER_MIN / cfg::CRANK_ENTER_RPM;

constexpr uint32_t P_1800 = TICKS_PER_MIN / 1800, P_3000 = TICKS_PER_MIN / 3000, P_6000 = TICKS_PER_MIN / 6000;
constexpr uint32_t F_GAP = ((uint32_t)(cfg::REF_ANGLE - cfg::STATIC_ANGLE) * 65536UL) / 3600;   // D4からD7までの角度

enum Act : uint8_t { A_NONE, A_STATIC, A_RUN };

// D4 = 先に来るパルス、D7 = 後から来るパルス。
//  始動と低回転: 「D4の後、決まった角度でD7が来た」時だけ本物とみなし、D7の瞬間に点火する。
//  回っている時: D4から時間を計って点火し、後から来るD7で答え合わせをする。
//    合わなければノイズを基準にしていたと分かるので、正しい方へ戻す。
//    何度も続くなら、D7での点火（早すぎることがない）に落として様子を見る。
//  D7が来ない車体: D4の間隔だけで動く（ノイズには弱くなる）。
//  「D7が来ない」と決めるのは、D7が1つも来ない時だけ。来ているのに合わない時は、基準の方を疑って取り直す。
//  （合わない回を「来ない」と数えていた版は、D7の答え合わせを止めてしまい、3回に1回だけ拾う状態で固まった）
struct Tracker {
  uint32_t last;      // 基準にしているD4の時刻
  uint32_t period, prev;
  uint32_t t7;        // 最後にD7が来た時刻
  uint32_t c0, c1;    // 直近2つのD4の時刻（まだ信用していない分も含む）
  uint8_t state, out, rej, bad, sus, hold, absent;
  bool have, seen;    // have: 基準あり  seen: 前のD4の後にD7が来た
  uint8_t alt;        // 今の見立てとは違うが、D4の間隔とD7の位置どうしはそろっている回数
  bool near, defer;   // near: この1回転の後ろ半分に余分なパルスが来た  defer: D4では点火せず、D7が合うのを待っている
  uint8_t skip;       // 1つ読み落とした、とみなした回が続いた数
  uint8_t even, need; // D4だけの時: 捨てたパルスが等間隔に並んでいた回数 / 点火を始めるのに要るそろった回数
  uint16_t miss, noise; bool noisy;

  void reset() { have = seen = noisy = false; period = prev = 0; out = rej = bad = sus = hold = absent = alt = even = skip = 0; near = defer = false; need = 3; state = ST_STOP; }
  void unlock() { state = ST_SYNC; have = false; out = rej = bad = alt = even = skip = 0; near = defer = false; period = prev = 0; }
  bool d4_only() const { return !cfg::USE_TRAIL || absent >= NO_D7; }
  static constexpr uint8_t NO_D7 = 8;                     // D7が1つも来ないまま、D4がこれだけ来、時間もたったら「D7なし」
  static constexpr uint32_t NO_D7_TIME = 600000;          // 0.3秒。D4にノイズが多い時、数だけで決めないため

  // 回っている時に「早すぎる」とみなす境目。
  // D7があれば厳しめでいい。急加速で本物が引っかかっても、D7が来た瞬間に点火できる。
  // D4だけの時は、遅い回転ほど1回転で大きく加速できるので緩くする。
  uint32_t lower() const {
    const uint32_t p = period;
    if (!d4_only()) return sus ? p - (p >> 4) : p - (p >> 3);
    if (p < P_6000) return p - (p >> 3);
    if (p < P_3000) return p - (p >> 3) - (p >> 4);
    if (p < P_1800) return p - (p >> 2) - (p >> 4);
    return (p >> 1) + (p >> 4);
  }
  // いまの1回転にかかりそうな時間。前の2回転の変化をのばす（±1/8まで）
  uint32_t predict() const {
    int32_t d = (int32_t)(period - prev) / 2; const int32_t m = period >> 3;
    return period + (d > m ? m : d < -m ? -m : d);
  }
  static bool gap_ok(uint32_t w, uint32_t p, bool tight) {
    const uint32_t g = (p >> 2) * F_GAP >> 14;
    return tight ? w > g - (g >> 2) && w < g + (g >> 2) : w > (g >> 1) - (g >> 3) && w < g * 2 + (g >> 1);
  }

  Act lead(uint32_t t) {
    c0 = c1; c1 = t;
    if (state == ST_STOP || state == ST_LOST) t7 = t;
    if (!d4_only() && (absent < NO_D7 - 1 || t - t7 > NO_D7_TIME)) absent++;   // D7が来れば0に戻る
    if (state == ST_STOP || state == ST_LOST) { state = ST_SYNC; have = false; c0 = t; }
    if (state != ST_RUN) {
      if (!d4_only()) return A_NONE;                      // 判断はD7が来た時にする
      return lead_only(t);
    }
    const uint32_t dt = t - last;
    if (dt < lower()) {                                   // 早すぎる = ノイズ
      noise++;
      if (rej < 255) rej++;
      if (dt > period >> 1) near = true;
      if (d4_only() && rej >= 8) unlock();                // 続くなら、基準にしている方が間違い
      return A_NONE;
    }
    // 本物かノイズか迷う回は、D4から計って飛ばさず、D7が合った瞬間に点火する（遅い時期になるが、早すぎることがない）
    // D4だけで動いている時は答え合わせができないので、その回は飛ばさない
    defer = near || (!d4_only() && rej && !seen); near = false;
    if (!d4_only() && !seen && ++bad >= 3) { unlock(); noisy = true; return A_NONE; }
    if (d4_only()) {                                      // 答え合わせができないので、何回かに1回だけ拾っていないかを間隔で見る
      const uint32_t g = (t - c0) * (rej + 1);
      if (rej && g > dt - (dt >> 3) && g < dt + (dt >> 3)) { if (++even >= 2) { unlock(); need = 16; noisy = true; return A_NONE; } }
      else if (!rej) even = 0;
    }
    seen = false; rej = 0;
    if (dt > period + (period >> 1)) {
      miss++;
      if (++skip >= 3) { unlock(); need = 16; noisy = true; return A_NONE; }   // 毎回なら、見立ての方が2倍速い
      const uint32_t h = dt >> 1;                         // 1つ読み落としただけか
      if (skip >= 2) defer = true;                        // 続けて読み落とすのはおかしいので、ここからは答え合わせを待つ
      if (h > period - (period >> 2) && h < period + (period >> 2)) { last = t; prev = period = h; return defer ? A_NONE : A_RUN; }
      unlock(); return A_NONE;
    }
    last = t; prev = period; period = dt; skip = 0;
    if (sus) sus--;
    if (dt > P_ENTER) { state = ST_CRANK; out = 0; return d4_only() ? A_STATIC : A_NONE; }
    return defer ? A_NONE : A_RUN;
  }
  // D4しか無い時の始動と再同期
  Act lead_only(uint32_t t) {
    if (!have) { have = true; last = t; out = 0; period = 0; return A_NONE; }
    const uint32_t dt = t - last;
    if (dt < P_MIN) { noise++; return A_NONE; }
    if (dt > P_MAX) { last = t; period = 0; out = 0; state = ST_SYNC; return A_NONE; }
    const uint32_t tol = need > 3 ? period >> 4 : period >> 2;   // 一度だまされた後は、もっとそろうまで待つ
    const bool same = period && dt + tol >= period && dt <= period + tol;
    last = t; prev = same ? period : dt; period = dt;
    if (dt < P_FAST || need > 3) {                        // 速い時は、そろった間隔が続くまで点火しない
      out = same ? out + 1 : 0;
      if (out >= need) { need = 3; state = dt < P_EXIT ? ST_RUN : ST_CRANK; return dt < P_EXIT ? A_RUN : A_STATIC; }
      return A_NONE;
    }
    state = ST_CRANK;
    if (dt < P_EXIT && same) { if (++out >= 2) { state = ST_RUN; return A_RUN; } } else out = 0;
    return A_STATIC;
  }
  Act trail(uint32_t t) {
    // 今の見立てとは別に、「D4の間隔」と「D4からD7まで」がつじつまの合う組になっているか
    const uint32_t now = c1 - c0;
    const bool pair = state != ST_STOP && state != ST_LOST && now >= P_MIN && now <= P_MAX && gap_ok(t - c1, now, true);
    if (d4_only()) {                                      // D7が戻ったと認めるのは、つじつまの合う組が3回続いた時
      alt = pair ? alt + 1 : 0;
      if (alt < 3) return A_NONE;
      absent = 0; t7 = t; need = 3;
      return relock();
    }
    absent = 0; t7 = t;
    if (state == ST_RUN) {
      if (gap_ok(t - last, period, true)) { const bool f = defer; defer = false; seen = true; bad = 0; alt = 0; return f ? A_STATIC : A_NONE; }
      if (pair && ++alt >= 2) return relock();            // 違う回転数でそろっている = 見立ての方が間違い
      if (!pair) alt = 0;
      if (c1 == last) return A_NONE;
      const uint32_t dt = c1 - last;
      if (seen && dt >= P_MIN && gap_ok(t - c1, dt, true)) {   // 両方本物 = 急に加速しただけ。まだ点火していない
        prev = period = dt; last = c1; bad = 0; rej = 0; near = defer = false;
        return A_STATIC;
      }
      if (gap_ok(t - c1, period, true)) {                 // 点火した方がノイズで、捨てた方が本物だった
        last = c1; seen = true; bad = 0; rej = 0; noisy = true; prev = period;
        if ((sus += 24) >= 64) { state = ST_CRANK; hold = 200; sus = 0; out = 0; have = true; }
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
      else if (dt < P_EXIT && same) { if (++out >= 2) { state = ST_RUN; seen = true; bad = 0; alt = 0; } }
      else out = 0;
      return A_STATIC;
    }
    noise++;
    if (++rej >= 2 && t - c1 < P_MAX >> 2) { last = c1; period = 0; out = 0; rej = 0; }   // 古い基準にこだわらず、取り直す
    return A_NONE;
  }
  // つじつまの合っている方に乗り換える。この回はD7の瞬間に点火する（早すぎることがない）
  Act relock() {
    last = c1; prev = period = c1 - c0; alt = bad = rej = even = skip = out = 0; near = defer = false; have = seen = true; noisy = true; state = ST_CRANK;
    return A_STATIC;
  }
  uint32_t patience() const { return state == ST_RUN ? period * 3 + 20000 : P_MAX + 20000; }  // これだけ来なければ終わり
};
