#requires -Version 7
param([string]$Obs = "$env:ProgramFiles\obs-studio")
$ErrorActionPreference = 'Stop'
Set-Location -LiteralPath "$PSScriptRoot\.."
$flags = '-std=c17','-DUNICODE','-D_UNICODE','-D_WIN32_WINNT=0x0a00',
         '-Wall','-Wextra','-Werror','-O2','-static-libgcc','-Isrc'
$folder = Join-Path $PWD ('build\unit-' + (Get-Date -Format 'yyyyMMdd-HHmmss'))
New-Item -ItemType Directory -Path $folder | Out-Null
& gcc.exe @flags -o "$folder\trigger-test.exe" src/trigger.c tests/trigger-test.c
if ($LASTEXITCODE) { throw 'trigger test build failed' }
& "$folder\trigger-test.exe"
if ($LASTEXITCODE) { throw 'trigger test failed' }
& gcc.exe @flags -municode -mwindows tests/fixture.c -o "$folder\b2t-fixture.exe"
if ($LASTEXITCODE) { throw 'fixture build failed' }
Copy-Item -LiteralPath 'dist\back2time.dll','dist\Back2Time-1.0.0-Setup-x64.exe' -Destination $folder
& gcc.exe @flags -shared -o "$folder\obs-frontend-api.dll" tests/test-frontend.c
if ($LASTEXITCODE) { throw 'menu shim build failed' }
$installed = Join-Path $env:ProgramData 'obs-studio\plugins\back2time\bin\64bit\back2time.dll'
$before = $null
if (Test-Path -LiteralPath $installed -PathType Leaf) {
    $before = (Get-FileHash -LiteralPath $installed).Hash
    if ($before -ne (Get-FileHash -LiteralPath "$folder\back2time.dll").Hash) {
        $flags += '-DB2T_EXPECT_CONFLICT'
    }
}
& gcc.exe @flags -o "$folder\dialog-test.exe" tests/dialog-test.c "$Obs\bin\64bit\obs.dll" "$folder\obs-frontend-api.dll" -lgdi32 -luser32
if ($LASTEXITCODE) { throw 'dialog test build failed' }
$oldPath = $env:PATH
Push-Location -LiteralPath $folder
try {
    $env:PATH = "$Obs\bin\64bit;$oldPath"
    & .\dialog-test.exe
    if ($LASTEXITCODE) { throw "dialog test failed with $LASTEXITCODE" }
    if ($before -and (Get-FileHash -LiteralPath $installed).Hash -ne $before) {
        throw 'The installed plugin changed during the test'
    }
    $settings = Get-Content -LiteralPath 'config\back2time\settings.json' -Raw | ConvertFrom-Json
    if ($settings.title -ne '新规则-中文' -or !$settings.enabled -or $settings.stop_seconds -ne 15) {
        throw 'settings did not persist'
    }
    Write-Host 'PASS  saved settings read back from disk'
    Add-Type -AssemblyName System.Drawing
    $img = [System.Drawing.Image]::FromFile("$folder\dialog.bmp")
    $img.Save("$folder\dialog.png", [System.Drawing.Imaging.ImageFormat]::Png)
    $img.Dispose()
    Write-Host "$folder\dialog.png"
} finally {
    $env:PATH = $oldPath
    Pop-Location
}
