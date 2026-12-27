param([string]$Obs = "$env:ProgramFiles\obs-studio", [switch]$UpgradeReference)
$ErrorActionPreference = 'Stop'
Set-Location -LiteralPath $PSScriptRoot
$bin = Join-Path $Obs 'bin\64bit'
foreach ($file in 'obs.dll','obs-frontend-api.dll') {
    if (!(Test-Path -LiteralPath "$bin\$file")) { throw "Missing $bin\$file" }
}
New-Item -ItemType Directory -Path build,dist -Force | Out-Null
$flags = '-std=c17','-DUNICODE','-D_UNICODE','-D_WIN32_WINNT=0x0a00',
         '-Wall','-Wextra','-Werror','-O2','-s','-static-libgcc','-Isrc',
         '-Wl,--no-insert-timestamp'
& windres.exe -c 65001 -i src/ui.rc -o build/ui.o
if ($LASTEXITCODE) { throw 'Failed to compile resources' }
$src = 'src/plugin.c','src/settings.c','src/dialog.c','src/target.c','src/trigger.c'
$dll = 'dist/back2time.dll'
if ($UpgradeReference) {
    # Reproduce the 1.0.0 comparison data without overwriting or shipping a v1 build.
    # MinGW otherwise derives the image base from the output path.
    $flags += '-DB2T_V1_REFERENCE','-Wl,--image-base,0x3b90c0000'
    $dll = 'build/obj/legacy/back2time.dll'
    New-Item -ItemType Directory -Path build/obj/legacy -Force | Out-Null
}
& gcc.exe @flags -shared -o $dll @src build/ui.o "$bin\obs.dll" "$bin\obs-frontend-api.dll" -ldwmapi -lshlwapi -luser32
if ($LASTEXITCODE) { throw 'Failed to link the OBS plugin' }
if ($UpgradeReference) { return }
& windres.exe -c 65001 -i installer/setup.rc -o build/setup.o
if ($LASTEXITCODE) { throw 'Failed to embed plugin in installer' }
$setup = 'dist\Back2Time-1.0.0-Setup-x64.exe'
& gcc.exe @flags -municode -mwindows -o $setup installer/setup.c build/setup.o -lcomctl32 -lshell32 -luser32
if ($LASTEXITCODE) { throw 'Failed to build the installer' }
Get-FileHash -LiteralPath 'dist\back2time.dll',$setup -Algorithm SHA256
