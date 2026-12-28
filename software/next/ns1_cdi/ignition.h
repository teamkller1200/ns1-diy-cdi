// 点火。Timer1の入力捕捉と比較出力だけで時期を決める。通信や画面の都合では動かない。
#pragma once
#include "core.h"
void ign_begin();
void ign_live(Live* l);
uint8_t ign_state();                         // Stateだけを1回で読む
bool ign_stopped();
void ign_use_curve(const Curve& c);
bool ign_curve_intact();
void ign_allow(bool spark, bool boost);   // 電圧・停止入力などの見張りの結果
uint16_t ign_take_faults();               // 起きたことを1回だけ返す
void ign_clear_counters();
uint8_t ign_sparks();                     // 点火した回数（256で一周）
uint16_t ign_boost_ms();                  // 昇圧を続けている時間。止めている間は0
uint32_t ign_ms();
bool ign_alive();                         // 前回呼んでからタイマーが進んだか
void ign_bench_rpm(uint16_t rpm);         // 机上モード: 模擬信号の回転数
bool ign_bench_noise(uint8_t kind, uint16_t pos, uint8_t every, uint16_t width);   // 机上モード: 模擬信号にノイズを混ぜ、点火した角度を計る
void ign_bench_poll();
BenchStat ign_bench_stat();
