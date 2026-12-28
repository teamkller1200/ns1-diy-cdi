#!/bin/sh
# 橋渡しプログラムの文法と型を、Espressif公式のコア3.3.4の本物のヘッダーで確かめ、つないで大きさを出す。
# 使い方: check_esp32.sh 展開した場所（core/ esp32-arduino-libs/ riscv32-esp-elf/ がある所） 出力先
set -e
E=$1; o=$2; here=$(cd "$(dirname "$0")/.." && pwd); mkdir -p $o; C=$(ls -d $E/core/*/); L=$E/esp32-arduino-libs/esp32c3; T=$E/riscv32-esp-elf
S="-nostdinc -isystem $T/riscv32-esp-elf/include/c++/14.2.0 -isystem $T/riscv32-esp-elf/include/c++/14.2.0/riscv32-esp-elf -isystem $T/lib/gcc/riscv32-esp-elf/14.2.0/include -isystem $T/riscv32-esp-elf/include"
F="-march=rv32imc_zicsr_zifencei -mabi=ilp32 $S -DF_CPU=160000000L -DARDUINO=10819 -DARDUINO_XIAO_ESP32C3 -DARDUINO_ARCH_ESP32 -DARDUINO_BOARD=\\\"XIAO_ESP32C3\\\" -DARDUINO_VARIANT=\\\"XIAO_ESP32C3\\\" -DARDUINO_USB_MODE=1 -DARDUINO_USB_CDC_ON_BOOT=1 -DESP32=ESP32 -DCORE_DEBUG_LEVEL=0 -DARDUINO_RUNNING_CORE=0 -DARDUINO_EVENT_RUNNING_CORE=0 -DARDUINO_CORE_BUILD -iprefix $L/include/ $(cat $L/flags/includes) -I$L/qio_qspi/include -I$C/cores/esp32 -I$C/variants/XIAO_ESP32C3"
for l in BLE; do F="$F -I$C/libraries/$l/src"; done
D=$(cat $L/flags/defines); echo "$F" > $o/flags; echo "$D" >> $o/flags
printf '#include <Arduino.h>\n#include "%s"\n' $here/bridge/ns1_ble_bridge/ns1_ble_bridge.ino > $o/sketch.cpp
for f in $o/sketch.cpp $here/bridge/ns1_ble_bridge/bridge_core.cpp $here/bridge/ns1_ble_bridge/ridelog.cpp; do
  riscv64-unknown-elf-g++ @$o/flags $(cat $L/flags/cpp_flags | tr ' ' '\n' | grep -E "^-std|^-fno-(rtti|exceptions)|^-Os|^-f(function|data)" ) -Os -ffunction-sections -fdata-sections -Wall -Wextra -Wno-unused-parameter -Wno-missing-field-initializers -I$here/bridge/ns1_ble_bridge -c $f -o $o/$(basename $f).o &
done; wait
size $o/*.o 2>/dev/null || riscv64-unknown-elf-size $o/*.cpp.o
[ "$3" = link ] || exit 0
mkdir -p $o/core
G="$(cat $L/flags/cpp_flags | tr ' ' '\n' | grep -E "^-std|^-fno-(rtti|exceptions)|^-fexceptions" | tr '\n' ' ')"
ls $C/cores/esp32/*.c $C/cores/esp32/libb64/*.c $C/cores/esp32/*.cpp $C/cores/esp32/*.S $C/libraries/BLE/src/*.cpp $C/variants/XIAO_ESP32C3/*.c* 2>/dev/null | while read f; do n=$(basename $f).o; case $f in *.cpp) echo "riscv64-unknown-elf-g++ @$o/flags $G -Os -ffunction-sections -fdata-sections -w -c $f -o $o/core/$n";; *) echo "riscv64-unknown-elf-gcc @$o/flags -Os -ffunction-sections -fdata-sections -w -c $f -o $o/core/$n";; esac; done > $o/jobs
xargs -P 6 -d '\n' -I{} sh -c '{} || echo "FAIL {}" | cut -c1-20' < $o/jobs > $o/core.log 2>&1 || true
grep -c error $o/core.log || true
V=rv32imc_zicsr_zifencei/ilp32
riscv64-unknown-elf-gcc -march=rv32imc_zicsr_zifencei -mabi=ilp32 -nostdlib -nostartfiles -Wl,-m,elf32lriscv -L$L/lib -L$L/ld -L$L/qio_qspi -L$T/riscv32-esp-elf/lib/$V -L$T/lib/gcc/riscv32-esp-elf/14.2.0/$V $(tr ' ' '\n' < $L/flags/ld_scripts | tr '\n' ' ') $(tr ' ' '\n' < $L/flags/ld_flags | grep -vE "^-march|^-nostart|^--specs|^-mabi" | tr '\n' ' ') -Wl,--start-group $o/*.cpp.o $o/core/*.o $(cat $L/flags/ld_libs) -lgcc -lstdc++ -lc -lm -Wl,--end-group -o $o/fw.elf 2>&1 > $o/link.log; grep -E "undefined|error" $o/link.log | head -20 || true
riscv64-unknown-elf-size -A $o/fw.elf | awk '/flash\.(text|rodata|appdesc)|iram0\.text|dram0\.data|eh_frame|init_array/{f+=$2} /dram0\.(data|bss)|iram0\.text|noinit/{r+=$2} END{printf "フラッシュ 約%d / 1,835,008  静的なRAM 約%d / 327,680\n",f,r}'
