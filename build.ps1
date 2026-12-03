param([ValidateSet('all','tip','profile','test','probe')][string]$Target="all")
$ErrorActionPreference='Stop'
$root=$PSScriptRoot
$tools=Join-Path (Split-Path $root) ai-pinyin-build-tools
$cache=Join-Path $tools cache
New-Item -ItemType Directory -Force $cache | Out-Null
$env:ZIG_GLOBAL_CACHE_DIR=Join-Path $cache global
$env:ZIG_LOCAL_CACHE_DIR=Join-Path $cache local
$env:TMP=$cache
$env:TEMP=$cache
$zig=Join-Path $tools ziglang/zig.exe
$flags=@('c++','-target','x86_64-windows-gnu','-std=c++20','-O1','-g0',('-I'+(Join-Path $tools nlohmann_json/include)))
$libs=@('-lgdi32','-luser32','-ladvapi32','-luuid','-lole32','-loleaut32','-lwinhttp')
Push-Location $root
try {
 if($Target -in 'all','tip'){& $zig @flags -shared src/tip.def src/tip.cpp src/input_guids.cpp @libs -o dist/AiPinyin.dll; if($LASTEXITCODE){throw "DLL build failed ($LASTEXITCODE)"}}
 if($Target -in 'all','profile'){& $zig @flags src/profile.cpp @libs -o dist/Profile.exe; if($LASTEXITCODE){throw "Profile build failed ($LASTEXITCODE)"}}
 if($Target -eq 'probe'){& $zig @flags tests/richedit.cpp src/input_guids.cpp @libs -o dist/richedit-test.exe; if($LASTEXITCODE){throw 'Probe build failed'}; & ./dist/richedit-test.exe; if($LASTEXITCODE){throw "RichEdit test failed ($LASTEXITCODE)"}}
 if($Target -in 'all','test'){& $zig @flags tests/check.cpp @libs -o tests/check.exe; if($LASTEXITCODE){throw 'Test build failed'}; & ./tests/check.exe; if($LASTEXITCODE){throw 'Tests failed'}}
} finally { Pop-Location }
