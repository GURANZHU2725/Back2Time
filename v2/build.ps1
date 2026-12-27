. "$PSScriptRoot\sdk.ps1"
if (!(Test-Path -LiteralPath "$vc\bin\Hostx64\x64\cl.exe")) { throw 'Run Python 3.11+ on v2\prepare.py first.' }
$legacy = 'dist\back2time.dll'
$legacyHash = 'EE28AFA66427AA3E9DF42A87A555FF934884156FF05CABE8CAB49EBDE1B4ECF5'
if (!(Test-Path -LiteralPath $legacy -PathType Leaf) -or (Get-FileHash -LiteralPath $legacy).Hash -ne $legacyHash) {
    $legacy = 'build\obj\legacy\back2time.dll'
    & .\build.ps1 -UpgradeReference
    if ((Get-FileHash -LiteralPath $legacy).Hash -ne $legacyHash) {
        throw 'Cannot reproduce the 1.0.0 upgrade reference. Use MSYS2 UCRT64 GCC 15.2.0 or restore the original dist\back2time.dll.'
    }
}
@"
#define BT_VERSION_PARTS $($btVersion.Replace('.',',')),0
#define BT_VERSION_TEXT "$btVersion"
#define BT_VERSION_W L"$btVersion"
#define BT_SERIES_W L"$btSeries"
#define BT_INSTALLER_NAME "$btSetup"
"@|Set-Content -LiteralPath 'build\obj\b2t-version.h' -Encoding ascii
(Get-Content -LiteralPath 'installer\setup.manifest' -Raw).Replace('version="1.0.0.0"',"version=""$btVersion.0""")|Set-Content -LiteralPath 'build\obj\setup.manifest' -Encoding utf8NoBOM
foreach ($dll in 'obs','obs-frontend-api') {
    $api = Get-Content -LiteralPath 'src\obs_api.h','v2\obs.hpp' | ForEach-Object {
        if ($_ -match '^IMPORT .+?(\b\w+)\(') {$Matches[1]}
    } | Where-Object {($_ -like 'obs_frontend_*') -eq ($dll -eq 'obs-frontend-api')}
    @("LIBRARY $dll.dll","EXPORTS") + $api | Set-Content -LiteralPath "build\obj\$dll.def" -Encoding ascii
    Invoke-CheckedTool lib.exe /nologo /machine:x64 "/def:build\obj\$dll.def" "/out:build\obj\$dll.lib"
}
Invoke-CheckedTool cl.exe /nologo /c /TC /MD /utf-8 /O2 /W3 /DUNICODE /D_UNICODE /D_WIN32_WINNT=0x0a00 /Fobuild\obj\login.obj v2\login.c
Invoke-CheckedTool rc.exe /nologo /i build\obj /fo build\obj\version.res v2\version.rc
Invoke-CheckedTool cl.exe @flags /LD /Fobuild\obj\plugin.obj v2\plugin.cpp /link "/OUT:$btOut\back2time.dll" /IMPLIB:build\obj\back2time.lib /INCREMENTAL:NO /Brepro /OPT:REF /OPT:ICF build\obj\version.res build\obj\login.obj build\obj\obs.lib build\obj\obs-frontend-api.lib @libs
Invoke-CheckedTool python.exe v2/pack.py "$btOut\back2time.dll" $legacy
Invoke-CheckedTool windres.exe -Ibuild/obj -c 65001 -i v2/setup.rc -o build/obj/setup.o
Invoke-CheckedTool gcc.exe -Ibuild/obj -std=c17 -municode -mwindows -DUNICODE -D_UNICODE -D_WIN32_WINNT=0x0a00 -Wall -Wextra -Werror -O2 -s -static-libgcc '-Wl,--no-insert-timestamp' -o "$btOut\$btSetup" v2/setup.c v2/login.c build/obj/setup.o -lcabinet -lole32 -luuid -lcomctl32 -lshell32 -luser32 -lversion -lcrypt32
