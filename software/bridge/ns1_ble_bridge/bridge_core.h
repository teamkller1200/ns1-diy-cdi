// 橋渡しの中身。Arduinoに依存しないので、PCの試験と画面の模擬でも同じものを使う。
//   CDIの行      → スマホとPCへそのまま。$T はメーターとログにも
//   スマホ・PCの行 → $L はXIAOが答える（ログ）、$M はメーターへ、ほかは全部CDIへ
//   メーターの行  → $M だけスマホとPCへ。$MD の速度とオドはログにも
#pragma once
#include "ridelog.h"

struct BridgeIo {
  virtual void cdi(const char* b, uint32_t n) = 0;                 // CDIへ送る
  virtual uint32_t room(int port) = 0;                             // その相手へあと何バイト渡せるか（つながっていなければ0）
  virtual void host(int port, const char* b, uint32_t n) = 0;      // 0=スマホ(Bluetooth) 1=PC(USB)
  virtual void meter(const char* b, uint32_t n) = 0;               // メーターへ。空きがなければ捨てる（CDI側を待たせない）
};
class Bridge {
 public:
  static const int PORTS = 2;
  RideLog log;
  void begin(LogFlash* f, BridgeIo* io) { io_ = io; log.begin(f); }
  void fromHost(int port, char c, uint32_t now);
  void fromCdi(char c, uint32_t now);
  void fromMeter(char c, uint32_t now);
  void meter(uint32_t now, int32_t speed01, int32_t odo01) { log.aux(now, AUX_SPEED, speed01 < 0 ? -1 : speed01); if (odo01 >= 0) log.aux(now, AUX_ODO, odo01); }   // 速度-1=わからない
  void hostGone(int port) { inN_[port] = 0; raw_[port] = false; if (job_.port == port) job_.left = 0; }   // 切れた時、途中の行を次につなげない
  void poll(uint32_t now);
  bool busy() const { return job_.left; }
 private:
  BridgeIo* io_ = nullptr;
  char in_[PORTS][240]; uint32_t inN_[PORTS] = {0, 0}; bool raw_[PORTS] = {false, false};
  char cl_[240], ml_[320];   // メーターの行は、項目が増えても入るよう余裕を持たせる
   uint32_t cn_ = 0, mn_ = 0;
  struct { int port = 0; uint32_t id = 0, seq = 0, off = 0, left = 0; } job_; uint32_t readAt_ = 0; bool reading_ = false;
  void command(int port, char* s, uint32_t now); void send(int port, char* body); void telemetry(char* s, uint32_t now);
};
