#!/bin/bash
# Builds everything after setup.sh: the PC test version build/pc/aoe.exe and the Xbox package build/Aoe.msix
set -e; cd "$(dirname "$0")"; mkdir -p build/o build/gen
bash port/tools/try.sh $(ls src/*.cpp src/*.c | grep -v 'src/Dsutil.c') port/guest/*.cpp build/asm/draw.c build/asm/inf.c
if grep -l 'error:' build/o/*.log; then echo "these files did not compile"; exit 1; fi
bash port/tools/gen.sh; mkdir -p build/pc; cp build/music.sf2 build/pc/; pwsh -NoProfile -File build.ps1 "$@"
