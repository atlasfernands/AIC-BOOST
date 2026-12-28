param([switch]$Local)
$ErrorActionPreference='Stop'
Set-Location -LiteralPath $PSScriptRoot
New-Item -ItemType Directory -Force -Path 'out' | Out-Null
$libs=@('-ladvapi32','-lpowrprof','-ldnsapi','-liphlpapi','-lgdiplus','-ldwmapi','-ltdh','-lwlanapi','-ld3d9','-lcomdlg32','-lole32','-lshell32','-luuid','-luser32','-lgdi32','-lwtsapi32','-lws2_32')
foreach($app in @('test','test_fastmap','test_auto','teste_rapido')){
    g++.exe -std=c++17 -static -DUNICODE -D_UNICODE -O0 -s "$app.cpp" -o "out/$app.exe" @libs
    if($LASTEXITCODE) {throw "Falha ao compilar $app"}
    if ($app -eq 'teste_rapido' -and $Local) {& ".\out\$app.exe" --local}
    else {& ".\out\$app.exe"}
    if($LASTEXITCODE) {throw "Falha no teste $app"}
}
