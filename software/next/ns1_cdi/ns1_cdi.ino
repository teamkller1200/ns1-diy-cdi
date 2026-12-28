// NS-1 自作CDI  Pro Micro (ATmega32U4, 5V/16MHz)
// Arduino IDEのボードは「SparkFun Pro Micro 5V/16MHz」（実物で確認済み）か「Arduino Micro」。
// 設定は config.h、通信の決まりは ../PROTOCOL.md。
#include <avr/wdt.h>
#include <avr/eeprom.h>
#include <util/atomic.h>
#include "ignition.h"
using namespace cfg;

static Core core;
template <class S> static void pump(S& s, uint8_t port);   // Arduinoの自動の宣言はtemplateをうまく扱えないので、先に書いておく
static uint16_t vbat_mv, vcap_v;
static bool vbat_ok, hv_latched, killed;
static uint16_t v_peak, v_low = 0xFFFF;     // 1回の点火ごとの最高電圧と、その中で一番低かった値
static uint32_t boot_magic __attribute__((section(".noinit")));

// 見張りに再起動された直後は、見張りの時間が16msに縮んだまま動いている。起動中にまた落ちないよう最初に止める
void early_wdt_off() __attribute__((naked, used, section(".init3")));
void early_wdt_off() { MCUSR = 0; wdt_disable(); }

// ---- coreが使う部品 ----
uint8_t plat_ee_read(uint16_t a) { return eeprom_read_byte((const uint8_t*)a); }
bool plat_ee_ready() { return eeprom_is_ready(); }
void plat_ee_write(uint16_t a, uint8_t v) {   // 書き始めるだけで、終わるのを待たない（約3.4ms）
  EEAR = a; EEDR = v;
  uint8_t s = SREG; cli();
  EECR = _BV(EEMPE); EECR |= _BV(EEPE);
  SREG = s;
}
bool plat_stopped() { return ign_stopped(); }
bool plat_curve_intact() { return ign_curve_intact(); }
void plat_use_curve(const Curve& c) { ign_use_curve(c); }
void plat_emergency_curve(const Curve& c) { ign_use_curve(c); }
void plat_clear_counters() { ign_clear_counters(); }
void plat_live(Live* l) { ign_live(l); l->vbat_mv = vbat_mv; l->vcap = v_low != 0xFFFF ? v_low : vcap_v; v_low = 0xFFFF; }
#ifdef NS1_BENCH
bool plat_sim_rpm(uint16_t r) { ign_bench_rpm(r); return true; }
bool plat_noise(uint8_t k, uint16_t a, uint8_t e, uint16_t w) { return ign_bench_noise(k, a, e, w); }
BenchStat plat_noise_stat() { return ign_bench_stat(); }
bool plat_power_ok() { return vbat_mv < 3000 || vbat_ok; }   // USBだけで動かしている時は12Vが無い
#else
bool plat_sim_rpm(uint16_t) { return false; }
bool plat_noise(uint8_t, uint16_t, uint8_t, uint16_t) { return false; }
BenchStat plat_noise_stat() { return BenchStat(); }
bool plat_power_ok() { return vbat_ok; }
#endif

// ---- 電圧の見張り。A0=コンデンサ(1/201) A1=12V(1/11)、内部基準2.56V ----
static uint32_t scr_until; static bool scr_pause;
static void scr_check(uint32_t ms) {          // 昇圧を戻しても電圧が上がらない = SCRが入ったまま
  static uint8_t n;
  if (scr_pause || ign_boost_ms() < 3) return;
  if (vcap_v >= SCR_STUCK_V) { n = 0; return; }
  core.raise(F_SCR);
  if (++n >= SCR_STUCK_MAX) hv_latched = true;
  scr_pause = true; scr_until = ms + 3;       // いったん昇圧を止める。次の信号で再開する
}
static void adc_poll(uint32_t ms) {
  static uint8_t ch, skip = 2; static uint16_t good_ms; static uint32_t last;
  if (ADCSRA & _BV(ADSC)) return;
  uint16_t v = ADC;
  if (skip) skip--;                           // 切り替えた直後の1回は捨てる
  else {
    if (ch == 0) {
      vcap_v = ((uint32_t)v * 2573) >> 10; vcap_v /= 5;          // v * 2.56/1024*201
      static uint8_t sp; const uint8_t n = ign_sparks();
      if (n != sp) { sp = n; if (v_peak && v_peak < v_low) v_low = v_peak; v_peak = 0; }
      if (vcap_v > v_peak) v_peak = vcap_v;
      scr_check(ms);
      if (vcap_v > HV_LIMIT_V) { hv_latched = true; core.raise(F_HV); }
    } else {
      vbat_mv = ((uint32_t)v * 55) / 2;                          // v * 2.5mV * 11
      if (vbat_mv < VBAT_OFF_MV) { vbat_ok = false; good_ms = 0; }
      else if (vbat_mv < VBAT_ON_MV) { if (!vbat_ok) good_ms = 0; }
      else if (!vbat_ok) { good_ms += ms - last; if (good_ms >= 100) vbat_ok = true; }
      last = ms;
    }
    ch ^= 1; skip = 1;
    ADMUX = _BV(REFS1) | _BV(REFS0) | (ch == 0 ? 7 : 6);         // Pro MicroのA0=ADC7 A1=ADC6
  }
  ADCSRA |= _BV(ADSC);
}
static void guard() {
  if (STOP_IN_MODE) {
    static uint8_t n; bool on = digitalRead(5) == (STOP_IN_MODE == 1 ? LOW : HIGH);
    if (on == killed) n = 0; else if (++n >= 20) { killed = on; n = 0; }
  }
  ign_stopped();                              // 止まってからの時間を数えるため毎回呼ぶ
  bool power = plat_power_ok();
  if (scr_pause && (int32_t)(ign_ms() - scr_until) >= 0) scr_pause = false;
  core.set(F_LOWV, !power);
  core.set(F_KILL, killed);
  ign_allow(power && !killed, vbat_ok && !killed && !hv_latched && !scr_pause);
  if (uint16_t f = ign_take_faults()) core.raise(f);
}
static void map_switch(uint32_t ms) {         // D6。押している間がGND
  static uint32_t t0; static bool down, done;
  bool d = !(PIND & _BV(7));
  if (d != down) { down = d; t0 = ms; done = false; }
  if (down && !done && ms - t0 >= 60) { done = true; core.next_slot(); }
}

// 基板のLED。USBの処理も同じLEDを光らせるので、毎回上書きする。ボード設定のLEDの名前は「Micro」と「Pro Micro」で
// 点灯と消灯が逆なので使わない（Pro MicroはLOWで点灯）。同じPORTBにD9とD10があるので、変わる時だけ、1命令(sbi/cbi)で書く
static void leds(uint32_t ms) {
  const uint8_t st = ign_state();
  const uint16_t t = ms % 2000;
  const bool on = st == ST_RUN ? true                                  // 運転中: 点灯
    : st == ST_SYNC || st == ST_CRANK ? t % 200 < 100                  // 同期待ち・始動: 速い点滅
    : t / 300 <= core.active() && t % 300 < 100;                       // 停止: A=1回 B=2回 C=3回
  if (on) { if (PORTB & _BV(0)) PORTB &= ~_BV(0); } else if (!(PORTB & _BV(0))) PORTB |= _BV(0);   // RX
  if (core.faults()) PORTD &= ~_BV(5); else PORTD |= _BV(5);           // TX: 異常の記録があれば点灯
}

template <class S> static void pump(S& s, uint8_t port) {        // 送れる分だけ送る。待たない
  for (int8_t n = 32; n-- && s.available() > 0;) {
    uint8_t b = s.read();
#ifdef NS1_TEST_HANG
    if (b == 1) for (;;) asm volatile("nop");                 // 試験用: わざと固まる
#endif
    core.rx(port, b);
  }
  int room = s.availableForWrite();
  if (room > 16) room = 16;
  while (room-- > 0 && core.tx_peek(port) >= 0) { s.write((uint8_t)core.tx_peek(port)); core.tx_pop(port); }
}

// PCからの書き込みの合図（1200bpsで開いて閉じる）。Arduinoのコアが印 0x7777 を 0x0800 に置き、見張りの再起動の後、書き込み用プログラムがその印を見る。
// 机上モードでは 0x0800 がSerial1の送信の領域に重なり、再起動までに上書きされる（0.2と0.2.1の不具合）。止まる直前に置き直す
#define UPLOAD_KEY (*(volatile uint16_t*)0x0800)
static bool upload_wanted(uint32_t ms) {
  static bool was, go; static uint32_t since;
  const bool line = Serial.baud() == 1200 && !Serial.dtr();
  if (line && !was) {
    since = ms;
#ifdef NS1_BENCH
    go = true;
#else
    go = ign_stopped();                       // 実車モード: エンジンが動いている間の合図は、後で止まっても受けない
    if (!go) ATOMIC_BLOCK(ATOMIC_RESTORESTATE) { volatile uint16_t& kept = *(volatile uint16_t*)(RAMEND - 1); if (UPLOAD_KEY == 0x7777) UPLOAD_KEY = kept; kept = 0; }   // コアが置いた印を片付ける
#endif
  }
  was = line;
  if (!line || !go) return false;
  if (ms - since >= 60) {                     // すぐ開き直すOSがあるので、少し待つ。見張りの120msよりは前
    cli(); ign_begin();                       // ゲートを下げ、昇圧を止める。もう割り込みは起きない
    UPLOAD_KEY = 0x7777;
    wdt_enable(WDTO_15MS);
    for (;;) {}
  }
  return true;
}

void setup() {
  ign_begin();                                // 最初に出力を安全側にする
  wdt_enable(WDTO_120MS);
  bool warm = boot_magic == 0x4E533121UL;
  boot_magic = 0x4E533121UL;
  pinMode(6, INPUT_PULLUP);
  if (STOP_IN_MODE) pinMode(5, STOP_IN_MODE == 1 ? INPUT_PULLUP : INPUT);
  DIDR0 = _BV(ADC7D) | _BV(ADC6D);
  ADMUX = _BV(REFS1) | _BV(REFS0) | 7;
  ADCSRA = _BV(ADEN) | _BV(ADPS2) | _BV(ADPS1) | _BV(ADPS0) | _BV(ADSC);
  Serial1.begin(BAUD);
  Serial.begin(115200);
  core.begin(warm);
}
void loop() {
  uint32_t ms = ign_ms();
  const bool upload = upload_wanted(ms);
  if (ign_alive() && !upload) wdt_reset();               // 点火のタイマーが進んでいる時だけ見張りをなだめる
  adc_poll(ms);
  guard();
  map_switch(ms);
  leds(ms);
  pump(Serial1, 1);
  if (Serial.dtr()) pump(Serial, 0); else while (core.tx_peek(0) >= 0) core.tx_pop(0);
  ign_bench_poll();
  core.poll(ms);
}
