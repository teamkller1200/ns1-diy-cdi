// カーブの検査、保存、通信。マイコンにもPCにもブラウザにも同じものを使う（タイマーは出てこない）。
#pragma once
#include <stdint.h>
#include "config.h"

#define NS1_FW "0.2.1"
constexpr uint8_t NS1_PROTO = 1;

struct Curve { int16_t p[cfg::POINTS]; };

uint16_t crc16(const uint8_t* d, uint16_t n, uint16_t crc = 0xFFFF);  // CRC-16/CCITT-FALSE
uint16_t curve_hash(const Curve& c);      // 各点を16bitリトルエンディアンで並べたCRC

constexpr uint8_t NO_PORT = 255;
enum Err : uint8_t {
  OK = 0, E_FORMAT = 1, E_SLOT = 2, E_RANGE = 3, E_SLOPE = 4, E_RUNNING = 5,
  E_HASH = 6, E_NOT_STAGED = 7, E_VERIFY = 8, E_BUSY = 9, E_LOWV = 10, E_UNKNOWN = 11
};
Err check_curve(const Curve& c, uint8_t* bad);

// 0.1度単位。範囲外の回転数は端の値、結果は必ず ADV_MIN..ADV_MAX。割り込みからも呼ぶ。
int16_t curve_at(const Curve& c, uint16_t rpm);

enum State : uint8_t { ST_STOP = 0, ST_SYNC = 1, ST_CRANK = 2, ST_RUN = 3, ST_LOST = 4 };
enum Fault : uint16_t {
  F_LOST = 1,      // 回っている途中で信号が切れた
  F_NOISE = 2,     // 点火の基準をノイズと取り違えかけた
  F_EEPROM = 4,    // 保存データが壊れていたので、残っている方か見本カーブを使っている
  F_RAM = 8,       // 使用中のカーブが化けたので見本カーブに切り替えた
  F_LOWV = 16,     // 12Vが低いので点火と昇圧を止めている（戻れば自動で消える）
  F_WARM = 32,     // 電源が切れずに再起動した（ウォッチドッグなど）
  F_LATE = 64,     // 割り込みが遅れて、その回の点火をやめた
  F_HV = 128,      // コンデンサの電圧が上限を超えたので昇圧を止めた（電源を入れ直すまで固定）
  F_KILL = 256,    // 停止入力が入っている（戻れば自動で消える）
  F_NOTRAIL = 512, // D7のパルスが来ない。始動時は時間の計算で点火している
  F_SCR = 1024,    // SCRが入ったままになった（充電できない）。続いたら止めて固定
};

struct Live { uint16_t rpm; int16_t adv; uint8_t state; uint16_t vbat_mv, vcap; uint16_t miss, noise; };

// ---- 動かす側（AVR、PC、ブラウザ）が用意するもの ----
uint8_t  plat_ee_read(uint16_t a);
bool     plat_ee_ready();
void     plat_ee_write(uint16_t a, uint8_t v);   // ready の時だけ呼ばれる。待たない
bool     plat_stopped();                          // エンジンが確実に止まっているか
bool     plat_power_ok();                         // 保存してよい電圧か
void     plat_live(Live* l);
void     plat_use_curve(const Curve& c);          // 停止中だけ呼ばれる
bool     plat_curve_intact();                     // 使用中のカーブが化けていないか
void     plat_emergency_curve(const Curve& c);    // 化けた時だけ。回っていても切り替える
bool     plat_sim_rpm(uint16_t rpm);              // 机上モードだけ true
struct BenchStat { uint8_t kind; uint16_t revs, sparks, over; int16_t lo, hi; };   // 角度は0.1度
bool     plat_noise(uint8_t kind, uint16_t pos, uint8_t every, uint16_t width);   // 机上モードだけ true
BenchStat plat_noise_stat();
void     plat_clear_counters();

constexpr uint8_t PORTS = 2;                      // 0=USB 1=D0/D1
constexpr uint16_t LINE_MAX = 160, OUT_MAX = 200;

class Core {
 public:
  void begin(bool warm);
  void rx(uint8_t port, uint8_t b);
  void poll(uint32_t ms);
  int  tx_peek(uint8_t port) const { return out_[port].n ? out_[port].b[out_[port].r] : -1; }
  void tx_pop(uint8_t port) { Out& o = out_[port]; if (o.n) { o.r = (o.r + 1) % OUT_MAX; o.n--; } }
  void raise(uint16_t f) { faults_ |= f; }
  void set(uint16_t f, bool on) { if (on) faults_ |= f; else faults_ &= ~f; }
  bool next_slot();   // カーブ切り替えボタン。停止中だけ効く
  uint16_t faults() const { return faults_; }
  uint8_t  active() const { return active_; }
  bool saving() const { return job_.kind != 0; }
 private:
  struct Out { char b[OUT_MAX]; uint16_t r, n; };
  struct In { char b[LINE_MAX]; uint8_t n; bool on; };
  struct Job { uint8_t kind, port, phase; uint16_t id, addr, i, len; uint8_t slot; uint8_t buf[72]; };
  void line(uint8_t port, char* s, uint8_t n);
  void ack(uint8_t port, uint16_t id, uint16_t v);
  void err(uint8_t port, uint16_t id, Err e, uint8_t detail = 0);
  void send_info(uint8_t port, uint16_t id);
  void send_curve(uint8_t port, uint16_t id, uint8_t slot);
  void load(uint8_t slot, Curve* c);
  bool newest(uint16_t base, uint8_t len, uint8_t slot, uint8_t* which, uint16_t* seq, bool* dirty);
  void start_job(uint8_t kind, uint8_t port, uint16_t id, uint8_t slot);
  void step_job();
  void put(char c); void put_u(uint16_t v); void put_i(int16_t v); void put_x(uint16_t v);
  void open(char type); bool close(uint8_t port_mask, bool only_if_idle);
  Out out_[PORTS]; In in_[PORTS]; Job job_;
  Curve staged_; uint8_t staged_slot_; bool staged_ok_;
  uint8_t active_; bool apply_; uint16_t hash_[cfg::SLOTS];
  uint16_t faults_; uint32_t next_t_, next_chk_;
  char w_[LINE_MAX]; uint8_t wn_; bool wbad_;
};
