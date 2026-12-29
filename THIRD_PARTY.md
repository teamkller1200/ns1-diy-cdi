# 他の人の著作物と、ライセンスの例外

| 物 | 元 | ライセンス |
|---|---|---|
| `software/test/simavr-1.6-ns1.patch` | [simavr](https://github.com/buserror/simavr) 1.6（© Michel Pollet ほか）への変更。元のコードを含む | [GPL-3.0以降](LICENSES/GPL-3.0.txt)。MITではない |
| `software/build/*.hex`、`software/next/*.hex` に含まれるArduinoのコア | [ArduinoCore-avr](https://github.com/arduino/ArduinoCore-avr)（© Arduino LLC ほか） | [LGPL-2.1以降](LICENSES/LGPL-2.1.txt) |
| 同じ `.hex` に含まれるUSBの処理 | ArduinoCore-avr の USBCore、CDC（© 2010-2011 Peter Barrett） | 下の文面 |
| `software/web/index.src.html`、`ns1-cdi.html` に埋め込んだ数字と英字のフォント「NS1 Num」 | [Carlito](https://github.com/googlefonts/carlito) Bold（© 2010-2013 tyPoland Lukasz Dziedzic、Reserved Font Name "Carlito"）から一部の字だけを抜き出したもの | [SIL OFL 1.1](LICENSES/OFL-1.1.txt)。MITではない |
| 同じ `.hex` に含まれるCの標準ライブラリ | avr-libc | [BSD-3-Clause](LICENSES/avr-libc-BSD-3-Clause.txt) |

`.hex` は、このリポジトリのソースとArduinoCore-avr 1.8.6から `software/tools/build_avr.sh` で作り直せます（0.2は `software/next/` の2つの差分を、新しい方から逆に当ててから）。コアを変えて組み直すこともできます。

`software/test/sim_engine.c` 自体はMITですが、simavr（GPL-3.0以降）とつないで作った実行ファイルを配る時はGPL-3.0以降の条件になります。

図とPDFの文字にはIPAフォント（IPAゴシック、IPA Pゴシック）を使っています。フォントのファイルそのものは入れていません。

商品名と会社名は、それぞれの持ち主の商標です。

## USBCore / CDC

```
Copyright (c) 2010, Peter Barrett
Sleep/Wakeup support added by Michael Dreher
Copyright (c) 2011, Peter Barrett

Permission to use, copy, modify, and/or distribute this software for
any purpose with or without fee is hereby granted, provided that the
above copyright notice and this permission notice appear in all copies.

THE SOFTWARE IS PROVIDED "AS IS" AND THE AUTHOR DISCLAIMS ALL
WARRANTIES WITH REGARD TO THIS SOFTWARE INCLUDING ALL IMPLIED
WARRANTIES OF MERCHANTABILITY AND FITNESS. IN NO EVENT SHALL THE AUTHOR
BE LIABLE FOR ANY SPECIAL, DIRECT, INDIRECT, OR CONSEQUENTIAL DAMAGES
OR ANY DAMAGES WHATSOEVER RESULTING FROM LOSS OF USE, DATA OR PROFITS,
WHETHER IN AN ACTION OF CONTRACT, NEGLIGENCE OR OTHER TORTIOUS ACTION,
ARISING OUT OF OR IN CONNECTION WITH THE USE OR PERFORMANCE OF THIS
SOFTWARE.
```
