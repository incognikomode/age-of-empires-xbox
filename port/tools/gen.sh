bash port/tools/link.sh && rm -f build/gen/* && deps/wabt/bin/wasm2c.exe build/aoe.wasm -n aoe --num-outputs 24 -o build/gen/aoe.c && echo generated
