#!/bin/sh
# 調整画面を1つのHTMLにまとめる。web/index.src.html + 模擬CDI(wasm) → web/ns1-cdi.html
set -e
cd "$(dirname "$0")/.."; o=${1:-/tmp/ns1cdi}; mkdir -p $o
mkdir -p $o/inc; echo '#pragma once
#include <stddef.h>
extern "C" { void* memcpy(void*, const void*, size_t); void* memmove(void*, const void*, size_t); void* memset(void*, int, size_t); int memcmp(const void*, const void*, size_t); size_t strlen(const char*); }' > $o/inc/string.h
clang++ --target=wasm32 -std=c++17 -Os -ffreestanding -fno-exceptions -fno-rtti -fno-threadsafe-statics -nostdlib -fvisibility=hidden \
  -Wl,--no-entry -Wl,--export-dynamic -Wl,--strip-all -Wl,-z,stack-size=16384 -I$o/inc ns1_cdi/core.cpp bridge/ns1_ble_bridge/ridelog.cpp bridge/ns1_ble_bridge/bridge_core.cpp web/sim_cdi.cpp -o $o/cdi.wasm
python3 - "$o/cdi.wasm" <<'P'
import base64,sys
w=base64.b64encode(open(sys.argv[1],'rb').read()).decode()
s=open('web/index.src.html',encoding='utf-8').read()
assert s.count('@@WASM@@')==1 and s.count('/*@@PHONE@@*/')==1
s=s.replace('/*@@PHONE@@*/',open('web/meter_phone.js',encoding='utf-8').read())
open('web/ns1-cdi.html','w',encoding='utf-8').write(s.replace('@@WASM@@',w))
print('wasm',len(w)*3//4,'bytes')
P
