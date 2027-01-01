param(
    [string]$Blood = 'blood.exe',
    [string]$MakeNSIS = 'makensis.exe',
    [string]$Runtime
)
$ErrorActionPreference = 'Stop'
if (!$Runtime) {
    $Runtime = Get-ChildItem "$env:ProgramFiles/Microsoft Visual Studio/*/*/VC/Redist/MSVC/*/x64/Microsoft.VC*.CRT/vcruntime140.dll" |
        Sort-Object LastWriteTime -Descending | Select-Object -First 1 -ExpandProperty FullName
}
if (!$Runtime) { throw 'Provide -Runtime with the x64 redistributable vcruntime140.dll from Visual Studio.' }
$env:BLOOD_CPU = 'x86-64'
Push-Location "$PSScriptRoot/native"
try {
    New-Item -ItemType Directory -Force ../dist/package | Out-Null
    & $Blood test
    if ($LASTEXITCODE) { throw 'Blood tests failed.' }
    & $Blood build --release --opt s --lto off -o '../dist/package/API Bench.exe'
    if ($LASTEXITCODE) { throw 'Blood build failed.' }
    & ./icon.ps1 -Executable (Resolve-Path '../dist/package/API Bench.exe').Path
    Copy-Item -LiteralPath $Runtime -Destination ../dist/package/vcruntime140.dll
    Copy-Item -LiteralPath assets/BricolageGrotesque.ttf -Destination ../dist/package/
    & $MakeNSIS /V2 setup.nsi
    if ($LASTEXITCODE) { throw 'NSIS build failed.' }
    Get-Item '../dist/API Bench Setup.exe' | Select-Object FullName, Length
} finally {
    Pop-Location
}
