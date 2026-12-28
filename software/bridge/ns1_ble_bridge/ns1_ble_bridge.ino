// XIAO ESP32C3 で「CDI ⇔ スマホ(Bluetooth)・PC(USB) ⇔ メーター」をつなぎ、走行ログを残す。
// 中身は bridge_core（行の行き先）と ridelog（フラッシュへの記録）。このファイルは部品とのつなぎだけ。
// Arduino IDE: ボード「XIAO_ESP32C3」（esp32 by Espressif 3.3.x）、設定は最初のまま。付属アンテナを必ず付ける。
// 配線
//   CDI      TX(3.3Vに落とした側) → D7(GPIO20)、D6(GPIO21) → CDIのRX、5V、GND
//   メーター  D4(GPIO6) → メーターの受信、メーターの送信 → D5(GPIO7)、GND。つながっていなくても動く
// ESP32C3のUARTは2つ。1をCDI、0をメーターに使い、PCとはUSBで話す。UART0は電源を入れた直後だけD6に起動の文字を
// 出すが、検査が合わないのでCDIは捨てる。
// 注意: 2026-12-29の時点で、XIAO本物では動かしていない。
#include <BLEDevice.h>
#include <BLEServer.h>
#include <BLEUtils.h>
#include <esp_partition.h>
#include <freertos/stream_buffer.h>
#include "bridge_core.h"
#if !ARDUINO_USB_CDC_ON_BOOT
#error "ツール → USB CDC On Boot を Enabled にしてください（UART0をメーターに使うため）"
#endif

#define SVC "6E400001-B5A3-F393-E0A9-E50E24DCCA9E"
#define RXC "6E400002-B5A3-F393-E0A9-E50E24DCCA9E"   // スマホ → XIAO
#define TXC "6E400003-B5A3-F393-E0A9-E50E24DCCA9E"   // XIAO → スマホ

static HardwareSerial& Cdi = Serial1;
static HardwareSerial& Meter = Serial0;
static Bridge bridge;
static BLEServer* server;
static BLECharacteristic* tx;
static StreamBufferHandle_t phoneIn;                 // Bluetoothの処理は別の仕事として動くので、箱で受け取ってloop()で扱う
static volatile bool linked = false, changed = false, sentOk = true;
static char out[3072]; static uint32_t outN = 0;     // スマホへ送る待ち

struct Part : LogFlash {
  const esp_partition_t* p = nullptr;
  bool find() {                                      // 専用の区画。無ければ標準のSPIFFSの場所を使う
    p = esp_partition_find_first(ESP_PARTITION_TYPE_DATA, ESP_PARTITION_SUBTYPE_ANY, "ridelog");
    if (!p) p = esp_partition_find_first(ESP_PARTITION_TYPE_DATA, ESP_PARTITION_SUBTYPE_DATA_SPIFFS, nullptr);
    return p;
  }
  uint32_t size() override { return p ? p->size : 0; }
  bool read(uint32_t a, void* d, uint32_t n) override { return esp_partition_read(p, a, d, n) == ESP_OK; }
  bool write(uint32_t a, const void* d, uint32_t n) override { return esp_partition_write(p, a, d, n) == ESP_OK; }
  bool erase(uint32_t a) override { return esp_partition_erase_range(p, a, 4096) == ESP_OK; }
} flash;

struct Io : BridgeIo {
  void cdi(const char* b, uint32_t n) override { Cdi.write((const uint8_t*)b, n); }
  void meter(const char* b, uint32_t n) override { if (Meter.availableForWrite() >= (int)n) Meter.write((const uint8_t*)b, n); }
  uint32_t room(int port) override {
    if (port == 0) return linked ? sizeof out - outN : 0;
    return Serial.isConnected() ? Serial.availableForWrite() : 0;
  }
  void host(int port, const char* b, uint32_t n) override {
    if (port) { Serial.write((const uint8_t*)b, n); return; }
    if (n <= sizeof out - outN) { memcpy(out + outN, b, n); outN += n; }
  }
} io;

class Link : public BLEServerCallbacks {
  void onConnect(BLEServer*) override { linked = true; changed = true; }
  void onDisconnect(BLEServer* s) override { linked = false; changed = true; s->startAdvertising(); }
};
class FromPhone : public BLECharacteristicCallbacks {
  void onWrite(BLECharacteristic* c) override { String v = c->getValue(); if (v.length()) xStreamBufferSend(phoneIn, v.c_str(), v.length(), 0); }
};
class ToPhone : public BLECharacteristicCallbacks {  // 送信の箱が一杯なら、同じものを後で送り直す
  void onStatus(BLECharacteristic*, Status s, uint32_t) override { sentOk = s != Status::ERROR_GATT; }
};

void setup() {
  phoneIn = xStreamBufferCreate(1024, 1);
  Meter.setRxBufferSize(1024); Meter.setTxBufferSize(1024);
  Meter.begin(38400, SERIAL_8N1, D5, D4);            // UART0は最初D6とD7を使っているので、先にこちらを移す
  Cdi.setRxBufferSize(2048); Cdi.setTxBufferSize(1024);
  Cdi.begin(38400, SERIAL_8N1, D7, D6);
  Serial.setTxBufferSize(2048); Serial.setTxTimeoutMs(0);
  Serial.begin(115200);
  flash.find();
  bridge.begin(&flash, &io);
  BLEDevice::init("NS1-CDI");
  BLEDevice::setMTU(247);
  server = BLEDevice::createServer();
  server->setCallbacks(new Link());
  BLEService* v = server->createService(SVC);
  tx = v->createCharacteristic(TXC, BLECharacteristic::PROPERTY_NOTIFY);
  tx->setCallbacks(new ToPhone());
  BLECharacteristic* rx = v->createCharacteristic(RXC, BLECharacteristic::PROPERTY_WRITE | BLECharacteristic::PROPERTY_WRITE_NR);
  rx->setCallbacks(new FromPhone());
  v->start();
  BLEDevice::getAdvertising()->addServiceUUID(SVC);
  BLEDevice::getAdvertising()->setScanResponse(true);
  BLEDevice::startAdvertising();
}

static void toPhone(uint32_t now) {
  static uint32_t last = 0;
  if (!outN || now - last < 4) return;
  uint32_t m = server->getPeerMTU(server->getConnId()); m = m > 23 ? m - 3 : 20; if (m > 240) m = 240;
  const uint32_t n = outN < m ? outN : m;
  sentOk = true; tx->setValue((uint8_t*)out, n); tx->notify(); last = now;
  if (sentOk) { outN -= n; memmove(out, out + n, outN); } else last = now + 10;
}

void loop() {
  uint32_t now = millis();
  if (changed) { changed = false; xStreamBufferReset(phoneIn); bridge.hostGone(0); outN = 0; }
  char c;
  while (Cdi.available()) bridge.fromCdi((char)Cdi.read(), now);
  for (int i = 0; i < 400 && xStreamBufferReceive(phoneIn, &c, 1, 0) == 1; i++) bridge.fromHost(0, c, now);
  for (int i = 0; i < 400 && Serial.available(); i++) bridge.fromHost(1, (char)Serial.read(), now);
  for (int i = 0; i < 400 && Meter.available(); i++) bridge.fromMeter((char)Meter.read(), now);
  bridge.poll(now);
  if (linked) toPhone(now);
  delay(1);
}
