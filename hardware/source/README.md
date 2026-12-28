# 図と計算の元データ

| 場所 | 中身 |
|---|---|
| `draw.py` | 回路図を描く（`svg/` はその出力） |
| `netx.py` | 描いた回路図の線から、つながりを機械で取り出す |
| `wiring/` | 配線図。`final.txt` が部品の位置、`final.rt` が裏の線 |
| `sim/` | ngspiceでの計算。点火コイルの値は仮定、ICは簡略化したモデル |

## 作り直し方
Ubuntu 24.04で確認。リポジトリごと別の場所に写してから動かすと、元のファイルを上書きしない。

```sh
sudo apt install fonts-ipafont-gothic ngspice g++
python3 -m pip install schemdraw matplotlib weasyprint pillow numpy
python3 draw.py                                  # 回路図 → all.png
python3 wiring/netcmp.py                         # 回路図と配線図のつながりが同じか
(cd wiring && python3 sheet.py final.txt ../配線図.pdf)   # 配線図。約1分。リストの通りにつなぐと回路と同じになるかも調べる
(cd sim && python3 final2.py)                    # 昇圧の計算 → CSVと charge.png
(cd sim && python3 btn.py; python3 pu.py)        # 手動ボタンの時間関係、ピックアップ入力
```

`gen.py`、`place2.cpp`、`route2.cpp` は、部品の置き場所と線の道を探した時の道具です。決まった結果は `final.txt` と `final.rt` に入っています。
