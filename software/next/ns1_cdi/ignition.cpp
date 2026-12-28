#include <Arduino.h>
#include <util/atomic.h>
#include "ignition.h"
#include "tracker.h"
using namespace cfg;

// D4=PD4(ICP1)  D7=PE6(INT6)  D9=PB5(OC1A)  D10=PB6(OC1B)
constexpr uint16_t GATE_T = GATE_US * 2, PRE_T = BOOST_OFF_BEFORE_US * 2, POST_T = BOOST_OFF_AFTER_US * 2, LAT_T = FIRE_LATENCY_US * 2;
constexpr uint8_t COM_A_ON = GATE_ON_HIGH ? _BV(COM1A1) | _BV(COM1A0) : _BV(COM1A1);
constexpr uint8_t COM_A_OFF = GATE_ON_HIGH ? _BV(COM1A1) : _BV(COM1A1) | _BV(COM1A0);
constexpr uint8_t COM_B_BOOST = BOOST_ON_HIGH ? _BV(COM1B1) | _BV(COM1B0) : _BV(COM1B1);
constexpr uint8_t COM_B_PAUSE = BOOST_ON_HIGH ? _BV(COM1B1) : _BV(COM1B1) | _BV(COM1B0);
constexpr uint8_t COM_A = _BV(COM1A1) | _BV(COM1A0), COM_B = _BV(COM1B1) | _BV(COM1B0);

// 角度(0.1度) → 周期に対する割合(1/65536)
constexpr uint16_t frac(int16_t a) { return ((uint32_t)a * 65536UL + 1800) / 3600; }
constexpr uint16_t F_MIN = frac(REF_ANGLE - ADV_MAX), F_MAX = frac(REF_ANGLE - ADV_MIN), F_STATIC = frac(REF_ANGLE - STATIC_ANGLE);
constexpr uint16_t F_1DEG = frac(10), M_MIN = frac(EARLY_MIN), M_MAX = frac(EARLY_MAX);

static Tracker trk;
static Curve buf_[2];
static volatile uint8_t cur_;
static uint16_t buf_hash_;
static volatile uint16_t ovf_;
static volatile uint16_t f_;                  // 次の点火までの割合
static volatile int16_t adv_;                 // 表示用
static volatile uint16_t rpm_;
static volatile uint16_t faults_;
static volatile uint8_t phase_;               // 0=なし 1=点火待ち 2=ゲートを下ろす待ち
static volatile uint8_t bphase_;              // 0=なし 1=昇圧を止める待ち 2=戻す待ち
static volatile bool allow_spark_, allow_boost_, boosting_;
static volatile uint32_t fired_at_;
static volatile bool fired_ever_;
static uint32_t prev_fire_; static bool prev_ever_;   // その1つ前。予約を取り消した時に戻す
static uint8_t alive_mark_;
static volatile uint8_t sparks_;
static volatile uint32_t boost_at_;

static inline uint32_t now32() {              // 割り込み禁止の中で呼ぶ
  uint16_t c = TCNT1, h = ovf_;
  if ((TIFR1 & _BV(TOV1)) && c < 0x8000) h++;
  return (uint32_t)h << 16 | c;
}
static inline void gate_low() { if (GATE_ON_HIGH) PORTB &= ~_BV(5); else PORTB |= _BV(5); }
static inline void boost_port(bool on) { if (on == BOOST_ON_HIGH) PORTB |= _BV(6); else PORTB &= ~_BV(6); }

// 次の割り込みに間に合うように比較値を入れる。もう過ぎていれば4us後
static inline uint16_t soon(uint16_t at) {
  uint16_t n = TCNT1;
  return (int16_t)(at - n) < 8 ? n + 8 : at;
}
static void cancel_spark() {                  // まだ上がっていないゲートの予約だけ消す
  if (phase_ == 1) { gate_low(); TCCR1A &= ~COM_A; TIMSK1 &= ~_BV(OCIE1A); phase_ = 0; }
  if (bphase_ == 1) { bphase_ = 0; TIMSK1 &= ~_BV(OCIE1B); }
}
static void boost_set(bool on) {
  if (on && bphase_ == 2) { boosting_ = true; return; }   // 止めている途中なら、終わった時に戻る
  boosting_ = on;
  if (!on || bphase_ == 0) {
    if (!on) { bphase_ = 0; TIMSK1 &= ~_BV(OCIE1B); }
    boost_port(on);
    TCCR1A &= ~COM_B;
    boost_at_ = now32();
  }
}
static void stop_all() { cancel_spark(); boost_set(false); rpm_ = 0; adv_ = 0; }

// 次の回の割合を出しておく。割り算があるので約100us。点火の後か、点火しない回にだけ呼ぶ。
// 割り込みの最後で呼ばれ、計算している間は他の割り込み（D4やD7）を受け付ける。
// 入力が n us 続けて本物の向きのままか。1回でも戻っていたらノイズ
#define HOLDS(reg, bit, rising, us) ({ bool ok_ = true; for (uint8_t n_ = (us) * 2; n_; n_--) { if (!((reg) & _BV(bit)) == (rising)) { ok_ = false; break; } __builtin_avr_delay_cycles(1); } ok_; })

static void prepare(uint32_t period) {
  static volatile bool busy;
  if (busy) return;
  busy = true;
  const bool run = trk.state == ST_RUN;
  const Curve& c = buf_[cur_];
  sei();
  const uint16_t r = TICKS_PER_MIN / period;
  const int16_t a = curve_at(c, r);
  const uint16_t f = ((uint32_t)(REF_ANGLE - a) * 1193046UL) >> 16;
  cli();
  const uint16_t m = f > F_MIN ? f - F_MIN : 0;
  trk.margin = m < M_MIN ? M_MIN : m > M_MAX ? M_MAX : m;
  f_ = f; rpm_ = r; adv_ = run && !trk.lost7 ? a : STATIC_ANGLE;
  busy = false;
}
#ifdef NS1_BENCH
static volatile bool b_test_, dry_;            // ノイズの試験中 / 今の予約は計るだけで、D9は動かさない
static void b_record();
#else
constexpr bool b_test_ = false, dry_ = false;
#endif
static bool arm(uint32_t fire) {              // fire = 点火する時刻
  if ((!allow_spark_ && !b_test_) || phase_) return false;
  const uint32_t n = now32() + 8;
  if ((int32_t)(fire - n) < 0) fire = n;       // もう過ぎている時は今。昇圧を戻す時刻も実際の点火に合わせる
  if (fired_ever_ && fire - fired_at_ < MIN_SPARK_GAP_US * 2UL) return false;
  const uint16_t at = (uint16_t)fire;
#ifdef NS1_BENCH
  dry_ = b_test_;
#endif
  if (!dry_ && (boosting_ || bphase_ == 2)) {
    TCCR1A = (TCCR1A & ~COM_B) | COM_B_PAUSE;
    OCR1B = soon(at - PRE_T);
    TIFR1 = _BV(OCF1B);
    TIMSK1 |= _BV(OCIE1B);
    bphase_ = 1;
  }
  phase_ = 1;
  if (!dry_) TCCR1A = (TCCR1A & ~COM_A) | COM_A_ON;
  OCR1A = soon(at);
  TIFR1 = _BV(OCF1A);
  TIMSK1 |= _BV(OCIE1A);
  prev_fire_ = fired_at_; prev_ever_ = fired_ever_;
  fired_at_ = fire; fired_ever_ = true;
  return true;
}

static bool undo_spark() {                    // 予約した点火を取り消して、計り直せるようにする。昇圧を止め始めていたら、もう触らない
  if (phase_ != 1 || (int32_t)(fired_at_ - now32()) < (int32_t)(PRE_T + 40)) return false;
  cancel_spark();
  TCCR1A &= ~COM_B;
  fired_at_ = prev_fire_; fired_ever_ = prev_ever_;
  return true;
}
static void on_lead(uint32_t t) {              // D4が来た。割り込みの中で呼ぶ
  const Act a = trk.lead(t);
  if (allow_boost_ && !boosting_) boost_set(true);
  if (a == A_NONE) {
    if (trk.state == ST_SYNC) { rpm_ = 0; adv_ = 0; }
    return;
  }
  if (trk.redo && !undo_spark()) return;       // こちらのD4の方が本物らしい
  const uint16_t f = a == A_LIMP ? F_STATIC : f_ < F_MIN ? F_MIN : f_ > F_MAX ? F_MAX : f_;
  const uint32_t p = trk.predict() >> 2;
  uint32_t d = p * f >> 14;
  d = d > LAT_T ? d - LAT_T : 0;
  const uint32_t late = now32() - t;
  if (late > d + (p * F_1DEG >> 14)) { faults_ |= F_LATE; prepare(trk.period); return; }  // 1度以上遅れるなら飛ばさない
  if (!arm(t + d) && !phase_) prepare(trk.period);
}
static void on_trail(uint32_t t) {             // D7が来て、本物の長さだけ続いた。t は立ち上がりの時刻
  if (trk.trail(t) != A_STATIC) return;
  if (!arm(t) && !phase_) prepare(trk.period);
}
static uint32_t t7_;                           // 続くか確かめているD7の立ち上がり
static void check_trail(uint32_t t) {
  const uint32_t h = trk.hold7(t);
  TIMSK1 &= ~_BV(OCIE1C);
  if (!h) { on_trail(t); return; }
  t7_ = t; OCR1C = soon((uint16_t)(t + h)); TIFR1 = _BV(OCF1C); TIMSK1 |= _BV(OCIE1C);
}
#ifdef NS1_BENCH
static volatile bool b_hi_;                    // 模擬のD7が、いまHIGHか
#endif
ISR(TIMER1_COMPC_vect) {                       // 始動の時: D7が決めた長さだけ続いたか。途中で切れて立ち上がり直していれば、そちらから計り直している
  TIMSK1 &= ~_BV(OCIE1C);
#ifdef NS1_BENCH
  if (!b_hi_) return;
#else
  if (!(PINE & _BV(6)) == TRAIL_IS_RISING) return;
#endif
  on_trail(t7_);
}

ISR(TIMER1_CAPT_vect) {
  const uint16_t c = ICR1;
  uint16_t h = ovf_;
  if ((TIFR1 & _BV(TOV1)) && c < 0x8000) h++;
  if (!HOLDS(PIND, 4, LEAD_IS_RISING, PULSE_MIN_US)) { trk.noise++; return; }   // もう戻っている = 短いノイズ
  on_lead((uint32_t)h << 16 | c);
}
ISR(INT6_vect) {                              // 後から来るパルス(D7)
  const uint32_t t = now32();
  if (!(PINE & _BV(6)) == TRAIL_IS_RISING) return;   // 回っている時のD7は答え合わせ用で、ここで点火する時は1usでも早い方がいいので、長くは待たない
  check_trail(t);
}

ISR(TIMER1_COMPA_vect) {
  if (phase_ == 1) {                          // いまゲートが上がった（上げたのはハード）
#ifdef NS1_BENCH
    if (b_test_) b_record();
#endif
    if (!dry_) {
      if (GATE_ON_HIGH) PORTB |= _BV(5); else PORTB &= ~_BV(5);
      TCCR1A = (TCCR1A & ~COM_A) | COM_A_OFF;
    }
    OCR1A = soon(OCR1A + GATE_T);
    TIFR1 = _BV(OCF1A);
    phase_ = 2;
    sparks_++;
    return;
  }
  TIMSK1 &= ~_BV(OCIE1A);
  gate_low(); TCCR1A &= ~COM_A;
  phase_ = 0;
  prepare(trk.period);
}

ISR(TIMER1_COMPB_vect) {
  if (bphase_ == 1) {                         // いま昇圧が止まった。点火の後に戻す予約
    TCCR1A = (TCCR1A & ~COM_B) | COM_B_BOOST;
    boost_port(false);
    if (!boosting_) TCCR1A &= ~COM_B;
    OCR1B = soon((uint16_t)fired_at_ + POST_T);
    TIFR1 = _BV(OCF1B);
    bphase_ = 2;
    return;
  }
  TIMSK1 &= ~_BV(OCIE1B);
  bphase_ = 0;
  boost_port(boosting_);
  TCCR1A &= ~COM_B;
  boost_at_ = now32();
}

ISR(TIMER1_OVF_vect) {                        // 32.8msごと。信号が途切れた時の始末
  ovf_++;
  if (phase_ && (((uint32_t)ovf_ << 16 | TCNT1) - fired_at_) > 80000UL && (int32_t)(((uint32_t)ovf_ << 16 | TCNT1) - fired_at_) > 0) {
    TIMSK1 &= ~_BV(OCIE1A); TCCR1A &= ~COM_A; gate_low(); phase_ = 0;   // 起きないはずだが、ゲートを上げっぱなしにしない
  }
  trk.tick();
  if (trk.state == ST_STOP || trk.state == ST_LOST) return;
  const uint32_t t = (uint32_t)ovf_ << 16 | TCNT1;
  if (t - trk.c1 < trk.patience()) return;
  const bool lost = trk.state == ST_RUN && trk.period < TICKS_PER_MIN / 2500;
  stop_all(); TIMSK1 &= ~_BV(OCIE1C);
  trk.reset();
  if (lost) { trk.state = ST_LOST; faults_ |= F_LOST; }
}

// ---- 外から ----
static void put_curve(const Curve& c) {
  uint8_t n = cur_ ^ 1;
  buf_[n] = c;
  buf_hash_ = curve_hash(c);
  ATOMIC_BLOCK(ATOMIC_RESTORESTATE) {
    cur_ = n;
    f_ = ((uint32_t)(REF_ANGLE - curve_at(c, 1500)) * 1193046UL) >> 16;
  }
}
void ign_use_curve(const Curve& c) { put_curve(c); }
bool ign_curve_intact() { return curve_hash(buf_[cur_]) == buf_hash_; }

void ign_begin() {
  ATOMIC_BLOCK(ATOMIC_RESTORESTATE) {
    gate_low(); boost_port(false);
    DDRB |= _BV(5) | _BV(6);
    trk.reset(); trk.miss = trk.noise = 0;
    TCCR1A = 0;
    TCCR1B = _BV(ICNC1) | (LEAD_IS_RISING ? _BV(ICES1) : 0) | _BV(CS11);  // ノイズ除去あり、8分周
    TCNT1 = 0; TIFR1 = 0xFF;
    TIMSK1 = _BV(ICIE1) | _BV(TOIE1);
    DDRD &= ~_BV(4); PORTD &= ~_BV(4);
    DDRE &= ~_BV(6); PORTE &= ~_BV(6);
#ifdef NS1_BENCH
    TIMSK1 = _BV(TOIE1);                      // 机上モードではD4もD7も見ない
#else
    {
      EICRB = (EICRB & ~(_BV(ISC61) | _BV(ISC60))) | _BV(ISC61) | (TRAIL_IS_RISING ? _BV(ISC60) : 0);
      EIFR = _BV(INTF6); EIMSK |= _BV(INT6);
    }
#endif
  }
}
void ign_live(Live* l) {
  ATOMIC_BLOCK(ATOMIC_RESTORESTATE) {
    l->rpm = rpm_; l->adv = adv_; l->state = trk.state; l->miss = trk.miss; l->noise = trk.noise;
  }
  if (l->state < ST_CRANK || l->state == ST_LOST) l->rpm = 0, l->adv = 0;
}
uint8_t ign_state() { return *(volatile uint8_t*)&trk.state; }
bool ign_stopped() {
  static uint32_t since; static bool was;
  const uint8_t s = trk.state;
  const uint32_t ms = ign_ms();
  const bool st = s == ST_STOP || s == ST_LOST;
  if (!st) { was = false; return false; }
  if (!was) { was = true; since = ms; }
  // 電源を入れた直後は待たない。止まった後は STOPPED_AFTER_MS 待つ
  return !fired_ever_ || ms - since >= STOPPED_AFTER_MS;
}
void ign_allow(bool spark, bool boost) {
  ATOMIC_BLOCK(ATOMIC_RESTORESTATE) {
    if (!spark && allow_spark_) cancel_spark();
    allow_spark_ = spark;
    allow_boost_ = boost;
    if (!boost && boosting_) boost_set(false);
  }
}
uint16_t ign_take_faults() { uint16_t f; ATOMIC_BLOCK(ATOMIC_RESTORESTATE) {
    if (trk.absent >= Tracker::NO_D7) faults_ |= F_NOTRAIL;
    if (trk.noisy) { faults_ |= F_NOISE; trk.noisy = false; }
    f = faults_; faults_ = 0;
  } return f; }
void ign_clear_counters() { ATOMIC_BLOCK(ATOMIC_RESTORESTATE) { trk.miss = trk.noise = 0; } }
uint32_t ign_ms() {                           // 点火と同じタイマーから作る
  uint32_t t; ATOMIC_BLOCK(ATOMIC_RESTORESTATE) { t = now32(); }
  static uint32_t last, ms; static uint16_t rem;
  uint32_t d = t - last; last = t; d += rem;
  ms += d / 2000; rem = d % 2000;
  return ms;
}
bool ign_alive() { uint8_t v = ovf_; bool a = v != alive_mark_; alive_mark_ = v; return a; }

uint8_t ign_sparks() { return sparks_; }
uint16_t ign_boost_ms() {
  uint32_t d; bool on;
  ATOMIC_BLOCK(ATOMIC_RESTORESTATE) { on = boosting_ && bphase_ != 2; d = now32() - boost_at_; }
  return on ? (d > 100000000UL ? 50000 : d / 2000) : 0;
}

#ifdef NS1_BENCH
// 机上モード: Timer3で「D4が来た」「D7が来た」を中で起こす。ピンは動かさない。
// ノイズの試験（N命令）では、余分なパルスを混ぜたり本物を抜いたりして、Timer1が点火の時刻になった瞬間を、模擬のクランク角で計る。
enum : uint8_t { B_LEAD, B_TRAIL, B_TEND, B_N4, B_N7, B_NEND };
struct BEv { uint32_t at; uint8_t k; };
static BEv b_ev_[6]; static uint8_t b_n_, b_i_;             // 1回転の予定（D4の本物を0とする）
static volatile uint16_t b_rpm_; static uint32_t b_wait_, b_per_;
static uint8_t b_kind_, b_every_ = 1, b_turn_; static uint16_t b_pos_, b_width_;
static uint32_t b_lead_; static volatile uint16_t b_revs_;
static bool b_real_hi_, b_noise_hi_;
struct BRec { uint32_t d, p; }; static BRec b_ring_[8]; static volatile uint8_t b_w_; static uint8_t b_r_;
static BenchStat b_st_;
struct BSet { uint8_t kind, every; uint16_t pos, width; bool naive; }; static BSet b_set_; static volatile bool b_new_;   // 受け取った設定。1回転の区切りで切り替える（途中で変えると、クランクが飛んだのと同じになる）
static volatile bool b_begun_; static volatile uint8_t b_mark_;   // 切り替わった。ここから数え直す

static void b_record() {                      // 点火の瞬間。OCR1Aはハードが動く時刻そのもの
  uint32_t t = now32(); t -= (uint16_t)((uint16_t)t - OCR1A);
  BRec& e = b_ring_[b_w_ & 7]; e.d = t + LAT_T - b_lead_; e.p = b_per_; b_w_++;
}
static uint16_t b_due_;                      // 次の出来事の本来の時刻（Timer3）
static void b_plan(uint32_t p);
static void b_apply() {                       // 割り込みを止めた中で呼ぶ
  b_new_ = false; b_test_ = b_set_.kind != 7; trk.naive = b_set_.naive && b_test_; b_kind_ = b_test_ ? b_set_.kind : 0;
  b_pos_ = b_set_.pos; b_every_ = b_set_.every; b_width_ = b_set_.width; b_turn_ = 0; b_revs_ = 0; b_mark_ = b_w_; b_begun_ = true;
}
static void b_next() {
  const uint16_t n = b_wait_ > 30000 ? 20000 : b_wait_; b_wait_ -= n; b_due_ += n;   // 下の比べ方が正しいのは32768未満
  const uint16_t c = TCNT3; OCR3A = (int16_t)(b_due_ - c) < 8 ? c + 8 : b_due_;   // 前の処理が長引いたら、すぐ起こして追いつく
}
ISR(TIMER3_COMPA_vect) {
  if (b_wait_) { b_next(); return; }
  const uint32_t due = now32() - (uint16_t)(TCNT3 - b_due_);   // 実車のD4はハードが来た瞬間の時刻を残す。それと同じにする
  const uint8_t k = b_ev_[b_i_].k; const uint32_t at = b_ev_[b_i_].at;
  if (++b_i_ >= b_n_) { b_i_ = 0; b_wait_ = b_per_ - at; if (b_new_) { b_apply(); b_plan(b_per_); } if (b_rpm_ == 0) TIMSK3 = 0; }   // 予定の最初はいつも本物のD4（0）
  else b_wait_ = b_ev_[b_i_].at - at;
  b_next();
  const bool on = b_kind_ && b_turn_ == 0;                  // この回転に乱れを入れるか
  switch (k) {
    case B_LEAD:
      b_lead_ = due; b_revs_++;
      if (++b_turn_ >= b_every_) b_turn_ = 0;
      if (!(b_kind_ == 6 && b_turn_ == 0)) on_lead(due);
      break;
    case B_TRAIL: if (b_kind_ != 4 && b_kind_ != 5) { b_real_hi_ = b_hi_ = true; check_trail(now32()); } break;
    case B_TEND: b_real_hi_ = false; b_hi_ = b_noise_hi_; break;
    case B_N4: if (on) on_lead(due); break;
    case B_N7: if (on && !b_hi_) { b_noise_hi_ = b_hi_ = true; check_trail(now32()); } break;
    case B_NEND: b_noise_hi_ = false; b_hi_ = b_real_hi_; break;
  }
}
static void b_plan(uint32_t p) {              // 割り込みを止めた中で呼ぶ
  uint8_t n = 0; const uint32_t g = (p >> 2) * F_STATIC >> 14, w = (p >> 2) * frac(40) >> 14;
  BEv e[6]; e[n++] = {0, B_LEAD}; e[n++] = {g, B_TRAIL}; e[n++] = {g + w, B_TEND};
  if (b_kind_ && b_kind_ != 4 && b_kind_ != 6) {
    const uint32_t a = p - ((p >> 2) * frac(b_pos_) >> 14);
    if (b_kind_ != 2) e[n++] = {a, B_N4};
    if (b_kind_ == 2 || b_kind_ == 3) { uint32_t z = a + 20 + b_width_ * 2UL; e[n++] = {a + 20, B_N7}; e[n++] = {z < p ? z : p - 1, B_NEND}; }
  }
  for (uint8_t i = 1; i < n; i++) for (uint8_t j = i; j && e[j].at < e[j - 1].at; j--) { const BEv t = e[j]; e[j] = e[j - 1]; e[j - 1] = t; }
  for (uint8_t i = 0; i < n; i++) b_ev_[i] = e[i];
  b_n_ = n; b_i_ = 0; b_per_ = p; b_real_hi_ = b_noise_hi_ = b_hi_ = false;
}
void ign_bench_rpm(uint16_t rpm) {
  if (rpm && rpm < RPM_VALID_MIN) rpm = RPM_VALID_MIN;
  const uint32_t p = rpm ? TICKS_PER_MIN / rpm : 0;
  ATOMIC_BLOCK(ATOMIC_RESTORESTATE) {
    b_rpm_ = rpm;
    if (rpm) {
      b_plan(p); b_wait_ = 0;
      if (!TIMSK3) { TCCR3A = 0; TCCR3B = _BV(CS31); }
      OCR3A = b_due_ = TCNT3 + 2000; TIFR3 = _BV(OCF3A); TIMSK3 = _BV(OCIE3A);
    }
  }
}
bool ign_bench_noise(uint8_t kind, uint16_t pos, uint8_t every, uint16_t width) {   // kind 7 = 試験を終える
  const bool naive = kind & 8; kind &= 7;     // +8: 守りを切る
  if (pos > 3590 || !every || width > 5000) return false;
  ATOMIC_BLOCK(ATOMIC_RESTORESTATE) {
    b_set_ = {kind, every, pos, width, naive}; b_new_ = true;
    if (!TIMSK3) { b_apply(); if (b_per_) b_plan(b_per_); }
  }
  return true;
}
void ign_bench_poll() {
  for (;;) {
    BRec e;
    ATOMIC_BLOCK(ATOMIC_RESTORESTATE) {
      if (b_begun_) { b_begun_ = false; b_r_ = b_mark_; b_st_ = {b_kind_, 0, 0, 0, 9999, -9999}; }
      if (b_r_ == b_w_) return;
      if ((uint8_t)(b_w_ - b_r_) > 8) b_r_ = b_w_ - 8;
      e = b_ring_[b_r_ & 7]; b_r_++;
    }
    int16_t a = REF_ANGLE - (int16_t)((e.d >> 4) * 3600UL / (e.p >> 4));     // 0.1度。(p>>4) は最大75,000なので桁あふれしない
    while (a < -1800) a += 3600;
    b_st_.sparks++; if (a > ADV_MAX + 5) b_st_.over++;
    if (a < b_st_.lo) b_st_.lo = a;
    if (a > b_st_.hi) b_st_.hi = a;
  }
}
BenchStat ign_bench_stat() { ign_bench_poll(); ATOMIC_BLOCK(ATOMIC_RESTORESTATE) { b_st_.revs = b_revs_; } return b_st_; }
#else
void ign_bench_rpm(uint16_t) {}
bool ign_bench_noise(uint8_t, uint16_t, uint8_t, uint16_t) { return false; }
void ign_bench_poll() {}
BenchStat ign_bench_stat() { return BenchStat(); }
#endif
