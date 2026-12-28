#include "bridge_core.h"
#include <string.h>

static const uint32_t DATA = 126;       // 1行で送る元データ。文字にして168字、1行は200字以内
static char* num(char* p, uint32_t v) { char t[10]; int n = 0; do t[n++] = '0' + v % 10; while (v /= 10); while (n) *p++ = t[--n]; return p; }
static char* fld(char* p, uint32_t v) { *p++ = ','; return num(p, v); }
static bool take(const char*& s, uint32_t* v, int base = 10) {
  if (*s != ',') return false; s++; uint32_t r = 0; int n = 0;
  for (;; s++, n++) { int d = *s >= '0' && *s <= '9' ? *s - '0' : base == 16 && *s >= 'A' && *s <= 'F' ? *s - 'A' + 10 : -1; if (d < 0) break; if (n > 9) return false; r = r * base + d; }
  *v = r; return n && (*s == ',' || !*s);
}
static bool check(char* s, uint32_t n) {   // "$中身*CCCC" を確かめ、中身だけを残す
  while (n && (s[n - 1] == '\r' || s[n - 1] == '\n')) n--;
  if (n < 7 || s[0] != '$' || s[n - 5] != '*') return false;
  uint32_t v = 0; for (uint32_t i = n - 4; i < n; i++) { char c = s[i]; int d = c >= '0' && c <= '9' ? c - '0' : c >= 'A' && c <= 'F' ? c - 'A' + 10 : -1; if (d < 0) return false; v = v << 4 | d; }
  if (v != log_crc((const uint8_t*)s + 1, n - 6)) return false;
  memmove(s, s + 1, n - 6); s[n - 6] = 0; return true;
}
void Bridge::send(int port, char* s) {   // s[0]は'$'、終わりは0
  uint32_t n = strlen(s); uint16_t c = log_crc((uint8_t*)s + 1, n - 1); s[n++] = '*';
  for (int i = 12; i >= 0; i -= 4) s[n++] = "0123456789ABCDEF"[c >> i & 15]; s[n++] = '\n'; io_->host(port, s, n);
}
void Bridge::fromHost(int port, char c, uint32_t now) {
  uint32_t& n = inN_[port]; char* b = in_[port];
  if (c == '$' && n) { io_->cdi(b, n); n = 0; raw_[port] = false; }   // 途中で切れた行は中身を見ずに流す（CDIが捨てる）
  b[n++] = c;
  if (c == '\n') {
    if (!raw_[port] && n > 2 && b[0] == '$' && b[1] == 'L') { if (check(b, n)) command(port, b, now); }
    else if (!raw_[port] && n > 2 && b[0] == '$' && b[1] == 'M') io_->meter(b, n);
    else io_->cdi(b, n);
    n = 0; raw_[port] = false;
  } else if (n == sizeof in_[0]) { io_->cdi(b, n); n = 0; raw_[port] = true; }
}
void Bridge::fromCdi(char c, uint32_t now) {
  if (c == '$') cn_ = 0;
  if (cn_ < sizeof cl_ - 1) cl_[cn_++] = c; else { cn_ = 0; return; }
  if (c != '\n') return;
  for (int p = 0; p < PORTS; p++) if (io_->room(p) >= cn_) io_->host(p, cl_, cn_);
  if (cn_ > 3 && cl_[1] == 'T' && cl_[2] == ',') io_->meter(cl_, cn_);
  if (check(cl_, cn_) && cl_[0] == 'T') telemetry(cl_, now);
  cn_ = 0;
  if (reading_ && now - readAt_ > 5000) reading_ = false;
  log.service(now, true, reading_);      // 次の行が来るまでの間に、フラッシュを消す
}
static const char* skip(const char* s) { while (*s && *s != ',') s++; return s; }
void Bridge::fromMeter(char c, uint32_t now) {
  if (c == '$') mn_ = 0;
  if (mn_ < sizeof ml_ - 1) ml_[mn_++] = c; else { mn_ = 0; return; }
  if (c != '\n') return;
  if (mn_ > 2 && ml_[0] == '$' && ml_[1] == 'M') {
    for (int p = 0; p < PORTS; p++) if (io_->room(p) >= mn_) io_->host(p, ml_, mn_);
    if (check(ml_, mn_) && !memcmp(ml_, "MD,d,", 5)) {      // MD,d,速度x10,オド,…
      const char* s = ml_ + 4; int32_t v = -1; uint32_t u, o; if (s[1] != '-' && take(s, &u)) v = u; else s = skip(s + 1);
      if (take(s, &o)) meter(now, v, o);
    }
  }
  mn_ = 0;
}
void Bridge::telemetry(char* s, uint32_t now) {
  const char* p = s + 1; uint32_t v[10]; for (int i = 0; i < 10; i++) if (!take(p, v + i, i == 5 ? 16 : 10)) return;
  Tel t; t.ms = v[0]; t.rpm = v[1]; t.adv = v[2]; t.slot = v[3]; t.st = v[4]; t.fault = v[5]; t.bat = v[6]; t.cap = v[7]; t.miss = v[8]; t.noise = v[9]; log.tel(now, t);
}
void Bridge::command(int port, char* s, uint32_t now) {
  const char* p = s + 2; uint32_t id, a = 0, b = 0, c = 0; char o[200]; char* q = o; if (!take(p, &id)) return;
  *q++ = '$'; uint8_t e = 11;
  if (s[1] == 'I') { e = 1;
    if (take(p, &a)) { log.sync(now, a); *q++ = 'L'; q = fld(q, id); q = fld(q, 1); q = fld(q, log.rides()); q = fld(q, log.sectorsUsed()); q = fld(q, log.sectors()); q = fld(q, log.lost); e = 0; } }
  else if (s[1] == 'L') { e = 1; RideInfo r;
    if (take(p, &a)) { e = 12; if (log.ride(a, &r)) { *q++ = 'L'; q = fld(q, id); const uint32_t v[] = {r.ride, r.boot, r.firstSeq, r.lastSeq, r.lastUsed, r.startMs, r.endMs, r.epoch, r.cut}; for (uint32_t x : v) q = fld(q, x); e = 0; } } }
  else if (s[1] == 'R') { e = 1;
    if (take(p, &a) && take(p, &b) && take(p, &c) && c && c <= 40) { e = 12; if (log.used(a)) { job_.port = port; job_.id = id; job_.seq = a; job_.off = b; job_.left = c; reading_ = true; readAt_ = now; return; } } }
  if (e) { *q++ = 'E'; q = fld(q, id); q = fld(q, e); q = fld(q, 0); }
  *q = 0; send(port, o);
}
void Bridge::poll(uint32_t now) {
  log.service(now, false, reading_);
  while (job_.left && io_->room(job_.port) >= 900) {      // T行とCDIの返事のために余裕を残す
    uint8_t d[DATA]; int n = log.read(job_.seq, job_.off, d, DATA); char o[220]; char* q = o; *q++ = '$'; readAt_ = now;
    if (n < 0) { *q++ = 'E'; q = fld(q, job_.id); q = fld(q, 12); q = fld(q, 0); *q = 0; job_.left = 0; send(job_.port, o); return; }
    if (n > 0) {
      static const char* A = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
      *q++ = 'D'; q = fld(q, job_.id); q = fld(q, job_.off); *q++ = ',';
      for (int i = 0; i < n; i += 3) { uint32_t w = d[i] << 16 | (i + 1 < n ? d[i + 1] << 8 : 0) | (i + 2 < n ? d[i + 2] : 0); *q++ = A[w >> 18]; *q++ = A[w >> 12 & 63]; *q++ = i + 1 < n ? A[w >> 6 & 63] : '='; *q++ = i + 2 < n ? A[w & 63] : '='; }
      *q = 0; job_.off += n; job_.left--; send(job_.port, o);
    }
    if (n < (int)DATA || !job_.left) { q = o; *q++ = '$'; *q++ = 'L'; q = fld(q, job_.id); q = fld(q, job_.off); q = fld(q, log.used(job_.seq)); *q = 0; job_.left = 0; send(job_.port, o); }
  }
}
