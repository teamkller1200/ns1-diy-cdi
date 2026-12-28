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
constexpr uint16_t F_1DEG = frac(10);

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
  f_ = f; rpm_ = r; adv_ = run ? a : STATIC_ANGLE;
  busy = false;
}
static bool arm(uint32_t fire) {              // fire = 点火する時刻
  if (!allow_spark_ || phase_) return false;
  if (fired_ever_ && fire - fired_at_ < MIN_SPARK_GAP_US * 2UL) return false;
  const uint16_t at = (uint16_t)fire;
  if (boosting_ || bphase_ == 2) {
    TCCR1A = (TCCR1A & ~COM_B) | COM_B_PAUSE;
    OCR1B = soon(at - PRE_T);
    TIFR1 = _BV(OCF1B);
    TIMSK1 |= _BV(OCIE1B);
    bphase_ = 1;
  }
  phase_ = 1;
  TCCR1A = (TCCR1A & ~COM_A) | COM_A_ON;
  OCR1A = soon(at);
  TIFR1 = _BV(OCF1A);
  TIMSK1 |= _BV(OCIE1A);
  fired_at_ = fire; fired_ever_ = true;
  return true;
}

static void on_lead(uint32_t t) {              // D4が来た。割り込みの中で呼ぶ
  const Act a = trk.lead(t);
  if (allow_boost_ && !boosting_) boost_set(true);
  if (a == A_NONE) {
    if (trk.state == ST_SYNC) { rpm_ = 0; adv_ = 0; }
    return;
  }
  if (a == A_STATIC && trk.period > TICKS_PER_MIN / DELAY_MIN_RPM) return;
  const uint16_t f = a == A_STATIC ? F_STATIC : f_ < F_MIN ? F_MIN : f_ > F_MAX ? F_MAX : f_;
  const uint32_t p = trk.predict() >> 2;
  uint32_t d = p * f >> 14;
  d = d > LAT_T ? d - LAT_T : 0;
  const uint32_t late = now32() - t;
  if (late > d + (p * F_1DEG >> 14)) { faults_ |= F_LATE; prepare(trk.period); return; }  // 1度以上遅れるなら飛ばさない
  if (!arm(t + d) && !phase_) prepare(trk.period);
}
static void on_trail(uint32_t t) {             // D7が来た
  if (trk.trail(t) != A_STATIC) return;
  if (!arm(t) && !phase_) prepare(trk.period);
}

ISR(TIMER1_CAPT_vect) {
  const uint16_t c = ICR1;
  uint16_t h = ovf_;
  if ((TIFR1 & _BV(TOV1)) && c < 0x8000) h++;
  if (!(PIND & _BV(4)) == LEAD_IS_RISING) { trk.noise++; return; }   // もう戻っている = 数usのノイズ
  on_lead((uint32_t)h << 16 | c);
}
ISR(INT6_vect) {                              // 後から来るパルス(D7)
  const uint32_t t = now32();
  if (!(PINE & _BV(6)) == TRAIL_IS_RISING) return;
  on_trail(t);
}

ISR(TIMER1_COMPA_vect) {
  if (phase_ == 1) {                          // いまゲートが上がった（上げたのはハード）
    if (GATE_ON_HIGH) PORTB |= _BV(5); else PORTB &= ~_BV(5);
    TCCR1A = (TCCR1A & ~COM_A) | COM_A_OFF;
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
  if (trk.state == ST_STOP || trk.state == ST_LOST) return;
  const uint32_t t = (uint32_t)ovf_ << 16 | TCNT1;
  if (t - trk.c1 < trk.patience()) return;
  const bool lost = trk.state == ST_RUN && trk.period < TICKS_PER_MIN / 2500;
  stop_all();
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
    if (USE_TRAIL) {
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
    if (trk.absent >= Tracker::NO_D7 && USE_TRAIL) faults_ |= F_NOTRAIL;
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
static volatile uint16_t b_rpm_; static uint8_t b_step_;
static uint32_t b_wait_, b_gap_, b_rest_;
static void b_next() { uint16_t n = b_wait_ > 60000 ? 50000 : b_wait_; b_wait_ -= n; OCR3A += n; }
ISR(TIMER3_COMPA_vect) {
  if (b_wait_) { b_next(); return; }
  const uint8_t s = b_step_;
  if (s && b_rpm_ == 0) TIMSK3 = 0;
  b_wait_ = s ? b_rest_ : b_gap_;
  b_step_ = !s;
  b_next();
  if (s) on_trail(now32()); else on_lead(now32());
}
void ign_bench_rpm(uint16_t rpm) {
  if (rpm && rpm < RPM_VALID_MIN) rpm = RPM_VALID_MIN;
  uint32_t p = rpm ? TICKS_PER_MIN / rpm : 0, g = (p >> 2) * F_STATIC >> 14;
  ATOMIC_BLOCK(ATOMIC_RESTORESTATE) {
    b_rpm_ = rpm;
    if (rpm) {
      b_gap_ = g; b_rest_ = p - g;
      if (!TIMSK3) { TCCR3A = 0; TCCR3B = _BV(CS31); b_step_ = 0; b_wait_ = 0; OCR3A = TCNT3 + 2000; TIFR3 = _BV(OCF3A); TIMSK3 = _BV(OCIE3A); }
    }
  }
}
#else
void ign_bench_rpm(uint16_t) {}
#endif
