$ErrorActionPreference='Stop'
Set-Location -LiteralPath $PSScriptRoot
New-Item -ItemType Directory -Path 'out' -Force | Out-Null
windres.exe --preprocessor=gcc --preprocessor-arg=-E --preprocessor-arg=-xc --preprocessor-arg=-DRC_INVOKED -i boost.rc -O coff -o out/boost.o
if($LASTEXITCODE){throw 'Erro nos recursos'}
$opts=@('-std=c++17','-O2','-Wall','-Wextra','-DUNICODE','-D_UNICODE','-municode','-mwindows','-static','-s','-Wl,--no-insert-timestamp,--dynamicbase,--nxcompat,--high-entropy-va')
$libs=@('-ladvapi32','-lpowrprof','-ldnsapi','-liphlpapi','-lgdiplus','-ldwmapi','-ltdh','-lwlanapi','-ld3d9','-lcomdlg32','-lole32','-lshell32','-luuid','-luser32','-lgdi32','-lwtsapi32','-lws2_32')
g++.exe @opts win.cpp out/boost.o -o out/AIC-Boost.exe @libs
if($LASTEXITCODE){throw 'Erro na compilação'}
Get-Item -LiteralPath '.\out\AIC-Boost.exe' | Select-Object Name,Length
