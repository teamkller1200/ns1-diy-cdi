#!/bin/sh
# simavr 1.6にはTIFRの1ビットを消すと全部消える不具合がある（本物のマイコンは書いたビットだけ消える）。
# タイマーが受け持つ足にPORTの値を出してしまう違いもある。# test/simavr-1.6-ns1.patch を当てて作った libsimavr.a を SIMAVR_LIB で渡すこと。
# 次の版（next/ns1_cdi）は SRC=next/ns1_cdi NEXT=1 をつけて呼ぶ
# 実車モードでコンパイルして、simavrの模擬エンジンで試す（Ubuntu: apt install simavr libsimavr-dev libelf-dev）
here=$(cd "$(dirname "$0")/.." && pwd); o=${1:-/tmp/ns1cdi}; mkdir -p $o
sh $here/tools/build_avr.sh $o/engine -DNS1_ENGINE -DNS1_SIM_ONLY -DNS1_VALUES_CONFIRMED=1 2>&1 | grep -v "^In file" || exit 1
for m in bench hang; do mkdir -p $o/$m; [ -d $o/$m/core ] || cp -r $o/engine/core $o/$m/core; done
sh $here/tools/build_avr.sh $o/bench > $o/bench/build.log 2>&1 || exit 1
sh $here/tools/build_avr.sh $o/hang -DNS1_ENGINE -DNS1_SIM_ONLY -DNS1_VALUES_CONFIRMED=1 -DNS1_TEST_HANG > $o/hang/build.log 2>&1 || exit 1
echo "机上モード: $(tail -1 $o/bench/build.log)"
gcc -O2 -w -I/usr/include/simavr $here/test/sim_engine.c -o $o/sim_engine ${SIMAVR_LIB:--lsimavr} -lelf -lm || exit 1
T="steady traffic ride ridetraffic noise noisestart missing lost notrail power save reset scr hang bench jump glitch${NEXT:+ early faultlamp touch touchrun}"
for t in $T; do e=$o/engine; [ -d $o/$t ] && e=$o/$t; case $t in jump|touch) e=$o/bench;; esac; export LINEINFO=$(avr-nm $e/ns1_cdi.elf | awk '/_usbLineInfo/{print $1}' | head -1); end=$(avr-nm $e/ns1_cdi.elf | awk '$3=="_end"{print substr($1,5)}')
  timeout 100 $o/sim_engine $e/ns1_cdi.elf $t $end > $o/$t.log 2>&1 & done; wait
for t in $T; do echo "== $t"; cat $o/$t.log; done
n=$(grep -L ": OK$" $(for t in $T; do echo $o/$t.log; done)); [ -z "$n" ] && echo "全部OK" || { echo "$n"; exit 1; }
