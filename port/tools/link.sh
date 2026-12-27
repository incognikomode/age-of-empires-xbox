T=deps/wasi; ls build/o/*.o > build/objs.txt
$T/bin/clang++.exe --target=wasm32-wasip1 -mexec-model=reactor -Wl,--error-limit=0,--export=game_main,--stack-first,-z,stack-size=4194304,--initial-memory=402653184,--max-memory=402653184 @build/objs.txt -o build/aoe.wasm > build/link.txt 2>&1
grep -oE '(undefined|duplicate) symbol: .*' build/link.txt | sort | uniq -c | sort -rn | cut -c1-140 | head -40; grep -E 'warning: function signature|error' build/link.txt | grep -v 'undefined symbol\|duplicate' | cut -c1-160 | sort -u | head -20; ls -la build/aoe.wasm
