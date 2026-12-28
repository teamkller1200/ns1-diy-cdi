#!/bin/sh
# Arduinoのコアを使って Pro Micro 用にコンパイルする（Ubuntu: apt install gcc-avr avr-libc arduino-core-avr）
# 使い方: build_avr.sh 出力先 [追加の-D...]
set -e
here=$(cd "$(dirname "$0")/.." && pwd); src=${SRC:-$here/ns1_cdi}; out=$1; shift; mkdir -p "$out/core"
A=/usr/share/arduino/hardware/arduino/avr
F="-mmcu=atmega32u4 -DF_CPU=16000000L -DARDUINO=10819 -DARDUINO_AVR_MICRO -DARDUINO_ARCH_AVR -DUSB_VID=0x2341 -DUSB_PID=0x8037 -DUSB_MANUFACTURER=\"Unknown\" -DUSB_PRODUCT=\"NS1-CDI\" -I$A/cores/arduino -I$A/variants/micro -Os -ffunction-sections -fdata-sections -flto -fno-fat-lto-objects -g"
X="-std=gnu++11 -fpermissive -fno-exceptions -fno-threadsafe-statics -Wno-error=narrowing"
if [ ! -f "$out/core/done" ]; then
  for f in $A/cores/arduino/*.c; do avr-gcc $F -std=gnu11 -w -c $f -o $out/core/$(basename $f).o & done
  for f in $A/cores/arduino/*.S; do avr-gcc $F -x assembler-with-cpp -c $f -o $out/core/$(basename $f).o & done
  for f in $A/cores/arduino/*.cpp; do avr-g++ $F $X -w -c $f -o $out/core/$(basename $f).o & done
  wait; rm -f $out/core/core.a; avr-gcc-ar rcs $out/core/core.a $out/core/*.o; touch $out/core/done
fi
printf '#include <Arduino.h>\n#include "%s"\n' "$src/ns1_cdi.ino" > $out/sketch.cpp
for f in $out/sketch.cpp $src/core.cpp $src/ignition.cpp; do
  avr-g++ $F $X -Wall -Wextra -I$src "$@" -c $f -o $out/$(basename $f).o
done
avr-gcc -mmcu=atmega32u4 -Os -flto -fuse-linker-plugin -Wl,--gc-sections -o $out/ns1_cdi.elf $out/sketch.cpp.o $out/core.cpp.o $out/ignition.cpp.o $out/core/core.a -lm
avr-objcopy -O ihex -R .eeprom $out/ns1_cdi.elf $out/ns1_cdi.hex
avr-size -A $out/ns1_cdi.elf | awk '/\.text|\.data/{f+=$2} /\.data|\.bss|\.noinit/{r+=$2} END{printf "flash %d/28672  ram(static) %d/2560\n",f,r}'
