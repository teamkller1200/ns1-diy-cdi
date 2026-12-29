# 図と計算の元データ

| 場所 | 中身 |
|---|---|
| `draw.py` | 回路図を描く（`svg/` はその出力） |
| `netx.py` | 描いた回路図の線から、つながりを機械で取り出す |
| `wiring/` | 配線図v2.0。`final2.txt` が部品の位置と裸線。被覆線の通り道は `lanes.py` が決まった順で作る |
| `sim/` | ngspiceでの計算。点火コイルの値は仮定、ICは簡略化したモデル |

## 作り直し方
Ubuntu 24.04で確認。リポジトリごと別の場所に写してから動かすと、元のファイルを上書きしない。

```sh
sudo apt install fonts-ipafont-gothic ngspice g++
python3 -m pip install schemdraw matplotlib weasyprint pillow numpy
python3 draw.py                                  # 回路図 → all.png
(cd wiring && python3 sheet.py)                  # 配線図 → sheet.pdf と sheet.html。リストの通りにつなぐと回路と同じになるかも調べる
python3 wiring/netcmp.py                         # 印刷する線のリストだけから作ったつながりを、回路図と比べる（sheet.py の後）
(cd wiring && python3 間隔.py)                   # 高圧とほかの穴の間隔を測り直す（sheet.py の後）
(cd sim && python3 final2.py)                    # 昇圧の計算 → CSVと charge.png
(cd sim && python3 btn.py; python3 pu.py)        # 手動ボタンの時間関係、ピックアップ入力
```

`prob.py` と `pr8.cpp` は、部品の置き場所と裸線の道を探した時の道具です。決まった結果は `final2.txt` に入っています。
