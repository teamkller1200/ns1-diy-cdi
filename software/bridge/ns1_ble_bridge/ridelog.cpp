#include "ridelog.h"
#include <string.h>

uint16_t log_crc(const uint8_t* b, uint32_t n, uint16_t c) {
  while (n--) { c ^= (uint16_t)(*b++ << 8); for (int i = 0; i < 8; i++) c = c & 0x8000 ? (uint16_t)(c << 1 ^ 0x1021) : (uint16_t)(c << 1); }
  return c;
}
static void p16(uint8_t* b, uint32_t v) { b[0] = v; b[1] = v >> 8; }
static void p32(uint8_t* b, uint32_t v) { p16(b, v); p16(b + 2, v >> 16); }
static uint32_t g16(const uint8_t* b) { return b[0] | b[1] << 8; }
static uint32_t g32(const uint8_t* b) { return g16(b) | g16(b + 2) << 16; }
static const uint32_t MAGIC = 0x31474C4E;   // "NLG1"
static bool headOk(const uint8_t* h) { return g32(h) == MAGIC && g16(h + 30) == log_crc(h, 30); }

void RideLog::begin(LogFlash* f) {
  f_ = f; n_ = f->size() / SEC; if (n_ > MAXSEC) n_ = MAXSEC;
  memset(seq_, 0, sizeof seq_); memset(ride_, 0, sizeof ride_);
  head_ = headSeq_ = at_ = ready_ = rideNo_ = len_ = 0; boot_ = 1; epoch0_ = 0; active_ = have_ = false;
  for (uint32_t i = 0; i < n_; i++) {
    uint8_t h[HEAD];
    if (!f->read(i * SEC, h, HEAD) || !headOk(h)) continue;
    seq_[i] = g32(h + 4); ride_[i] = g32(h + 8);
    if (g32(h + 12) >= boot_) boot_ = g32(h + 12) + 1;
    if (seq_[i] > headSeq_) { headSeq_ = seq_[i]; head_ = i; }
    if (ride_[i] > rideNo_) rideNo_ = ride_[i];
  }
  if (!headSeq_) head_ = n_ - 1;      // 最初の1つは0番から
}
bool RideLog::blank(uint32_t s) {
  uint8_t b[256];
  for (uint32_t a = 0; a < SEC; a += sizeof b) { if (!f_->read(s * SEC + a, b, sizeof b)) return false; for (uint8_t x : b) if (x != 0xFF) return false; }
  return true;
}
// 次に使う場所を1つ空にする。空に見えても、その次が空でなければ「消している途中で電源が切れた」かもしれないので消し直す
bool RideLog::prepare() {
  uint32_t s = (head_ + 1 + ready_) % n_;
  if (!(blank(s) && blank((s + 1) % n_))) { if (!f_->erase(s * SEC)) return false; }
  seq_[s] = ride_[s] = 0; ready_++; return true;
}
bool RideLog::chunk(const uint8_t* b, uint32_t n) {
  if (!at_ || at_ + n + 3 > SEC) return false;
  uint8_t o[256], r[256]; o[0] = n; memcpy(o + 1, b, n); p16(o + 1 + n, log_crc(o, n + 1));
  uint32_t a = head_ * SEC + at_; at_ += n + 3;
  if (f_->write(a, o, n + 3) && f_->read(a, r, n + 3)) { uint32_t i = 0; while (i < n + 3 && o[i] == r[i]) i++; if (i == n + 3) return true; }
  at_ = 0; return false;              // 書けない場所は閉じて、次へ移る
}
static void slowRec(uint8_t* b, uint8_t s, uint16_t f, uint16_t v, uint16_t m, uint16_t n) { b[0] = 0xF1; b[1] = s; p16(b + 2, f); p16(b + 4, v); p16(b + 6, m); p16(b + 8, n); }
bool RideLog::open() {                // 区切り1つは単独で読めるように、時刻と遅い項目を先頭に入れる
  for (int k = 0; k < 4; k++) {
    if (!ready_ && !prepare()) return false;
    head_ = (head_ + 1) % n_; ready_--; at_ = 0;
    uint8_t h[HEAD], r[HEAD]; memset(h, 0xFF, HEAD);
    p32(h, MAGIC); p32(h + 4, ++headSeq_); p32(h + 8, rideNo_); p32(h + 12, boot_); p32(h + 16, rideStart_); p32(h + 20, bufT_);
    p32(h + 24, epoch0_ ? epoch0_ + bufT_ / 1000 : 0); h[28] = 1; h[29] = 0; p16(h + 30, log_crc(h, 30));
    if (!f_->write(head_ * SEC, h, HEAD) || !f_->read(head_ * SEC, r, HEAD) || !headOk(r)) continue;
    seq_[head_] = headSeq_; ride_[head_] = rideNo_; at_ = HEAD;
    uint8_t b[10]; slowRec(b, slowBuf_.s, slowBuf_.fault, slowBuf_.bat, slowBuf_.miss, slowBuf_.noise);
    if (chunk(b, 10)) return true;
  }
  return false;
}
void RideLog::flush() {
  if (!len_) return;
  if (!chunk(buf_, len_) && !(open() && chunk(buf_, len_))) lost++;
  len_ = 0; bufT_ = t_; slowBuf_ = slow_;
}
void RideLog::put(const uint8_t* b, uint32_t n) { if (len_ + n > 200) flush(); memcpy(buf_ + len_, b, n); len_ += n; }
void RideLog::gap(uint32_t dt) { uint8_t b[5]; b[0] = 0xF2; p32(b + 1, dt); put(b, 5); t_ += dt; }
void RideLog::putSlow(const Slow& s) { uint8_t b[10]; slowRec(b, s.s, s.fault, s.bat, s.miss, s.noise); put(b, 10); slow_ = s; }
void RideLog::startRide(uint32_t now) {
  flush(); at_ = 0; rideNo_++; rideStart_ = t_ = bufT_ = now; active_ = true;
}
void RideLog::tel(uint32_t now, const Tel& x) {
  if (!n_) return;
  bool run = x.rpm > 0 || x.st >= 2;
  uint32_t d = now - lastNow_; uint16_t dm = x.ms - lastMs_;
  if (have_ && d < 60000 && (dm > d ? dm - d : d - dm) < 60) d = dm;     // CDIの時計の方が細かい。合わない時は届いた時刻を使う
  lastNow_ = now; lastMs_ = x.ms;
  if (!run && (!active_ || now - lastRun_ > TAIL_MS)) { if (active_) flush(); have_ = false; return; }
  Slow s{(uint8_t)(x.slot & 3 | (x.st & 7) << 2), x.fault, x.bat, x.miss, x.noise};
  if (run && (!active_ || now - lastRun_ > SPLIT_MS)) { startRide(now); slow_ = slowBuf_ = s; slowAt_ = now; have_ = false; }
  if (run) lastRun_ = now;
  uint32_t dt = have_ ? d : now - t_;
  int32_t off = (int32_t)(t_ + dt - now); if (off > 200 || off < -200) dt = (int32_t)(now - t_) > 0 ? now - t_ : 0;
  have_ = true;
  uint16_t bd = s.bat > slow_.bat ? s.bat - slow_.bat : slow_.bat - s.bat;
  if (s.s != slow_.s || s.fault != slow_.fault || s.miss != slow_.miss || s.noise != slow_.noise || bd >= 1000 || (bd >= 100 && now - slowAt_ >= 1000)) { putSlow(s); slowAt_ = now; }
  if (dt > 239) { gap(dt); dt = 0; }
  uint32_t a = x.adv < 0 ? 0 : x.adv > 255 ? 255 : x.adv, r = x.rpm > 16383 ? 16383 : x.rpm, c = x.cap > 1023 ? 1023 : x.cap;
  uint8_t b[5]; b[0] = dt; p32(b + 1, r | a << 14 | c << 22); if (len_ + 5 > 200) flush(); put(b, 5); t_ += dt;
  if (!flushAt_ || now - flushAt_ >= FLUSH_MS) { flush(); flushAt_ = now ? now : 1; }
}
void RideLog::aux(uint32_t now, uint8_t id, int32_t v) {
  if (!active_ || !have_ || id >= 4) return;
  if (v == auxLast_[id] && now - auxAt_[id] < 5000) return;
  if (now - auxAt_[id] < 180) return;                    // 毎秒5回まで
  auxLast_[id] = v; auxAt_[id] = now; uint8_t b[6]; b[0] = 0xF3; b[1] = id; p32(b + 2, v); put(b, 6);
}
void RideLog::sync(uint32_t now, uint32_t epoch) {
  uint32_t e0 = epoch - now / 1000; int32_t df = (int32_t)(e0 - epoch0_);
  if (!epoch || (epoch0_ && df < 3 && df > -3)) return;
  epoch0_ = e0;
  if (rideNo_ && active_) { flush(); uint8_t b[9]; b[0] = 0xF4; p32(b + 1, epoch); p32(b + 5, now); bufT_ = t_; if (!chunk(b, 9)) open(); }   // 新しく開く区切りは先頭に時刻が入る
}
void RideLog::service(uint32_t now, bool quiet, bool reading) {
  if (!n_) return;
  bool run = active_ && now - lastRun_ <= TAIL_MS;
  if (len_ && now - lastNow_ > FLUSH_MS) flush();        // CDIからの行が途切れた時
  if (!quiet || reading) return;
  uint32_t want = run ? 2 : n_ / 8 < 32 ? n_ / 8 : 32;   // 止まっている間に先の分を消しておき、走行中はなるべく消さない
  if (want < 2) want = 2;
  if (ready_ < want && (run || now - eraseAt_ > 200)) { eraseAt_ = now; prepare(); }
}
int RideLog::find(uint32_t seq) { if (seq) for (uint32_t i = 0; i < n_; i++) if (seq_[i] == seq) return i; return -1; }
uint32_t RideLog::sectorsUsed() { uint32_t c = 0; for (uint32_t i = 0; i < n_; i++) c += seq_[i] != 0; return c; }
uint32_t RideLog::used(uint32_t seq) {
  int s = find(seq); if (s < 0) return 0;
  uint32_t a = HEAD; uint8_t b[256];
  while (a + 3 <= SEC) {
    uint32_t m = SEC - a < 256 ? SEC - a : 256; if (!f_->read(s * SEC + a, b, m)) break;
    uint32_t n = b[0]; if (n == 0 || n > 250 || n + 3 > m || g16(b + n + 1) != log_crc(b, n + 1)) break; a += n + 3;
  }
  return a;
}
uint32_t RideLog::rides() {           // 新しい順にたどる
  RideInfo r; uint32_t k = 0; while (k < MAXSEC && ride(k, &r)) k++; return k;
}
bool RideLog::ride(uint32_t k, RideInfo* o) {
  uint32_t top = 0xFFFFFFFF, id = 0;
  for (uint32_t j = 0; j <= k; j++) { id = 0; for (uint32_t i = 0; i < n_; i++) if (seq_[i] && ride_[i] < top && ride_[i] > id) id = ride_[i]; if (!id) return false; top = id; }
  uint32_t lo = 0xFFFFFFFF, hi = 0;
  for (uint32_t i = 0; i < n_; i++) if (seq_[i] && ride_[i] == id) { if (seq_[i] < lo) lo = seq_[i]; if (seq_[i] > hi) hi = seq_[i]; }
  uint8_t h[HEAD], b[256]; uint32_t s = find(hi); if (!f_->read(s * SEC, h, HEAD)) return false;
  *o = {id, g32(h + 12), lo, hi, HEAD, g32(h + 16), g32(h + 20), 0, false};
  uint32_t e = g32(h + 24), eAt = g32(h + 20), a = HEAD;   // 最後の区切りを読めば、終わりの時刻と時計が分かる
  while (a + 3 <= SEC) {
    uint32_t m = SEC - a < 256 ? SEC - a : 256; if (!f_->read(s * SEC + a, b, m)) break;
    uint32_t n = b[0]; if (n == 0 || n > 250 || n + 3 > m || g16(b + n + 1) != log_crc(b, n + 1)) break;
    for (uint32_t i = 1; i <= n;) { uint8_t t = b[i];
      if (t < 240) { o->endMs += t; i += 5; } else if (t == 0xF1) i += 10; else if (t == 0xF2) { o->endMs += g32(b + i + 1); i += 5; }
      else if (t == 0xF3) i += 6; else if (t == 0xF4) { e = g32(b + i + 1); eAt = g32(b + i + 5); i += 9; } else break; }
    a += n + 3;
  }
  o->lastUsed = a; if (e) o->epoch = e - (int32_t)(eAt - o->startMs) / 1000;
  if (f_->read(find(lo) * SEC, h, HEAD)) o->cut = g32(h + 20) != g32(h + 16);   // 頭の方がもう消えている
  return true;
}
int RideLog::read(uint32_t seq, uint32_t off, uint8_t* d, uint32_t n) {
  int s = find(seq); if (s < 0) return -1;
  uint32_t u = used(seq); if (off >= u) return 0; if (n > u - off) n = u - off;
  return f_->read(s * SEC + off, d, n) ? (int)n : -1;
}
