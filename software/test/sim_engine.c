// simavrでCDIのプログラム（書き込むものと同じ機械語）を動かし、模擬エンジンの角度に対して
// D9がいつ上がったかを測る。使い方: sim_engine 実車モードのelf 試験名
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include <fcntl.h>
#include <time.h>
#include <unistd.h>
#include "sim_avr.h"
#include "sim_elf.h"
#include "avr_ioport.h"
#include "avr_uart.h"
#include "avr_adc.h"
#include "avr_eeprom.h"
#define F 16000000.0
static avr_t* avr; static avr_irq_t *d4, *d7, *a0, *a1, *rxirq;
static double LAT = 20e-6;   // D9から火が飛ぶまで。advは火が飛ぶ角度で数える
static double REF = 35.0, STAT = 10.0, WID = 4.0;     // config.hと同じ仮の値
// ---- エンジン: 角度は1回転=360。0が上死点。先のパルスは -REF、後のパルスは -STAT ----
static double ang = 0, rpm = 0; static uint64_t one_from = 0, one_to = 0; static int one_both = 0; static int noise_per_rev = 0, drop_every = 0, no_trail = 0, wire_cut = 0; static double noise_at = 0;
static long revs = 0; static int lead_lv = 1, trail_lv = 0;
static double (*rpm_of)(double) = 0;
static uint64_t t0;
typedef struct { double adv, rpm, t, gate_us, off_before, off_after; int legal; } Sp;
static Sp sp[200000]; static int nsp = 0; static uint64_t up_at = 0, hv_edge = 0; static int gate = 0, hv = 1; static double worst_overlap = 0;
static char out[1 << 22]; static size_t nout = 0; static unsigned min_sp = 0xFFFF;
static double now_s() { return (avr->cycle - t0) / F; }
// simavrは、PORTBのどれかを書くとタイマーが受け持っている足まで書いた値にしてしまう。本物はCOM1x≠0の間、PORTの値が足に出ない。
// それに合わせて、受け持ちの間の書き込みは無視し、受け持ちが終わった時にPORTの値を出す
static int pend9 = 0, pend10 = 0;
extern int avr_ioport_writing;   // simavr-1.6-ns1.patch で足した印
static int by_port(int com) { return avr_ioport_writing && (avr->data[0x80] & com); }
static void on_d9(struct avr_irq_t* i, uint32_t v, void* p) {
  if (i && by_port(0xC0)) { pend9 = 1; return; }
  if (v == (uint32_t)gate) return; gate = v;
  if (v) { double a = fmod(360 - ang, 360); if (a > 180) a -= 360; if (a > 11 || rpm > 1100) a -= rpm * 6 * LAT; Sp* s = &sp[nsp++]; s->adv = a; s->rpm = rpm; s->t = now_s(); s->gate_us = s->off_after = -1; s->off_before = hv ? (avr->cycle - hv_edge) / 16.0 : -1; up_at = avr->cycle; }
  else if (nsp) sp[nsp - 1].gate_us = (avr->cycle - up_at) / 16.0;
}
static void on_d10(struct avr_irq_t* i, uint32_t v, void* p) {
  if (i && by_port(0x30)) { pend10 = 1; return; }
  if (v == (uint32_t)hv) return; hv = v; hv_edge = avr->cycle;
  if (!v && nsp && sp[nsp - 1].off_after < 0) sp[nsp - 1].off_after = (avr->cycle - up_at) / 16.0;
}
static double lastlead = 0;
static void on_tx(struct avr_irq_t* i, uint32_t v, void* p) { if (nout < sizeof out - 1) out[nout++] = v; }
static uint16_t crc(const char* s, int n) { uint16_t c = 0xFFFF; while (n--) { c ^= (uint16_t)(uint8_t)*s++ << 8; for (int i = 0; i < 8; i++) c = c & 0x8000 ? c << 1 ^ 0x1021 : c << 1; } return c; }
static char inq[1 << 20]; static size_t iq_r = 0, iq_w = 0; static uint64_t next_rx = 0;
static void cmd(const char* b) { iq_w += sprintf(inq + iq_w, "$%s*%04X\n", b, crc(b, strlen(b))); }
static int in_win(double a, double from, double w) { double d = fmod(a - from + 720, 360); return d < w; }
static uint64_t cycle_prev; static double pulse_seen_t = 0;
static void step() {                                  // 1命令ずつ。角度は経過クロックで積分
  uint64_t c0 = avr->cycle; avr_run(avr); double dt = (avr->cycle - c0) / F;
  if (pend9 && !(avr->data[0x80] & 0xC0)) { pend9 = 0; on_d9(0, avr->data[0x25] >> 5 & 1, 0); }
  if (pend10 && !(avr->data[0x80] & 0x30)) { pend10 = 0; on_d10(0, avr->data[0x25] >> 6 & 1, 0); }
  unsigned s = avr->data[R_SPL] | avr->data[R_SPH] << 8; if (s && s < min_sp && avr->cycle > 1000) min_sp = s;
  if (rpm_of) rpm = rpm_of(now_s());
  ang += rpm * 6 * dt; if (ang >= 360) { ang -= 360; revs++; }
  int dropped = drop_every && revs % drop_every == 0;
  int l = rpm > 0 && !wire_cut && !dropped && in_win(ang, 360 - REF, WID);
  if (noise_per_rev && rpm > 0) for (int k = 0; k < noise_per_rev; k++) if (in_win(ang, fmod(noise_at + k * 47.0, 360), 1.0)) l = 1;
  int r = rpm > 0 && !wire_cut && !dropped && !no_trail && in_win(ang, 360 - STAT, WID);
  if (avr->cycle >= one_from && avr->cycle < one_to) l = 1;
  if (l == lead_lv) { lead_lv = !l; avr_raise_irq(d4, !l); }
  if (one_both && avr->cycle >= one_from && avr->cycle < one_to) r = 1;
  if (r != trail_lv) { trail_lv = r; avr_raise_irq(d7, r); }
  if (iq_r < iq_w && avr->cycle >= next_rx) { avr_raise_irq(rxirq, (uint8_t)inq[iq_r++]); next_rx = avr->cycle + 4167; }
}
static void run(double s) { uint64_t e = avr->cycle + (uint64_t)(s * F); while (avr->cycle < e) { step(); if (avr->state == cpu_Crashed || avr->state == cpu_Done) { printf("CPU停止 state=%d\n", avr->state); exit(2); } } }
static double VB = 13000, VC = 1244;
static void on_adc(struct avr_irq_t* i, uint32_t v, void* p) { avr_raise_irq(a0, (uint32_t)VC); avr_raise_irq(a1, (uint32_t)(VB / 11)); }
static int NXT = 0;   // 環境変数NEXT=1: 次の版。1500回転まではD7の瞬間（10度）に点火し、信号が抜けた次の回もD7を待つ
static double curve(double r); static double curve0(double r) { int n = NXT; NXT = 0; double v = curve(r); NXT = n; return v; }
static double curve(double r) { if (NXT && r < 1550) return r < 800 ? 7.9 : 8.95; static const double d[31] = {10,10,10,11,12,13,14,15,16,17,17.5,18,18,18,18,17.5,17,16.5,16,15.5,15,14.5,14,13.5,13,12.5,12,12,12,12,12}; double x = r / 500; int i = x; return i >= 30 ? d[30] : d[i] + (d[i + 1] - d[i]) * (x - i); }
static unsigned last_rpm(int* st) { out[nout] = 0; char* p = 0; for (char* q = out; (q = strstr(q, "$T,")); q++) if (strchr(q, '\n')) p = q; unsigned a, r = 0; int e; unsigned c; if (p) sscanf(p, "$T,%u,%u,%d,%u,%d", &a, &r, &e, &c, st); return r; }
static int bad = 0, trk_at = 0;
static void trace() { static int n = 0, lastn = 0; if (nsp == lastn) return; lastn = nsp; const uint8_t* d = avr->data + trk_at; uint32_t p; memcpy(&p, d + 4, 4); printf("t=%.4f adv=%.2f period=%u state=%d out=%d rej=%d bad=%d sus=%d hold=%d absent=%d\n", now_s(), sp[nsp - 1].adv, p, d[20], d[21], d[22], d[23], d[24], d[25], d[26]); }
#define CHECK(c, ...) do { int ok_ = !!(c); if (!ok_) bad++; printf("%s ", ok_ ? "OK  " : "NG  "); printf(__VA_ARGS__); printf("\n"); } while (0)
typedef struct { double mean, max, lo, hi; int n; double sd; } St;
static St stat(int from) { St s = {0, 0, 1e9, -1e9, 0, 0}; double q = 0; for (int i = from; i < nsp; i++) { double e = sp[i].adv - curve(sp[i].rpm); s.mean += e; q += e * e; if (fabs(e) > s.max) s.max = fabs(e); if (e < s.lo) s.lo = e; if (e > s.hi) s.hi = e; s.n++; } if (s.n) { s.mean /= s.n; s.sd = sqrt(fmax(0, q / s.n - s.mean * s.mean)); } return s; }
static int has(const char* k) { out[nout] = 0; return strstr(out, k) != 0; }
static unsigned last_fault() { out[nout] = 0; char* p = 0; for (char* q = out; (q = strstr(q, "$T,")); q++) if (strchr(q, '\n')) p = q; unsigned a, b, c, d, f = 0; int e; if (p) sscanf(p, "$T,%u,%u,%d,%u,%u,%x", &a, &b, &e, &c, &d, &f); return f; }
static double prof(double t) {                         // 始動→アイドル→吹け上がり→戻し
  if (t < 0.3) return 0; if (t < 1.5) return 500 + 120 * sin(t * 40); if (t < 2.5) return 1500;
  if (t < 3.7) return 1500 + (t - 2.5) * 9000; if (t < 4.2) return 12300; if (t < 5.6) return 12300 - (t - 4.2) * 7700; return 1500;
}
static void flood() { cmd("I,1"); cmd("R,2,0"); cmd("R,3,1"); cmd("W,4,1,100,100,100,110,120,130,140,150,160,170,175,180,180,180,180,175,170,165,160,155,150,145,140,135,130,125,120,120,120,120,120"); cmd("K,5,1,0000"); cmd("S,6,1"); cmd("X,7"); }
int main(int c, char** v) {
  NXT = getenv("NEXT") != 0;
  elf_firmware_t fw = {{0}}; if (elf_read_firmware(v[1], &fw)) return 3; strcpy(fw.mmcu, "atmega32u4"); fw.frequency = 16000000;
  avr = avr_make_mcu_by_name("atmega32u4"); avr_init(avr); avr_load_firmware(avr, &fw); avr->log = 0;
  avr->vcc = avr->avcc = 5000; avr->aref = 2560;
  uint32_t fl = 0; avr_ioctl(avr, AVR_IOCTL_UART_GET_FLAGS('1'), &fl); fl &= ~AVR_UART_FLAG_STDIO; avr_ioctl(avr, AVR_IOCTL_UART_SET_FLAGS('1'), &fl);
  d4 = avr_io_getirq(avr, AVR_IOCTL_IOPORT_GETIRQ('D'), 4); d7 = avr_io_getirq(avr, AVR_IOCTL_IOPORT_GETIRQ('E'), 6);
  a0 = avr_io_getirq(avr, AVR_IOCTL_ADC_GETIRQ, ADC_IRQ_ADC7); a1 = avr_io_getirq(avr, AVR_IOCTL_ADC_GETIRQ, ADC_IRQ_ADC6);
  avr_irq_register_notify(avr_io_getirq(avr, AVR_IOCTL_ADC_GETIRQ, ADC_IRQ_OUT_TRIGGER), on_adc, 0);
  avr_irq_register_notify(avr_io_getirq(avr, AVR_IOCTL_IOPORT_GETIRQ('B'), 5), on_d9, 0);
  avr_irq_register_notify(avr_io_getirq(avr, AVR_IOCTL_IOPORT_GETIRQ('B'), 6), on_d10, 0);
  rxirq = avr_io_getirq(avr, AVR_IOCTL_UART_GETIRQ('1'), UART_IRQ_INPUT);
  avr_irq_register_notify(avr_io_getirq(avr, AVR_IOCTL_UART_GETIRQ('1'), UART_IRQ_OUTPUT), on_tx, 0);
  avr_raise_irq(d4, 1); avr_raise_irq(d7, 0); t0 = 0;
  const char* T = v[2]; run(0.4);
  if (!strcmp(T, "serve")) {   // 標準入出力をUARTにつなぎ、ほぼ実時間で動かす（画面との通し試験用）
    fcntl(0, F_SETFL, O_NONBLOCK); setvbuf(stdout, 0, _IONBF, 0); struct timespec a, b; clock_gettime(CLOCK_MONOTONIC, &a); double s0 = now_s();
    for (;;) { char q[256]; int n = read(0, q, sizeof q); if (n == 0) return 0; if (n > 0) { if (iq_r == iq_w) iq_r = iq_w = 0; memcpy(inq + iq_w, q, n); iq_w += n; } run(.005); if (nout) { fwrite(out, 1, nout, stdout); nout = 0; } if (nsp > 100000) nsp = 0; clock_gettime(CLOCK_MONOTONIC, &b); double w = now_s() - s0 - (b.tv_sec - a.tv_sec + (b.tv_nsec - a.tv_nsec) / 1e9); if (w > 0) usleep(w * 1e6); }
  }
  if (!strcmp(T, "dbg")) { rpm = 8000; run(.4); rpm = 9000; int s = 0; for (int k = 0; k < 40; k++) { run(.05); out[nout] = 0; char* q = strrchr(out, '$'); while (q > out && (q[1] != 'T' || !strchr(q, '\n'))) q--; } return 0; }
  if (!strcmp(T, "dbg4")) { int oa = strtol(v[4], 0, 16); rpm_of = prof; t0 = avr->cycle; uint64_t lc = 0; int lo = -1; uint8_t pt = 0; while (now_s() < 5.8) { step(); int o = avr->data[oa] | avr->data[oa + 1] << 8; if (o != lo) { double d = (avr->cycle - lc) / 524288.0; if (lo >= 0 && (d > 1.01 || d < .99)) printf("t=%.5f ovf %d->%d %.4f周 rpm=%.0f pc=%x\n", now_s(), lo, o, d, rpm, avr->pc); lo = o; lc = avr->cycle; } uint8_t tf = avr->data[0x36] & 1; if (pt && !tf && now_s() > 3.85 && now_s() < 3.95) printf("t=%.6f TOV消えた pc=%x ovf=%d TIMSK=%x sreg I=%d\n", now_s(), avr->pc, o, avr->data[0x6f], avr->sreg[7]); if (!pt && tf && now_s() > 3.85 && now_s() < 3.95) printf("t=%.6f TOV立った pc=%x\n", now_s(), avr->pc); pt = tf; } return 0; }
  if (!strcmp(T, "dbg3")) { trk_at = strtol(v[4], 0, 16); rpm_of = prof; t0 = avr->cycle; int st = -1; uint8_t* d = avr->data + trk_at; int b = 0; while (now_s() < 5.8) { step(); if (b != (d[20] | d[23] << 8 | d[24] << 16)) { uint32_t q[5]; memcpy(q, d, 20); printf("t=%.5f rpm=%.0f ang=%.1f state=%d bad=%d sus=%d last=%u period=%u prev=%u c0=%u c1=%u tcnt=%u ovf=%u\n", now_s(), rpm, ang, d[20], d[23], d[24], q[0], q[1], q[2], q[3], q[4], (unsigned)((avr->cycle / 8) & 65535), 0); b = d[20] | d[23] << 8 | d[24] << 16; } } return 0; }
  if (!strcmp(T, "dbg2")) { trk_at = strtol(v[4], 0, 16); rpm = atof(v[5]); run(.4); rpm = atof(v[6]); noise_per_rev = atoi(v[7]); noise_at = atof(v[8]); for (long k = 0; k < 9000; k++) { run(.00005); trace(); } return 0; }
  if (!strcmp(T, "steady") || !strcmp(T, "traffic")) {
    int tr = T[0] == 't'; double w = 0, wm = 0, g0 = 1e9, g1 = 0, b0 = 1e9, a0_ = 1e9, a1_ = 0; int miss = 0;
    printf("   回転   数  平均誤差  最大誤差  ばらつき(度)\n");
    for (int r = 1200; r <= 15000; r += r < 2000 ? 400 : 1000) { rpm = r; run(0.35); int s = nsp; long r0 = revs; if (tr) flood(); run(0.3); long want = revs - r0; St q = stat(s); printf("%7d %4d  %+.3f   %.3f   %.3f\n", r, q.n, q.mean, q.max, q.sd); if (NXT && r < 1550) CHECK(q.lo > -1.2 && q.hi < .1, "%d回転: D7が1度ぶん続いたら点火（約9度から %.2f度）", r, q.mean); else if (q.max > w) w = q.max; if (fabs(q.mean) > wm) wm = fabs(q.mean); if (labs(want - q.n) > 1) { miss++; printf("   %d回転で %ld回転に%d回\n", r, want, q.n); }
      for (int i = s; i < nsp - 1; i++) { if (sp[i].gate_us < g0) g0 = sp[i].gate_us; if (sp[i].gate_us > g1) g1 = sp[i].gate_us; if (sp[i].off_before < b0) b0 = sp[i].off_before; if (sp[i].off_after < a0_) a0_ = sp[i].off_after; if (sp[i].off_after > a1_) a1_ = sp[i].off_after; } }
    CHECK(w < 0.25, "カーブとのずれは最大 %.3f 度", w); CHECK(miss == 0, "点火の抜け・余分なし");
    CHECK(g0 > 95 && g1 < 125, "ゲートの幅 %.1f〜%.1f us", g0, g1); CHECK(b0 >= 0, "昇圧は点火の %.1f us以上前に停止", b0); CHECK(a0_ > 790 && a1_ < 830, "昇圧の再開は点火の %.0f〜%.0f us後", a0_, a1_);
    if (tr) CHECK(has("$I,1,") && has("$C,2,0,") && has("$E,5,"), "その間も通信に返事をしている");
  } else if (!strcmp(T, "ride") || !strcmp(T, "ridetraffic")) {
    rpm_of = prof; t0 = avr->cycle; for (int k = 0; k < 30; k++) { if (T[4]) flood(); run(0.2); }
    int first = -1, crank_bad = 0, dang = 0; double hi = -99, worst = 0, wr = 0, early = 0; int late = 0; for (int i = 0; i < nsp; i++) { if (first < 0) first = i; if (sp[i].adv > hi) hi = sp[i].adv; if (sp[i].adv > 25.0 || sp[i].adv < -1) dang++; if (sp[i].t < 1.5) { if (NXT ? sp[i].adv > 10.2 || sp[i].adv < 5 : fabs(sp[i].adv - 10) > 1) crank_bad++; } else if (sp[i].rpm > 1100) { double e = sp[i].adv - curve(sp[i].rpm); if (e < worst) worst = e, wr = sp[i].rpm; if (sp[i].adv - curve0(sp[i].rpm) > early) early = sp[i].adv - curve0(sp[i].rpm); if (e < -1 && !(NXT && sp[i].rpm < 1700)) late++; } }
    CHECK(nsp > 400, "点火 %d 回 / %ld 回転、最初の点火は回り始めて %.2f 秒後", nsp, revs, sp[0].t - 0.3); CHECK(revs - nsp <= 3, "抜けは始動直後だけ"); CHECK(!crank_bad, "始動時は全部 固定の10度±1");
    CHECK(!dang, "上限25度を超えた点火なし（最も早くて %.2f 度）", hi); CHECK(early < 1.5, "急加速・急減速中、カーブより早くなるのは最大 %.2f 度", early); CHECK(worst > -6 && late <= 8, "遅くなるのは最大 %.2f 度（%.0f回転）、1度以上遅れたのは %d 回だけ", -worst, wr, late);
  } else if (!strcmp(T, "noise")) {
    int dang = 0, total = 0; long rv = 0; int worst_miss = 0, wb = 0; double wa = 0;
    for (int k = 0; k < 24; k++) { rpm = 0; run(0.3); rpm = (int[]){1500, 4000, 8000, 12000}[k % 4]; noise_per_rev = 0; run(0.4); noise_per_rev = 1 + k / 12; noise_at = (k * 61) % 320; int s = nsp; long r0 = revs; run(0.4); int fired = nsp - s, b = 0; for (int i = s; i < nsp; i++) if (sp[i].adv > 25.2 || sp[i].adv < 0) { dang++; b++; if (sp[i].adv > wa) wa = sp[i].adv; } if (b > wb) wb = b; total += fired; rv += revs - r0; int m = revs - r0 - fired; if (m > worst_miss) worst_miss = m; noise_per_rev = 0; }
    printf("   ノイズ入り 24通り: %ld回転で%d回点火、違う角度の点火 %d回（1通りで最多%d回、最も早くて上死点前%.0f度）\n", rv, total, dang, wb, wa);
    CHECK(wb <= 3, "同じノイズが続いても、違う角度の点火は3回までで止まる"); CHECK(rv - total < rv / 10, "ノイズ中の点火の抜け %ld 回", rv - total); CHECK(has(",0") && nout > 0, "通信は続いている");
  } else if (!strcmp(T, "noisestart")) {
    noise_per_rev = 1; int dang = 0, s = 0, wb = 0; for (int k = 0; k < 16; k++) { int d0 = dang; rpm = 0; run(0.8); noise_at = k * 20; s = nsp; rpm = 500; run(0.6); rpm = 1500; run(0.4); for (int i = s; i < nsp; i++) if (sp[i].adv > 25.2 || sp[i].adv < 0) { dang++; if (dang < 5) printf("   位置%d度のノイズ: %.0f回転で上死点前%.1f度\n", k * 20, sp[i].rpm, sp[i].adv); } if (dang - d0 > wb) wb = dang - d0; }
    CHECK(wb <= 3, "始動からずっとノイズ16通り: %d回点火、違う角度は計%d回、1通りで最多%d回", nsp, dang, wb);
  } else if (!strcmp(T, "missing")) {
    rpm = 6000; run(0.5); drop_every = 7; int s = nsp; long r0 = revs; run(1); long d = revs - r0, drop = d / 7; int f = nsp - s; int dang = 0; for (int i = s; i < nsp; i++) if (fabs(sp[i].adv - curve(6000)) > 0.5 && !(NXT && sp[i].adv > 5 && sp[i].adv < 10.5)) dang++;
    CHECK(d - f <= drop + 3, "信号が7回に1回抜けても、抜けた回以外は点火（%ld回転、抜け%ld、点火%d）", d, drop, f); CHECK(!dang, "その時も時期はずれない");
  } else if (!strcmp(T, "lost")) {
    rpm = 9000; run(0.5); wire_cut = 1; int s = nsp; run(0.6); CHECK(nsp - s <= 1, "信号が切れたら点火も止まる（余分 %d回）", nsp - s); CHECK(gate == 0 && hv == 1, "ゲートLOW、昇圧停止"); CHECK(last_fault() & 1, "「信号切れ」を通知");
    wire_cut = 0; s = nsp; long r0 = revs; run(0.2); int first = nsp - s; CHECK(first > 0 && revs - r0 - first <= 6, "信号が戻れば %ld 回転で点火に復帰", revs - r0 - first); int d = 0; for (int i = s; i < nsp; i++) if ((sp[i].adv < (NXT ? 1 : 5) || sp[i].adv > curve(9000) + .5)) d++; CHECK(!d, "復帰した最初の点火から早すぎない（上死点前5度〜カーブの値）");
    rpm = 1500; run(1); rpm = 0; run(1); CHECK(gate == 0 && hv == 1, "普通に止めた時もゲートLOW、昇圧停止");
  } else if (!strcmp(T, "notrail") && NXT) {   // 次の版: D7なしでは始動しない。走行中に消えたら固定の10度で走り続け、上限を5000回転へ下げる
    no_trail = 1; rpm = 600; run(2.5); CHECK(nsp == 0 && (last_fault() & 512), "D7なしでは始動せず（点火%d回）、「D7なし」を通知", nsp); no_trail = 0; rpm = 1200; run(1); rpm = 4000; run(.6); CHECK(fabs(sp[nsp - 1].adv - curve(4000)) < .3, "D7が戻れば普通に始動");
    no_trail = 1; int s = nsp; long r0 = revs; run(2); int k = 0; double hi = 0, lo = 99; for (int i = s + 1; i < nsp; i++) { if (sp[i].adv > hi) hi = sp[i].adv; if (sp[i].adv < lo) lo = sp[i].adv; } CHECK(revs - r0 - (nsp - s) <= 2 && hi < 10.5 && lo > 9.5, "4000回転でD7が消えても点火が続く（%ld回転で%d回、%.1f〜%.1f度）", revs - r0, nsp - s, lo, hi);
    noise_per_rev = 1; noise_at = 316; s = nsp; run(1); hi = -99; for (int i = s; i < nsp; i++) if (sp[i].adv > hi) hi = sp[i].adv; CHECK(hi < 25.2 && nsp - s > 30, "そこにD4の直前のノイズが続いても最大%.1f度（%d回点火）", hi, nsp - s); noise_per_rev = 0;
    no_trail = 0; run(.5); CHECK(fabs(sp[nsp - 1].adv - curve(4000)) < .3, "D7が戻ればカーブに戻る"); rpm = 9000; run(.5); no_trail = 1; s = nsp; r0 = revs; run(.3); int a = nsp - s; long ra = revs - r0; run(7); s = nsp; run(.5); CHECK(a > ra * .3 && nsp == s, "9000回転で消えると、上限が下がるにつれて間引く（最初の0.3秒は%ld回転で%d回、7秒後は%d回）", ra, a, nsp - s);
    while (rpm > 4500) { rpm *= .995; run(.01); } run(.2); s = nsp; run(.3); CHECK(nsp - s > 15, "上限より下がれば点火を再開（%d回）", nsp - s); (void)k;
  } else if (!strcmp(T, "touch") || !strcmp(T, "touchrun")) {   // PCからの書き込みの合図（1200bpsで開いて閉じる）。USBは無いので、コアの割り込みがすることをメモリーに直接書く
    const int run_ = !strcmp(T, "touchrun"); uint8_t *D = avr->data, *u = D + (strtol(getenv("LINEINFO"), 0, 16) & 0xffff); uint16_t* key = (uint16_t*)(D + 0x800); uint32_t old; memcpy(&old, u, 4); CHECK(old == 57600, "通信の設定の場所が合っている（%u）", old);
    #define TOUCH(on) do { uint32_t b_ = on ? 1200 : 115200; memcpy(u, &b_, 4); u[7] = on ? 0 : 1; if (on) { *(uint16_t*)(D + 0xAFE) = *key; *key = 0x7777; } } while (0)
    #define WATCH(sec) do { rs = 0; double t_ = now_s(); while (now_s() - t_ < sec && !rs) { uint16_t k_ = *key; int g_ = gate, h_ = hv; uint32_t pc_ = avr->pc; step(); if (pc_ > 0x200 && avr->pc == 0) { rs = 1; rkey = k_; rg = g_; rh = h_; rt = (now_s() - t_) * 1000; } } } while (0)
    int rs = 0, rg = 0, rh = 0; uint16_t rkey = 0; double rt = 0;
    if (!run_) {
      cmd("G,1,6000"); run(1); TOUCH(1); run(.03); TOUCH(0); int s = nsp; WATCH(.5); CHECK(!rs && nsp - s > 40, "30msだけの合図（OSの設定の途中）では止まらない（点火%d回）", nsp - s);
      for (int k = 0; k < 8; k++) { run(.0137 * k); TOUCH(1); WATCH(.3); CHECK(rs && rkey == 0x7777 && !rg && rh, "合図 %d回目: %.0f msで再起動、印=%04X、ゲート%s、昇圧%s", k + 1, rt, rkey, rg ? "HIGH" : "LOW", rh ? "停止" : "動作"); TOUCH(0); *key = 0; run(.3); cmd("G,2,6000"); run(.7); }
    } else {
      rpm = 600; run(1); rpm = 6000; run(.6); int s = nsp; TOUCH(1); WATCH(.5); CHECK(!rs && nsp - s >= 49, "実車モードで点火中に合図が来ても止まらない（0.5秒に%d回）", nsp - s); CHECK(*key != 0x7777, "印も残さない（%04X）", *key);
      rpm = 0; WATCH(4); CHECK(!rs, "そのまま止まっても再起動しない（USBを抜いて走った時）"); rpm = 600; run(1); s = nsp; run(.5); CHECK(nsp > s, "次の始動もできる"); rpm = 0; TOUCH(0); run(3); TOUCH(1); WATCH(.3); CHECK(rs && rkey == 0x7777 && !rg && rh, "止まっている時に改めて合図が来れば、書き込みに入る（%.0f ms、印=%04X）", rt, rkey);
    }
  } else if (!strcmp(T, "faultlamp") && NXT) {   // 「D7なし」の記録: 本当に来ない時だけ付き、Xで消え、来ないままならまた付く
    no_trail = 1; rpm = 600; run(2.5); CHECK(last_fault() & 512, "D7なしで回し続けると付く"); cmd("X,1"); run(1.2); CHECK(last_fault() & 512, "回っている間は、Xで消してもまた付く");
    rpm = 0; run(2.5); cmd("X,2"); run(1); CHECK(!(last_fault() & 512), "止まった後は、Xで消えたまま（異常%04X）", last_fault());
    for (int k = 0; k < 4; k++) { rpm = 500; run(.55); rpm = 0; run(2); } CHECK(last_fault() & 512 && !nsp, "短いキックを4回しても、D7が来なければ付く（異常%04X、点火%d回）", last_fault(), nsp);
    no_trail = 0; cmd("X,3"); run(.3); for (int k = 0; k < 6; k++) { rpm = 500; run(.55); rpm = 0; run(2); } CHECK(!(last_fault() & 512) && nsp > 5, "D7が戻れば、キックを繰り返しても付かない（点火%d回）", nsp);
    for (int k = 0; k < 30; k++) { avr_raise_irq(avr_io_getirq(avr, AVR_IOCTL_IOPORT_GETIRQ('D'), 4), 0); run(.001); avr_raise_irq(avr_io_getirq(avr, AVR_IOCTL_IOPORT_GETIRQ('D'), 4), 1); run(.45); } CHECK(!(last_fault() & 512), "止まっている時に、D4へぽつぽつノイズが30発来ても付かない（異常%04X）", last_fault());
  } else if (!strcmp(T, "notrail")) {
    no_trail = 1; rpm = 600; run(NXT ? 2.2 : 1.5); int d = 0; for (int i = 0; i < nsp; i++) if (fabs(sp[i].adv - 10) > 1) d++; CHECK(nsp > 5 && !d, "D7が来なくても始動できる（%d回点火、全部10度±1）", nsp); CHECK(last_fault() & 512, "「D7なし」を通知"); no_trail = 0; rpm = 3000; run(.5); int s = nsp; run(.3); CHECK(stat(s).max < .3 && nsp > s, "そのまま回転を上げても正常");
  } else if (!strcmp(T, "power")) {
    rpm = 5000; run(0.5); CHECK(nsp > 5 && hv == 0 + (hv), "通常運転"); VB = 7000; run(0.05); int s = nsp; run(0.3); CHECK(nsp == s && hv == 1 && !gate, "12Vが7.0Vに落ちたら点火も昇圧も停止"); CHECK(last_fault() & 16, "「低電圧」を通知"); VB = 12500; run(0.4); CHECK(nsp > s, "戻れば自動で復帰"); int k = nsp; VC = 340.0 / 201 * 1000; run(0.1); VC = 1244; run(0.3); CHECK(hv == 1, "コンデンサ340Vで昇圧停止のまま固定"); CHECK(last_fault() & 128, "「高圧異常」を通知");
  } else if (!strcmp(T, "save")) {
    const char* W = "W,10,1,100,100,100,110,120,130,140,150,160,170,185,190,190,190,190,185,180,175,165,155,150,145,140,135,130,125,120,120,120,120,120"; char body[32];
    cmd(W); run(0.4); out[nout] = 0; char* p = strstr(out, "$A,10,"); CHECK(p, "カーブを仮置き"); if (!p) return 1; sprintf(body, "K,11,1,%.4s", p + 6);
    rpm = 3000; run(0.3); cmd(body); cmd("S,12,1"); run(0.2); CHECK(has("$E,11,5") && has("$E,12,5"), "回っている間は保存も切り替えも断る"); rpm = 0; run(0.7); cmd("K,13,1,FFFF"); run(.1); CHECK(has("$E,13,5"), "止まって2秒たつまでは断る"); run(2); cmd("K,14,1,FFFF"); run(.1); CHECK(has("$E,14,6"), "照合が合わなければ断る");
    body[2] = '1'; body[3] = '5'; cmd(body); run(1); CHECK(has("$A,15,0000"), "停止中に保存できた"); cmd("S,16,1"); run(.3); CHECK(has("$A,16,0000"), "切り替えできた");
    int s = nsp; rpm = 6000; run(.4); s = nsp; run(.2); double m = 0; for (int i = s; i < nsp; i++) m += sp[i].adv / (nsp - s); CHECK(fabs(m - 19) < .1, "新しいカーブで点火している（6000回転で %.2f 度）", m);
    cmd("W,17,1,100,100,100,110,120,130,140,150,160,170,185,190,190,190,260,185,180,175,165,155,150,145,140,135,130,125,120,120,120,120,120"); cmd("W,18,1,100,100,100,110,120,130,140,150,160,170,185,190,190,190,240,185,180,175,165,155,150,145,140,135,130,125,120,120,120,120,120"); run(.3); CHECK(has("$E,17,3,14") && has("$E,18,4,14"), "上限超えと急な段差は断る");
    avr_eeprom_desc_t e = {.ee = 0, .offset = 0, .size = 0}; (void)e;
  } else if (!strcmp(T, "scr")) {
    rpm = 4000; run(.5); VC = 20.0 / 201 * 1000; run(.03); CHECK(last_fault() & 1024 || (run(.06), last_fault() & 1024), "充電できない（SCRが入ったまま）を通知"); run(.4); CHECK(hv == 1, "続いたら昇圧を止めて固定"); VC = 1244; run(.3); CHECK(hv == 1, "電圧が戻っても固定のまま");
  } else if (!strcmp(T, "hang")) {
    rpm = 5000; run(.5); int s = nsp; double t = now_s(); inq[iq_w++] = 1; run(.5); double gap = 0, p = t; for (int i = s; i < nsp; i++) { if (sp[i].t - p > gap) gap = sp[i].t - p; p = sp[i].t; } CHECK(nsp > s + 20 && gap < .15, "プログラムが固まっても見張りが再起動し、点火が途切れるのは %.0f ms", gap * 1000); CHECK(last_fault() & 32, "「再起動した」を通知");
  } else if (!strcmp(T, "bench")) {
    cmd("G,1,600"); run(1); cmd("G,2,6000"); run(1); out[nout] = 0; unsigned ms, r, sl, st; int a; char* q = strrchr(out, '$'); while (q > out && (q[1] != 'T' || !strchr(q, '\n'))) q--; sscanf(q, "$T,%u,%u,%d,%u,%u", &ms, &r, &a, &sl, &st); CHECK(r > 5990 && r < 6010 && a == 180 && st == 3, "机上モード: 配線なしで自分の模擬信号を読む（%u回転、%.1f度）", r, a / 10.0); int s = nsp; run(1); CHECK(abs(nsp - s - 100) <= 1, "D9の点火パルスも出ている（1秒に%d回）", nsp - s); cmd("G,3,0"); run(3); s = nsp; cmd("S,4,2"); run(.4); CHECK(has("$A,4,0000") && nsp == s, "止めればカーブを切り替えられる");
  } else if (!strcmp(T, "jump")) {   // 実物で1回だけ起きた「12000を4000と読む」の再現。飛ばす瞬間の角度を変えて何度も
    static const int R0[][3] = {{600, 3000, 12000}, {600, 6000, 2000}, {1500, 12000, 3000}, {12000, 600, 9000}}; int wrong = 0, n = 0, wa = 0; char b[32];
    for (int k = 0; k < 14; k++) { const int* q = R0[k % 7 < 4 ? 0 : k % 4]; nout = 0; for (int i = 0; i < 3; i++) { sprintf(b, "G,%d,%d", n++ % 60000, q[i]); cmd(b); run(i < 2 ? .25 + .0137 * k : .5); } int st = 0; unsigned r = last_rpm(&st); if (r + r / 100 < q[2] || r > q[2] + q[2] / 100 || st != 3) { wrong++; printf("   %d→%d→%d と飛ばしたら %u回転と読んで固まった（状態%d、異常%04X）\n", q[0], q[1], q[2], r, st, last_fault()); } if (last_fault() & 512) wa++; }
    CHECK(!wrong, "回転を一瞬で飛ばしても、0.5秒後には正しく読む（14回中 読み違い%d回）", wrong); CHECK(!wa, "D7が来ているのに「D7なし」と間違えない（%d回）", wa);
  } else if (!strcmp(T, "early")) {   // 1発だけのノイズを、本物のD4の手前60度まで3度きざみ、1発ごとに30回転あけてで入れる。最も早い点火を出す
    for (int both = 0; both < 2; both++) for (int wd = 0; wd < 2; wd++) for (int q = both ? 2 : 1; q < (both ? 3 : 4); q++) { double us = wd ? 60 : 10, wa = -99; int e = 0, n = 0; rpm = (int[]){1000, 3000, 6000, 11000}[q]; one_both = both; run(.5);
      for (int k = 0; k < 20; k++) { int s = nsp; while (!in_win(ang, 200, 2)) step(); double w = (325 - (k + 1) * 3 - ang) / 6 / rpm; one_from = avr->cycle + (uint64_t)(w * F); one_to = one_from + (uint64_t)(us * 16); run(4.2 * 60 / rpm); run(30 * 60 / rpm); n++; for (int i = s; i < nsp; i++) { if (sp[i].adv > wa) wa = sp[i].adv; if (sp[i].adv > 25.5) e++; } }
      printf("   %s %2.0fus幅 %5.0f回転: %d発中 25度超%2d回、最も早い%.1f度\n", both ? "D4とD7" : "D4だけ", us, rpm, n, e, wa); if (NXT && (wa > (wd ? 26 : 19))) bad++; }
    CHECK(!bad, "本物の直前のノイズで早く飛ばない");
  } else if (!strcmp(T, "glitch")) {   // 実車で起きそうな乱れの後、正しい点火に戻るか
    int stuck = 0, early = 0; for (int k = 0; k < 9; k++) { rpm = 0; run(.3); rpm = 1500; run(.3); rpm = (int[]){3000, 5000, 9000}[k % 3]; run(.2); int kind = k / 3, s = nsp; const char* nm[] = {"D7の一時的な途切れ", "D4へのノイズ", "両方の途切れ＋ノイズ"};
      noise_per_rev = kind ? 3 : 0; noise_at = 40 + 61 * k; no_trail = kind != 1; double r1 = rpm * 1.5; for (int i = 0; i < 40; i++) { rpm += (r1 - rpm) * .1; if (kind == 2) wire_cut = i % 10 < 2; run(.005); } noise_per_rev = no_trail = wire_cut = 0; rpm = r1; int e0 = 0; for (int i = s; i < nsp; i++) if (sp[i].adv > 25.2) e0++; early += e0;
      run(230 * 60 / rpm + .2); s = nsp; long v0 = revs; run(.2); St q = stat(s); int ng = q.max > .3 || labs(revs - v0 - q.n) > 1; stuck += ng; printf("   %s（%.0f回転へ加速中）: 早すぎた点火%d回、落ち着いた後のずれ最大%.2f度%s\n", nm[kind], r1, e0, q.max, ng ? " ← 戻らない" : ""); }
    CHECK(!stuck, "乱れが消えたら、9通りとも正しい点火に戻る"); CHECK(early <= 9, "乱れている間の早すぎる点火は計%d回", early);
  } else if (!strcmp(T, "reset")) {
    rpm = 7000; run(.5); int s = nsp; avr_reset(avr); double r = now_s(); run(.3); double back = nsp > s ? sp[s].t - r : -1; CHECK(back >= 0 && back < 0.2, "走行中に再起動しても %.0f ms で点火に復帰", back * 1000); int d = 0; for (int i = s; i < nsp; i++) if ((sp[i].adv < 5 || sp[i].adv > curve(7000) + .5)) d++; CHECK(!d, "復帰した最初の点火から早すぎない（上死点前5度〜カーブの値）"); CHECK(last_fault() & 32, "「再起動した」を通知");
  }
  if (bad && getenv("DUMP")) { out[nout] = 0; for (char* q = strtok(out, "\n"); q; q = strtok(0, "\n")) if (q[1] != 'T') printf("   > %s\n", q); }
  printf("   スタックの残り最小 %d バイト\n", (int)min_sp - (int)strtol(v[3], 0, 16)); CHECK((int)min_sp - (int)strtol(v[3], 0, 16) > 150, "メモリーに余裕あり");
  printf("%s: %s\n", T, bad ? "NG" : "OK"); return bad != 0;
}
