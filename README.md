# NS-1用 自作CDI（ns1-diy-cdi）

> **English:** An experimental DIY 12 V DC-CDI ignition for the Honda NS-1 (50 cc two-stroke), built around a Pro Micro (ATmega32U4), with an ESP32-C3 Bluetooth bridge, a phone page and a ride log. **It has never produced a spark or run on a motorcycle yet.** The circuit stores about 250 V and can seriously injure or kill. Documentation is in Japanese.

## ⚠️ 最初に読んでください

- **感電の危険:** コンデンサに**最大約250V**がたまります。電源を切った後も残ります。触ると強く感電し、命に関わることがあります。
- **実車では未確認です。** 火花もまだ飛ばしていません。回路は計算と図面だけで、この通りに組んだ基板はまだありません。
- **プログラムは、まだ実車に使わないでください。** 0.2系は火花テスト用で、実車用の「候補」です。確認したのは、Pro Micro単体を内蔵の模擬信号で動かした試験までです。
- **古い0.1は、火花テストにも実車にも使わないでください。** PC上の模擬で、ノイズ1発で最大66度早い点火が出ました。エンジンを壊したり、けがをしたりするおそれがあります。比べるための控えとして残しています。
- 中に入っている点火カーブは**見本**で、NS-1の値ではありません。
- **公道での使用や車検・保安基準への適合は保証しません。** 使った結果のけが、故障、事故に作者は責任を負いません。

作者個人の実験の記録です。Honda（本田技研工業）とは関係ありません。

## どんな物か

![基板の表の配置図](images/board-top.png)

- 12Vを約250Vまで上げてコンデンサにため、サイリスタで点火コイルへ一気に流すDC-CDI
- 点火時期はPro Microが計算。カーブを3本（A/B/C）持ち、500回転ごとに0.1度単位で変えられる
- XIAO ESP32C3がBluetoothの橋渡し。スマホの画面で、今のカーブの確認、A/B/Cの切り替え、変更の書き込みができる（エンジン停止中だけ）
- 走行ログ（回転数、点火時期、電圧、異常）をXIAOに残し、CSVで取り出せる
- 自作メーターをつなぐと、スマホの画面からトリップA、トリップB、給油までの距離を戻せる（どれも2回押し、停止中だけ）。Aと給油までの距離は連動していて、どちらを戻しても両方戻る。最高回転と0-100の記録も見られる
- [自作メーター（ns1-diy-meter）](https://github.com/teamkller1200/ns1-diy-meter)へ回転数や異常を送るつなぎ口がある

## 今どこまで確認したか

| | 状態 |
|---|---|
| 回路と配線図v2.0 | 計算と、回路図と配線図の機械照合だけ。**この通りに組んだ実物はまだない** |
| プログラム0.2.2（最新） | PC上の模擬エンジンで合格。実物のPro Micro単体でも、USBだけの試験に全項目合格（内蔵の模擬信号で、点火時期は計算値とタイマーで確認。12Vも火花もまだ）。火花テストはこの版で |
| プログラム0.2（前の版） | 実物のPro Micro単体で、USBだけの試験に合格。点火の判断は0.2.2と同じで、異常の記録とPCからの書き込みに不具合がある |
| プログラム0.1（控え） | 使わない |
| 橋渡し（XIAO ESP32C3） | PC上の試験とコンパイルの確認だけ。**実物は未確認** |
| スマホの画面 | PC上で、模擬CDIと模擬のBluetoothにつないで確認。iPhoneの大きさで1画面に収まるか、トリップA/Bと給油の連動、異常の詳細や接続が切れた時の画面の行き来、メーターのボタンもPC上で確認。**iPhoneの実物と、本物のBluetoothではまだ試していない** |
| 火花、12V、実車の波形、車体の配線 | **すべて未確認** |

**配線図はv2.0になりました（2026-12-29）。** 前のv1.5とは、部品の場所も線の番号も全部違います。回路と部品は同じです。v1.5の図や穴の番号とは混ぜないでください。確認は計算と機械照合だけで、実物ではまだ組んでいません。

**0.2を書き込んだ後は、PCから自動で書き込み直せません。** 次に書き込む時は、RSTとGNDを2回続けて短絡し、8秒以内に書き込みます。0.2.2で直しました（[やり方](software/next/実物での試し方.md)）。

くわしい数字は [software/README.md](software/README.md) と [software/next/README.md](software/next/README.md) にあります。

## まず見る所

| やりたいこと | 読む物 |
|---|---|
| 部品をそろえて組む | [部品リストと作り方](hardware/部品リストと作り方.md)（高圧の扱いを先に） |
| どこに何をつなぐか | [CDI配線図.pdf](hardware/CDI配線図.pdf)（v2.0、20ページ、段階ごと） |
| 回路 | [CDI回路図.png](hardware/CDI回路図.png)、[部品の余裕チェック](hardware/部品の余裕チェック.md) |
| ピンと時間の決まり | [回路とプログラムの約束事](hardware/回路とプログラムの約束事.md) |
| プログラムを書き込む、試す | [software/README.md](software/README.md) |
| 通信の形、ログの形 | [PROTOCOL.md](software/PROTOCOL.md)、[LOG_FORMAT.md](software/LOG_FORMAT.md) |
| スマホの画面を試す | [software/web/ns1-cdi.html](software/web/ns1-cdi.html) をダウンロードしてブラウザで開き、見本のCDIを選ぶ（本物がなくても動く） |

## フォルダー

- `hardware/` 回路図、配線図、部品リスト、作り方。`source/` は図と計算の元データ
- `software/next/` 点火プログラム 0.2系（火花テスト用、実車用の候補）と、書き込み用の `.hex`
- `software/ns1_cdi/` 控えの 0.1（`software/build/` も）。スマホの画面の模擬CDIと一部の試験もこれを使う
- `software/bridge/` XIAO ESP32C3の橋渡しと走行ログ
- `software/web/` スマホの画面（ログ以外はスクロールなしの1画面）
- `software/tools/` `software/test/` PC用の道具、ビルド、試験

## ビルドと試験

Ubuntu 24.04で確認しています。

```sh
sudo apt install gcc-avr avr-libc arduino-core-avr g++ clang lld
cd software
sh tools/build_avr.sh /tmp/ns1/0.1                              # 0.1（控え）
SRC=$PWD/next/ns1_cdi sh tools/build_avr.sh /tmp/ns1/0.2.2        # 0.2.2の机上モード
sh tools/build_web.sh                                            # スマホの画面
g++ -std=c++17 -I ns1_cdi test/test_core.cpp ns1_cdi/core.cpp -o /tmp/ns1/core && /tmp/ns1/core
```

できた `ns1_cdi.hex` は、載せてある0.1と0.2.2の `.hex` と1バイトも違わないはずです。0.2は `software/next/` の `0.2.1から0.2.2への差分.diff`、`0.2から0.2.1への差分.diff` の順に逆に当てると作れます（gcc-avr 7.3.0、Arduino AVR core 1.8.6）。

模擬エンジンの試験には、[simavr 1.6](https://github.com/buserror/simavr) に `software/test/simavr-1.6-ns1.patch` を当てて作った `libsimavr.a` と、`libsimavr-dev`、`libelf-dev` が要ります。

```sh
SIMAVR_LIB=/場所/libsimavr.a sh tools/test_avr.sh /tmp/ns1/sim1
SIMAVR_LIB=/場所/libsimavr.a NEXT=1 SRC=$PWD/next/ns1_cdi sh tools/test_avr.sh /tmp/ns1/sim2
```

図と計算の作り直しは [hardware/source/README.md](hardware/source/README.md) を見てください。

## ライセンス

- プログラム（`software/`、`hardware/source/` のスクリプト）: [MIT](LICENSE)
- 回路、図、文書、画像: [CC BY 4.0](LICENSES/CC-BY-4.0.txt)
- 例外と他の人の著作物: [THIRD_PARTY.md](THIRD_PARTY.md)

設計、計算、プログラムの多くはAI（Claude）を使って作りました。間違いがある前提で、自分で確かめてから使ってください。
