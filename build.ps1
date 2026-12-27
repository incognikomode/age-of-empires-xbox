# Builds the PC test version (build\pc\aoe.exe) and the Xbox package (build\Aoe.msix) from the converted game (build\gen, made by port/tools). -Only pc or uwp builds one.
param([ValidateSet('pc','uwp','both')]$Only = 'both')
$ErrorActionPreference = 'Stop'; Set-Location $PSScriptRoot; $rt = "$PSScriptRoot\deps\wabt"; $kit = "${env:ProgramFiles(x86)}\Windows Kits\10\bin\10.0.26100.0\x64"
$vs = & "${env:ProgramFiles(x86)}\Microsoft Visual Studio\Installer\vswhere.exe" -all -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath | Select-Object -First 1; $vc = "$vs\VC\Auxiliary\Build\vcvars64.bat"
foreach ($s in 'vs','ps') { & "$kit\fxc.exe" /nologo /O3 /T "${s}_4_0" /E $s /Vn "s_$s" /Fh "build\screen_$s.h" port\host\screen.hlsl | Out-Null; if ($LASTEXITCODE) { throw 'shader failed' } }
function Build-One($name, $defs, $dbg, $link, $exe) {
    $obj = "build\obj_$name"; New-Item -ItemType Directory -Force $obj, (Split-Path $exe) | Out-Null; $hdr = @(Get-Item build\gen\aoe.h, build\gen\aoe-impl.h | ForEach-Object { (Get-FileHash $_).Hash }) -join ''; $changed = "$(Get-Content "$obj\hdr.txt" -ErrorAction Ignore)" -ne $hdr
    $c = @(Get-ChildItem build\gen\*.c | ForEach-Object FullName) + "$rt\share\wabt\wasm2c\wasm-rt-impl.c", "$rt\share\wabt\wasm2c\wasm-rt-mem-impl.c", "$rt\share\wabt\wasm2c\wasm-rt-exceptions-impl.c"
    $todo = @($c | Where-Object { $o = "$obj\$([IO.Path]::GetFileNameWithoutExtension($_))"; $h = (Get-FileHash $_).Hash; $changed -or -not (Test-Path "$o.obj") -or "$(Get-Content "$o.txt" -ErrorAction Ignore)" -ne $h })
    $base = "/nologo /c /MT /DNDEBUG /DNOMINMAX /D_CRT_SECURE_NO_WARNINGS /DWASM_RT_USE_MMAP=0 /DWASM_RT_MAX_CALL_STACK_DEPTH=6000 /DWASM_RT_TRAP_HANDLER=aoe_trap $defs $dbg /I$rt\include /I$rt\share\wabt\wasm2c /Ibuild /Ibuild\gen"; $cmds = @("@call `"$vc`" >nul 2>nul")
    if ($todo) { Set-Content "$obj\c.rsp" (($todo | ForEach-Object { "`"$_`"" }) -join "`n"); $cmds += "@cl $base /MP12 /O2 /std:c11 /experimental:c11atomics /W0 /Fo$obj\ @$obj\c.rsp || exit /b 1" }
    $cmds += "@cl $base /O2 /EHsc /std:c++20 /W1 /wd4005 /Fo$obj\ port\host\host.cpp || exit /b 1", "@link /nologo /OUT:$exe $obj\*.obj d3d11.lib dxgi.lib dwrite.lib xaudio2.lib $link || exit /b 1"; Set-Content "$obj\build.bat" ($cmds -join "`r`n")
    cmd /c "$obj\build.bat" 2>&1 | Where-Object { $_ -notmatch '^[\w-]+\.(cpp|c)$|Generating Code|Compiling\.\.\.' }; if ($LASTEXITCODE) { throw "$name build failed" }
    $todo | ForEach-Object { Set-Content "$obj\$([IO.Path]::GetFileNameWithoutExtension($_)).txt" (Get-FileHash $_).Hash }; Set-Content "$obj\hdr.txt" $hdr; "$name built ($($todo.Count) game files): $exe $([math]::Round((Get-Item $exe).Length / 1MB, 1)) MB" }
if ($Only -ne 'uwp') { Build-One pc '' '/Zi /Fdbuild\obj_pc\aoe.pdb /FS' 'user32.lib gdi32.lib ole32.lib dbghelp.lib /DEBUG /OPT:REF /SUBSYSTEM:CONSOLE' 'build\pc\aoe.exe' }
if ($Only -ne 'pc') { . .\port\tools\package.ps1 }
