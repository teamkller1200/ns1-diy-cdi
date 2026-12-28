#include "core.h"
#ifdef __AVR__
#include <avr/pgmspace.h>
#else
#define pgm_read_word(p) (*(p))              // PCの試験用
#endif
using namespace cfg;

uint16_t crc16(const uint8_t* d, uint16_t n, uint16_t crc) {
  while (n--) {
    crc ^= (uint16_t)*d++ << 8;
    for (uint8_t i = 0; i < 8; i++) crc = crc & 0x8000 ? (crc << 1) ^ 0x1021 : crc << 1;
  }
  return crc;
}
uint16_t curve_hash(const Curve& c) {
  uint16_t h = 0xFFFF;
  for (uint8_t i = 0; i < POINTS; i++) {
    uint8_t b[2] = {(uint8_t)c.p[i], (uint8_t)((uint16_t)c.p[i] >> 8)};
    h = crc16(b, 2, h);
  }
  return h;
}
Err check_curve(const Curve& c, uint8_t* bad) {
  for (uint8_t i = 0; i < POINTS; i++) {
    *bad = i;
    if (c.p[i] < ADV_MIN || c.p[i] > ADV_MAX) return E_RANGE;
    if (i) {
      int16_t d = c.p[i] - c.p[i - 1];
      if (d > SLOPE_MAX || d < -SLOPE_MAX) return E_SLOPE;
    }
  }
  *bad = 0;
  return OK;
}
int16_t curve_at(const Curve& c, uint16_t rpm) {
  uint8_t i = rpm / RPM_STEP;
  int16_t v;
  if (i >= POINTS - 1) v = c.p[POINTS - 1];
  else {
    int16_t f = rpm - i * RPM_STEP, d = c.p[i + 1] - c.p[i];
    int32_t m = (int32_t)d * f;
    v = c.p[i] + (int16_t)((m + (m < 0 ? -(int32_t)(RPM_STEP / 2) : RPM_STEP / 2)) / (int32_t)RPM_STEP);
  }
  return v < ADV_MIN ? ADV_MIN : v > ADV_MAX ? ADV_MAX : v;
}

// ---- 保存 ----
// カーブは1つにつき2か所。古い方に書いて読み返し、合っていた時だけ新しい方として扱われる。
// 書いている途中で電源が落ちても、もう片方が残る。
// カーブ記録 70byte: 'N' '1' 版 スロット 通し番号2 点62 CRC2
// 選択記録    8byte: 'N' 'S' 版 スロット 通し番号2 CRC2
constexpr uint8_t REC = 70, SEL = 8, REC_VER = 1;
constexpr uint16_t EE_BASE = 16;   // 先頭は電源が落ちる時に化けやすいので空ける
constexpr uint16_t EE_SEL = EE_BASE + 2 * SLOTS * REC;
static uint16_t rd16(const uint8_t* b) { return b[0] | (uint16_t)b[1] << 8; }
static void wr16(uint8_t* b, uint16_t v) { b[0] = v; b[1] = v >> 8; }

static void default_curve(Curve* c) { for (uint8_t i = 0; i < POINTS; i++) c->p[i] = (int16_t)pgm_read_word(&DEFAULT_CURVE[i]); }
static void unpack(const uint8_t* b, Curve* c) { for (uint8_t i = 0; i < POINTS; i++) c->p[i] = (int16_t)rd16(b + 6 + 2 * i); }

bool Core::newest(uint16_t base, uint8_t len, uint8_t slot, uint8_t* which, uint16_t* seq, bool* dirty) {
  uint8_t b[REC]; bool have = false; *dirty = false;
  for (uint8_t k = 0; k < 2; k++) {
    bool blank = true;
    for (uint8_t i = 0; i < len; i++) { b[i] = plat_ee_read(base + k * len + i); if (b[i] != 0xFF) blank = false; }
    if (blank) continue;
    bool good = b[0] == 'N' && b[1] == (len == REC ? '1' : 'S') && b[2] == REC_VER && crc16(b, len - 2) == rd16(b + len - 2);
    if (len == REC) {
      if (b[3] != slot) good = false;
      if (good) { Curve c; uint8_t bad; unpack(b, &c); if (check_curve(c, &bad) != OK) good = false; }
    } else if (b[3] >= SLOTS) good = false;
    if (!good) { *dirty = true; continue; }
    uint16_t s = rd16(b + 4);
    if (!have || (int16_t)(s - *seq) > 0) { *which = k; *seq = s; have = true; }
  }
  return have;
}
void Core::load(uint8_t slot, Curve* c) {
  uint8_t k; uint16_t s; bool dirty; uint16_t base = EE_BASE + slot * 2 * REC;
  if (newest(base, REC, slot, &k, &s, &dirty)) {
    uint8_t b[REC];
    for (uint8_t i = 0; i < REC; i++) b[i] = plat_ee_read(base + k * REC + i);
    unpack(b, c);
  } else default_curve(c);
  if (dirty) faults_ |= F_EEPROM;
}
void Core::begin(bool warm) {
  for (uint8_t p = 0; p < PORTS; p++) { out_[p].r = out_[p].n = 0; in_[p].n = 0; in_[p].on = false; }
  job_.kind = 0; staged_ok_ = false; apply_ = false; next_t_ = next_chk_ = 0;
  faults_ = 0; if (warm) faults_ = F_WARM;
  uint8_t k; uint16_t s; bool dirty;
  active_ = 0;
  if (newest(EE_SEL, SEL, 0, &k, &s, &dirty)) active_ = plat_ee_read(EE_SEL + k * SEL + 3);
  if (dirty) faults_ |= F_EEPROM;
  Curve c;
  for (uint8_t i = 0; i < SLOTS; i++) { load(i, &c); hash_[i] = curve_hash(c); }
  load(active_, &c);
  plat_use_curve(c);
}
// kind 1=カーブ 2=選択
void Core::start_job(uint8_t kind, uint8_t port, uint16_t id, uint8_t slot) {
  uint8_t len = kind == 1 ? REC : SEL;
  uint16_t base = kind == 1 ? EE_BASE + slot * 2 * REC : EE_SEL;
  uint8_t k = 1; uint16_t s = 0; bool dirty;
  bool have = newest(base, len, slot, &k, &s, &dirty);
  Job& j = job_;
  j.kind = kind; j.port = port; j.id = id; j.slot = slot; j.phase = 0; j.i = 0; j.len = len;
  j.addr = base + (have && k == 0 ? len : 0);
  j.buf[0] = 'N'; j.buf[1] = kind == 1 ? '1' : 'S'; j.buf[2] = REC_VER; j.buf[3] = slot;
  wr16(j.buf + 4, have ? s + 1 : 1);
  if (kind == 1) for (uint8_t i = 0; i < POINTS; i++) wr16(j.buf + 6 + 2 * i, staged_.p[i]);
  wr16(j.buf + len - 2, crc16(j.buf, len - 2));
}
void Core::step_job() {   // 1回に1バイトだけ。待たない
  Job& j = job_;
  if (!j.kind || !plat_ee_ready()) return;
  if (j.phase == 0) {
    if (j.i < j.len) {
      if (plat_ee_read(j.addr + j.i) != j.buf[j.i]) plat_ee_write(j.addr + j.i, j.buf[j.i]);
      j.i++;
    } else { j.phase = 1; j.i = 0; }
    return;
  }
  for (uint8_t i = 0; i < j.len; i++)
    if (plat_ee_read(j.addr + i) != j.buf[i]) { uint8_t p = j.port; j.kind = 0; faults_ |= F_EEPROM; err(p, j.id, E_VERIFY, i); return; }
  if (j.kind == 1) {
    Curve c; unpack(j.buf, &c); hash_[j.slot] = curve_hash(c);
    if (j.slot == active_) apply_ = true;
  } else { active_ = j.slot; apply_ = true; }
  j.kind = 0;
  bool now = !apply_ || plat_stopped();
  ack(j.port, j.id, now ? 0 : 1);   // 1 = 保存はした。次に止まった時に切り替わる
}

// ---- 送る ----
void Core::put(char c) { if (wn_ < LINE_MAX - 8) w_[wn_++] = c; else wbad_ = true; }
void Core::put_u(uint16_t v) { char t[5]; uint8_t n = 0; do t[n++] = '0' + v % 10; while (v /= 10); while (n) put(t[--n]); }
void Core::put_i(int16_t v) { if (v < 0) { put('-'); put_u(-(uint16_t)v); } else put_u(v); }
void Core::put_x(uint16_t v) { for (int8_t s = 12; s >= 0; s -= 4) put("0123456789ABCDEF"[v >> s & 15]); }
void Core::open(char t) { wn_ = 0; wbad_ = false; put(t); }
bool Core::close(uint8_t mask, bool idle) {
  if (wbad_) return false;
  uint16_t h = crc16((const uint8_t*)w_, wn_), n = wn_;
  bool sent = false;
  for (uint8_t p = 0; p < PORTS; p++) {
    Out& o = out_[p];
    if (!(mask >> p & 1) || (uint16_t)(OUT_MAX - o.n) < n + 7u || (idle && o.n)) continue;
    auto q = [&o](char c) { o.b[(o.r + o.n) % OUT_MAX] = c; o.n++; };
    q('$'); for (uint8_t i = 0; i < n; i++) q(w_[i]);
    q('*'); for (int8_t s = 12; s >= 0; s -= 4) q("0123456789ABCDEF"[h >> s & 15]);
    q('\n'); sent = true;
  }
  return sent;
}
void Core::ack(uint8_t port, uint16_t id, uint16_t v) { if (port == NO_PORT) return; open('A'); put(','); put_u(id); put(','); put_x(v); close(1 << port, false); }
void Core::err(uint8_t port, uint16_t id, Err e, uint8_t d) { if (port == NO_PORT) return; open('E'); put(','); put_u(id); put(','); put_u(e); put(','); put_u(d); close(1 << port, false); }
void Core::send_info(uint8_t port, uint16_t id) {
  open('I'); put(','); put_u(id); put(','); put_u(NS1_PROTO); put(',');
  for (const char* s = NS1_FW; *s; s++) put(*s);
  put(',');
#ifdef NS1_ENGINE
  put('E');
#else
  put('B');
#endif
  const int16_t v[] = {ADV_MIN, ADV_MAX, SLOPE_MAX, REF_ANGLE, POINTS, (int16_t)RPM_STEP, SLOTS, active_};
  for (int16_t x : v) { put(','); put_i(x); }
  for (uint8_t i = 0; i < SLOTS; i++) { put(','); put_x(hash_[i]); }
  close(1 << port, false);
}
void Core::send_curve(uint8_t port, uint16_t id, uint8_t slot) {
  Curve c; load(slot, &c);
  open('C'); put(','); put_u(id); put(','); put_u(slot); put(','); put_x(curve_hash(c));
  for (uint8_t i = 0; i < POINTS; i++) { put(','); put_i(c.p[i]); }
  close(1 << port, false);
}

// ---- 受ける ----
void Core::rx(uint8_t port, uint8_t b) {
  In& in = in_[port];
  if (b == '$') { in.on = true; in.n = 0; return; }
  if (!in.on) return;
  if (b == '\n' || b == '\r') { in.on = false; in.b[in.n] = 0; line(port, in.b, in.n); return; }
  if (b < 0x20 || b > 0x7E || in.n >= LINE_MAX - 1) { in.on = false; return; }
  in.b[in.n++] = b;
}
static int8_t hex(char c) { return c >= '0' && c <= '9' ? c - '0' : c >= 'A' && c <= 'F' ? c - 'A' + 10 : -1; }
static bool get_hex(const char*& s, uint16_t* v) {
  *v = 0;
  for (uint8_t i = 0; i < 4; i++) { int8_t h = hex(*s); if (h < 0) return false; *v = *v << 4 | h; s++; }
  return true;
}
static bool get_num(const char*& s, int32_t lo, int32_t hi, int32_t* v) {   // ",数字"
  if (*s++ != ',') return false;
  bool neg = *s == '-'; if (neg) s++;
  if (*s < '0' || *s > '9') return false;
  int32_t x = 0; uint8_t n = 0;
  while (*s >= '0' && *s <= '9') { if (++n > 6) return false; x = x * 10 + (*s++ - '0'); }
  if (neg) x = -x;
  *v = x;
  return x >= lo && x <= hi;
}
void Core::line(uint8_t port, char* s, uint8_t n) {
  if (n < 6 || s[n - 5] != '*') return;                 // 形が違うものには返事もしない
  uint16_t got; const char* h = s + n - 4;
  if (!get_hex(h, &got) || crc16((const uint8_t*)s, n - 5) != got) return;
  s[n - 5] = 0;
  const char t = s[0]; const char* q = s + 1; int32_t id, slot = 0, v;
  if (!get_num(q, 0, 65535, &id)) return;
  if (t == 'R' || t == 'W' || t == 'K' || t == 'S') {
    if (!get_num(q, 0, 255, &slot)) return err(port, id, E_FORMAT);
    if (slot >= SLOTS) return err(port, id, E_SLOT);
  }
  switch (t) {
    case 'I': if (*q) break; return send_info(port, id);
    case 'R': if (*q) break; return send_curve(port, id, slot);
    case 'X': if (*q) break; faults_ &= F_HV | F_LOWV | F_KILL | F_SCR; plat_clear_counters(); return ack(port, id, 0);
    case 'W': {                                          // 仮置き。まだ保存も使用もしない
      if (job_.kind) return err(port, id, E_BUSY);
      staged_ok_ = false;
      Curve c; uint8_t bad;
      for (uint8_t i = 0; i < POINTS; i++) { if (!get_num(q, -999, 9999, &v)) return err(port, id, E_FORMAT, i); c.p[i] = v; }
      if (*q) break;
      Err e = check_curve(c, &bad);
      if (e) return err(port, id, e, bad);
      staged_ = c; staged_slot_ = slot; staged_ok_ = true;
      return ack(port, id, curve_hash(c));
    }
    case 'K': {                                          // 仮置きと同じものだと確かめてから保存
      uint16_t hs;
      if (*q++ != ',' || !get_hex(q, &hs) || *q) break;
      if (job_.kind) return err(port, id, E_BUSY);
      if (!staged_ok_ || staged_slot_ != slot) return err(port, id, E_NOT_STAGED);
      if (!plat_stopped()) return err(port, id, E_RUNNING);
      if (hs != curve_hash(staged_)) return err(port, id, E_HASH);
      if (!plat_power_ok()) return err(port, id, E_LOWV);
      staged_ok_ = false;
      return start_job(1, port, id, slot);
    }
    case 'S':
      if (*q) break;
      if (job_.kind) return err(port, id, E_BUSY);
      if (!plat_stopped()) return err(port, id, E_RUNNING);
      if (!plat_power_ok()) return err(port, id, E_LOWV);
      return start_job(2, port, id, slot);
    case 'G':                                            // 机上モードだけ: 模擬の回転数
      if (!get_num(q, 0, RPM_VALID_MAX, &v) || *q) break;
      if (!plat_sim_rpm(v)) return err(port, id, E_UNKNOWN);
      return ack(port, id, 0);
    case 'N': {                                          // 机上モードだけ: ノイズの試験。数字が無ければ結果を返す
#ifdef NS1_ENGINE
      return err(port, id, E_UNKNOWN);
#else
      if (*q) {
        int32_t k, a, e, w;
        if (!get_num(q, 0, 15, &k) || !get_num(q, 0, 3590, &a) || !get_num(q, 1, 255, &e) || !get_num(q, 0, 5000, &w) || *q) break;
        if (!plat_noise(k, a, e, w)) return err(port, id, E_FORMAT);
        return ack(port, id, 0);
      }
      const BenchStat b = plat_noise_stat();
      open('N'); put(','); put_u(id); put(','); put_u(b.kind); put(','); put_u(b.revs); put(','); put_u(b.sparks); put(','); put_u(b.over); put(','); put_i(b.lo); put(','); put_i(b.hi);
      close(1 << port, false);
      return;
#endif
    }
    default: return err(port, id, E_UNKNOWN);
  }
  err(port, id, E_FORMAT);
}

bool Core::next_slot() {
  if (job_.kind || !plat_stopped() || !plat_power_ok()) return false;
  start_job(2, NO_PORT, 0, (active_ + 1) % SLOTS);
  return true;
}
void Core::poll(uint32_t ms) {
  step_job();
  if (apply_ && !job_.kind && plat_stopped()) { apply_ = false; Curve c; load(active_, &c); plat_use_curve(c); }
  if ((int32_t)(ms - next_chk_) >= 0) {
    next_chk_ = ms + 250;
    if (!plat_curve_intact()) { Curve c; default_curve(&c); faults_ |= F_RAM; plat_emergency_curve(c); }
  }
  if ((int32_t)(ms - next_t_) >= 0) {
    next_t_ = ms + TELEMETRY_MS;
    Live l; plat_live(&l);
    open('T'); put(','); put_u(ms); put(','); put_u(l.rpm); put(','); put_i(l.adv);
    put(','); put_u(active_); put(','); put_u(l.state); put(','); put_x(faults_);
    put(','); put_u(l.vbat_mv); put(','); put_u(l.vcap); put(','); put_u(l.miss); put(','); put_u(l.noise);
    close(3, true);                                      // 送り残しがある口には送らない。溜めない
  }
}
