// 設定は全部ここ。「仮」と書いた値は、実車で測ってから入れ直す。
// 点火時期の単位は 0.1度（150 = 上死点前15.0度）。
#pragma once
#include <stdint.h>

// ==== どっちのモードで書き込むか ====
// BENCH : 机上。ピックアップの信号をプログラムの中で作る。D4とD7は見ないので、基板に挿したままで使える
// ENGINE: 実車。下の「実車で測る値」を入れて NS1_VALUES_CONFIRMED を 1 にするまでコンパイルが通らない
#if !defined(NS1_BENCH) && !defined(NS1_ENGINE)
#define NS1_BENCH
#endif
#ifndef NS1_VALUES_CONFIRMED
#define NS1_VALUES_CONFIRMED 0
#endif

namespace cfg {
// ==== 実車で測る値（全部 仮） ====
constexpr int16_t  REF_ANGLE = 350;       // 仮: 先に来るパルス(D4)が上死点前何度か
constexpr bool     LEAD_IS_RISING = false; // D4: 待機HIGH・パルス中LOW（基板のジャンパーで変わる）
constexpr int16_t  STATIC_ANGLE = 100;    // 仮: 後から来るパルス(D7)が上死点前何度か。始動時はこれで点火
constexpr bool     TRAIL_IS_RISING = true; // D7: 待機LOW・パルス中HIGH
constexpr uint8_t  STOP_IN_MODE = 0;      // D5: 0=使わない 1=LOWで止める 2=HIGHで止める（実車で確かめてから）
constexpr uint16_t FIRE_LATENCY_US = 20;  // 仮: D9が上がってから火が飛ぶまでの遅れ（回路の計算で約20us）。タイミングライトで合わせる

// ==== 絶対に超えない範囲（スマホからは変えられない） ====
constexpr int16_t  ADV_MIN = 0;           // 仮
constexpr int16_t  ADV_MAX = 250;         // 仮: 実車の値が決まったら必要な分まで下げる
constexpr int16_t  SLOPE_MAX = 40;        // 仮: 500回転あたりの変化の上限（4.0度）
constexpr uint16_t RPM_VALID_MAX = 15500; // これより速い間隔の信号はノイズ扱い（火は飛ばさない）

// ==== 始動と低回転 ====
constexpr uint16_t RPM_VALID_MIN = 100;   // これより遅い間隔では点火しない
// パルスがこれだけ続いて初めて本物とみなす（短いノイズを捨てる）。本物の幅より短くすること。実車で幅を測るまで 仮
constexpr uint8_t  PULSE_MIN_US = 15;     // 回っている時。点火までの計算の余裕が60us残る範囲で
constexpr int16_t  CRANK_HOLD = 21;       // 仮: 始動の時、D7が2.1度ぶん（800回転から上はその半分）続いて初めて点火する。実車でD7の幅を測り、その半分くらいにする。広いほどノイズに強く、本物の幅を超えるとかからない
// ==== 走行中にD7が来なくなった時 ====
constexpr int16_t  LIMP_WINDOW = 120;     // D4が予想の±12度に来た回だけ点火する（固定の10度に足しても上限25度の内側）
constexpr uint16_t LIMP_MAX_RPM = 5000;   // 回転の上限を、ここまでゆっくり下げる
constexpr uint16_t LIMP_MIN_RPM = 1000;   // これより遅くなったら点火をやめる。止まったら、D7が戻るまで始動しない
constexpr uint16_t CRANK_EXIT_RPM = 1500; // 仮: これを超えたらカーブで点火。下ではD7の瞬間に点火する（早すぎることがない）
constexpr uint16_t CRANK_ENTER_RPM = 1300; // 仮: これを下回ったら始動時の点火に戻す

// ==== 点火と昇圧の出力（「回路とプログラムの約束事」v1.0 に合わせた） ====
constexpr uint16_t GATE_US = 100;         // SCRのゲートを上げておく時間（50〜200）
constexpr uint16_t BOOST_OFF_BEFORE_US = 20;  // 点火の何us前に昇圧を止めるか
constexpr uint16_t BOOST_OFF_AFTER_US = 800;  // 点火の何us後に昇圧を戻すか（SCRが切れるのを待つ。300〜1500）
constexpr bool     GATE_ON_HIGH = true;   // D9: HIGHで点火
constexpr bool     BOOST_ON_HIGH = false; // D10(HV_OFF): HIGHで昇圧停止、LOWで昇圧
constexpr uint16_t MIN_SPARK_GAP_US = 3000;   // 点火と点火の間はこれ以上あける
constexpr uint16_t HV_LIMIT_V = 330;      // コンデンサがこれを超えたら昇圧を止めて固定
constexpr uint16_t SCR_STUCK_V = 50;      // 昇圧を戻して3msたってもこれ未満なら、SCRが入ったままとみなす
constexpr uint8_t  SCR_STUCK_MAX = 5;     // 続けてこの回数起きたら止めて固定
constexpr uint16_t VBAT_ON_MV = 8000;     // 12Vがこれ以上で落ち着いたら昇圧を許す
constexpr uint16_t VBAT_OFF_MV = 7500;    // これを下回ったら昇圧も点火も止める

// ==== そのほか ====
constexpr uint16_t STOPPED_AFTER_MS = 2000; // 信号がこの時間来なければ「停止」とみなしてカーブの変更を許す
constexpr uint32_t BAUD = 38400;          // D1(TX)/D0(RX)。Bluetoothモジュールとメーターもこれに合わせる
constexpr uint8_t  TELEMETRY_MS = 50;

// ==== カーブの形 ====
constexpr uint8_t  POINTS = 31;           // 0, 500, 1000 ... 15000回転
constexpr uint16_t RPM_STEP = 500;
constexpr uint8_t  SLOTS = 3;             // A, B, C

// 仮のカーブ。NS-1の実測でも推奨値でもない。通信と画面を試すための見本。
// 実車で使う前に、今のCDIを測ったカーブに入れ替えること。
#ifdef __AVR__
__attribute__((__progmem__))                // メモリー（RAM）を使わず、プログラムの領域に置く。読む時は pgm_read_word
#endif
constexpr int16_t DEFAULT_CURVE[POINTS] = {
  100,100,100,110,120,130,140,150,160,170,175, // 0-5000
  180,180,180,180,175,170,165,160,155,150,     // 5500-10000
  145,140,135,130,125,120,120,120,120,120};    // 10500-15000

// ---- 設定の組み合わせがおかしければコンパイルを止める ----
static_assert(ADV_MIN >= 0 && ADV_MIN < ADV_MAX, "ADV_MIN/ADV_MAX");
static_assert(CRANK_HOLD >= 5 && CRANK_HOLD <= 80 && CRANK_HOLD < STATIC_ANGLE, "始動時のD7の幅");
static_assert(STATIC_ANGLE < REF_ANGLE, "後のパルスは先のパルスより上死点に近いはず");
static_assert(STATIC_ANGLE + LIMP_WINDOW <= ADV_MAX, "D7なしの時の窓が広すぎる");
static_assert((REF_ANGLE - STATIC_ANGLE) > LIMP_WINDOW + LIMP_WINDOW / 2, "D7なしの時、計り直しが間に合わない");
static_assert( STATIC_ANGLE <= ADV_MAX, "始動時の点火が上限より早い");
// 一番速く回って一番早く点火する時でも、信号が来てから点火まで 60us + 遅れ補正 が残ること
static_assert(REF_ANGLE > ADV_MAX &&
  (uint32_t)(REF_ANGLE - ADV_MAX) * (60000000UL / RPM_VALID_MAX) / 3600 >= 60UL + FIRE_LATENCY_US,
  "先のパルスが遅すぎて、この上限では計算が間に合わない。ADV_MAXを下げる");
static_assert(FIRE_LATENCY_US <= 100, "遅れ補正が大きすぎる");
static_assert(GATE_US >= 50 && GATE_US <= 200, "ゲートの時間");
static_assert(60000000UL / RPM_VALID_MAX >= MIN_SPARK_GAP_US + 500UL, "点火の間隔");
static_assert(BOOST_OFF_BEFORE_US <= 200 && BOOST_OFF_AFTER_US >= 300 && BOOST_OFF_AFTER_US <= 1500, "昇圧を止める時間");
constexpr bool curve_ok(uint8_t i = 0) {
  return i >= POINTS ? true :
    DEFAULT_CURVE[i] >= ADV_MIN && DEFAULT_CURVE[i] <= ADV_MAX &&
    (i == 0 || (DEFAULT_CURVE[i] - DEFAULT_CURVE[i-1] <= SLOPE_MAX && DEFAULT_CURVE[i-1] - DEFAULT_CURVE[i] <= SLOPE_MAX)) &&
    curve_ok(i + 1);
}
static_assert(curve_ok(), "DEFAULT_CURVEが上限・下限・傾きの範囲から外れている");
}  // namespace cfg

#if defined(NS1_ENGINE) && !NS1_VALUES_CONFIRMED
#error "実車モード: config.hの「仮」の値を実車の実測に直してから NS1_VALUES_CONFIRMED を 1 にしてください"
#endif
#if defined(NS1_ENGINE) && defined(NS1_BENCH)
#error "NS1_BENCH と NS1_ENGINE はどちらか1つだけ"
#endif
