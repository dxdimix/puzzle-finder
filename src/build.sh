#!/bin/sh
# 計算エンジンを WebAssembly に変換する（pip install ziglang が必要）
cd "$(dirname "$0")"
python3 -m ziglang cc -target wasm32-wasi -mexec-model=reactor -O3 -ffast-math -msimd128 -fvisibility=hidden match.c segment.c -lm \
 -Wl,--export=alloc,--export=release,--export=init,--export=piece_buf,--export=coarse,--export=refine,--export=window_,--export=segment -Wl,--initial-memory=67108864 -Wl,--max-memory=536870912 -s -o ../docs/engine.wasm
echo "self.ENGINE_B64='$(base64 -w0 ../docs/engine.wasm)';" > ../docs/engine.js
