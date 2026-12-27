# assembles the sprite engine and the decompressor with Microsoft's assembler, then converts them to C (build/asm)
set -e; mkdir -p build/asm
VS=$("$(cygpath "$PROGRAMFILES (x86)")/Microsoft Visual Studio/Installer/vswhere.exe" -all -products '*' -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath | head -1 | tr -d '\r')
printf '@call "%s\\VC\\Auxiliary\\Build\\vcvarsamd64_x86.bat" >nul 2>nul\r\n@for %%%%f in (Asm_draw Inf32) do @ml /nologo /c /Cp /Fobuild\\asm\\%%%%f.obj src\\%%%%f.asm\r\n' "$VS" > build/asm/m.bat
MSYS_NO_PATHCONV=1 cmd.exe /c 'build\asm\m.bat'
python port/tools/asm2c.py build/asm/Asm_draw.obj build/asm/draw.c draw; python port/tools/asm2c.py build/asm/Inf32.obj build/asm/inf.c inf 250
