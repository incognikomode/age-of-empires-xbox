# usage: try.sh files... ; compiles to build/o with the wasm compiler
T=deps/wasi; KIT="C:/Program Files (x86)/Windows Kits/10/Include/10.0.26100.0"
FL=(--target=wasm32-wasip1 -O1 -w -fms-extensions -fms-compatibility -fms-compatibility-version=11 -fno-exceptions -fno-rtti -fshort-wchar -fsigned-char -fno-strict-aliasing -fwrapv -mms-bitfields -ferror-limit=0 -Wno-error=implicit-function-declaration -Wno-error=incompatible-pointer-types -Wno-error=int-conversion -fdelayed-template-parsing
 -D_OLEAUTO_H_ -include port/inc/prelude.h -Iport/inc -Ibuild/sdk -Iinclude -Isrc -Ithird_party/directplay/include -idirafter "$KIT/um" -idirafter "$KIT/shared")
one() { b=$(basename $1); $T/bin/clang++.exe "${FL[@]}" $([ "${1##*.}" = c ] && echo "-x c -std=gnu99" || echo "-std=gnu++98") -c $1 -o build/o/${b%.*}.o > build/o/${b%.*}.log 2>&1; }
export -f one; for f in "$@"; do one $f & while [ $(jobs -r | wc -l) -ge 10 ]; do wait -n; done; done; wait
