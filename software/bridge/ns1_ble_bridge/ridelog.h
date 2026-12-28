// 走行ログ。XIAOの中のフラッシュに、CDIのT行を詰めて残す。Arduinoに依存しないのでPCでも同じものを試験する。
// 形は ../LOG_FORMAT.md。電源がいつ切れても、書き終わった塊（約0.5秒ごと）までは必ず読める。
#pragma once
#include <stdint.h>
#include <stddef.h>

struct LogFlash {                       // 実機は区画、PCは模擬フラッシュ
  virtual uint32_t size() = 0;
  virtual bool read(uint32_t at, void* d, uint32_t n) = 0;
  virtual bool write(uint32_t at, const void* d, uint32_t n) = 0;
  virtual bool erase(uint32_t at) = 0;  // 4096バイト。普通は45ms前後、最悪400msくらい
};
struct Tel { uint16_t ms, rpm, fault, bat, miss, noise; int16_t adv; uint8_t slot, st; uint16_t cap; };
struct RideInfo { uint32_t ride, boot, firstSeq, lastSeq, lastUsed, startMs, endMs, epoch; bool cut; };
enum : uint8_t { AUX_SPEED = 1 /*0.1km/h*/, AUX_ODO = 2 /*0.1km*/, AUX_TRIP = 3 /*0.1km*/ };

uint16_t log_crc(const uint8_t* b, uint32_t n, uint16_t c = 0xFFFF);

class RideLog {
 public:
  static const uint32_t SEC = 4096, HEAD = 32, MAXSEC = 640;
  static const uint32_t FLUSH_MS = 500, TAIL_MS = 3000, SPLIT_MS = 60000;
  void begin(LogFlash* f);
  void tel(uint32_t now, const Tel& t);
  void aux(uint32_t now, uint8_t id, int32_t v);          // メーターから来る値（速度、オド）。走行中だけ残す
  void sync(uint32_t now, uint32_t epoch);                // スマホの時計に合わせる
  void service(uint32_t now, bool quiet, bool reading);   // quiet=CDIの行を受け終わった直後。reading=取り出し中は消さない
  uint32_t rides();
  bool ride(uint32_t k, RideInfo* o);                     // k=0が一番新しい
  int read(uint32_t seq, uint32_t off, uint8_t* d, uint32_t n);   // 返り値=読めた数、-1=もう消えた
  uint32_t used(uint32_t seq);                            // その区切りの使用バイト数。0=ない
  uint32_t sectors() const { return n_; }
  uint32_t sectorsUsed();
  uint32_t lost = 0;                                      // 書けなかった塊の数
  bool synced() const { return epoch0_ != 0; }
 private:
  LogFlash* f_ = nullptr; uint32_t n_ = 0;
  uint32_t seq_[MAXSEC], ride_[MAXSEC];                   // 0=空
  uint32_t head_ = 0, headSeq_ = 0, at_ = 0;              // 書いている場所。at_=0なら開いていない
  uint32_t ready_ = 0, boot_ = 1, rideNo_ = 0, rideStart_ = 0;
  uint32_t epoch0_ = 0;                                   // 起動した瞬間の時刻（秒）
  uint8_t buf_[256]; uint32_t len_ = 0, bufT_ = 0, flushAt_ = 0;
  uint32_t t_ = 0, lastRun_ = 0, lastNow_ = 0, slowAt_ = 0, eraseAt_ = 0; uint16_t lastMs_ = 0;
  bool active_ = false, have_ = false;
  struct Slow { uint8_t s; uint16_t fault, bat, miss, noise; } slow_{}, slowBuf_{};
  int32_t auxLast_[4] = {0}; uint32_t auxAt_[4] = {0};
  void put(const uint8_t* b, uint32_t n); void gap(uint32_t dt); void putSlow(const Slow&);
  bool chunk(const uint8_t* b, uint32_t n); bool open(); void flush(); bool blank(uint32_t s); bool prepare();
  int find(uint32_t seq); void startRide(uint32_t now);
};
