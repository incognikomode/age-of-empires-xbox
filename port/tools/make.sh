# compile the given sources, link, convert, build the PC version
bash port/tools/try.sh "$@"; for f in "$@"; do b=$(basename $f); grep -H 'error:' build/o/${b%.*}.log; done | cut -c1-220
bash port/tools/gen.sh && pwsh -NoProfile -File build.ps1 -Only pc 2>&1 | tail -15 | cut -c1-250
