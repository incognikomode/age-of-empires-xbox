#!/bin/bash
# Fetches everything this port builds on and prepares it. Run once in Git Bash: bash setup.sh
# Needs git, Python 3 and the Visual Studio C++ build tools. Downloads about 700 MB, uses about 3 GB.
set -e; cd "$(dirname "$0")"; mkdir -p deps/dl build/asm build/o build/gen
UP=https://github.com/dcostap/aoe1-decomp.git; REV=6d6d8b14023aa74e6ac30a6c88229d5b818fb805
get() { # name, url, sha256
  [ -f "deps/dl/$1" ] && echo "$3  deps/dl/$1" | sha256sum -c --status && return
  echo "downloading $1"; curl -fL --retry 3 -o "deps/dl/$1" "$2"; echo "$3  deps/dl/$1" | sha256sum -c --quiet || { echo "$1 is not the expected file"; exit 1; }; }
get wabt.tgz https://github.com/WebAssembly/wabt/releases/download/1.0.42/wabt-1.0.42-windows-x64.tar.gz 62f1eb2b51aa57cf0f0b8ba333bf2c72a049930aa9c5de01dcad271c4fe48c88
get wasi.tgz https://github.com/WebAssembly/wasi-sdk/releases/download/wasi-sdk-35/wasi-sdk-35.0-x86_64-windows.tar.gz 1b7b1a913800d15a033e70ec0d2ea5809023e683e08d0d57fd88c752545935ab
TSF=https://raw.githubusercontent.com/schellingb/TinySoundFont/a3621a19c6504885cd9583e6e26c35bc954fc8ec
get tsf.h $TSF/tsf.h 70d55963c98f60ebb81518eaa1f25d46888d5180eb5f5289fd6b74ffc177d197
get tml.h $TSF/tml.h 93257db259e0efb2ea2037d7157841bec8cb4a2d7986286e43c8090705326546
[ -d deps/wabt ] || { mkdir deps/wabt; tar xzf deps/dl/wabt.tgz -C deps/wabt --strip-components=1; }
cp "$(python -c "import sys,os,glob;print(glob.glob(os.path.join(sys.base_prefix,'DLLs','libcrypto-3*.dll'))[0].replace(os.sep,'/'))")" deps/wabt/bin/libcrypto-3-x64.dll || true   # the package lacks this library; Python has it
deps/wabt/bin/wasm2c.exe --version > /dev/null || { echo "wasm2c does not start: it needs libcrypto-3-x64.dll (OpenSSL 3) in deps/wabt/bin"; exit 1; }
[ -d deps/wasi ] || { mkdir deps/wasi; tar xzf deps/dl/wasi.tgz -C deps/wasi --strip-components=1; }
mkdir -p third_party/tsf; cp deps/dl/tsf.h deps/dl/tml.h third_party/tsf/
# GeneralUser GS by S. Christian Collins: the instruments for the game's MIDI music, from its own repository
if [ ! -f build/music.sf2 ]; then
  git init -q deps/sf2; git -C deps/sf2 fetch -q --depth 1 --filter=blob:none https://github.com/mrbumpy409/GeneralUser-GS 684543d5e5efaef08d02be50dcda8d552478fa60
  git -C deps/sf2 show FETCH_HEAD:GeneralUser-GS.sf2 > build/music.sf2
fi
echo "9575028c7a1f589f5770fccc8cff2734566af40cd26ed836944e9a5152688cfe  build/music.sf2" | sha256sum -c --quiet
# the decompiled game source, at the version this port was made for
[ -d deps/decomp ] || git clone -q "$UP" deps/decomp; git -C deps/decomp -c core.autocrlf=false checkout -q $REV
rm -rf src include third_party/directplay; git -C deps/decomp -c core.autocrlf=false archive $REV src include third_party/directplay | tar xf -
python -m pip install -q capstone==5.0.7
python port/tools/sdk.py          # edited local copies of a few Windows SDK headers
python port/tools/fixsrc.py       # declarations a modern compiler refuses
git apply --unidiff-zero --whitespace=nowarn patches/port.patch
python port/tools/layout.py       # keeps every class laid out as the original compiler did
bash port/tools/asm.sh            # turns the assembly routines into C
echo "ready: now run  bash build.sh"
