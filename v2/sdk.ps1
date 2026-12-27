# Local build dependencies only. No system registration or changes to PATH outside this process.
$ErrorActionPreference='Stop'
$homeDir = (Resolve-Path "$PSScriptRoot\..").Path
Set-Location -LiteralPath $homeDir
$sdk = "$homeDir\build\sdk"
$vc = "$sdk\vc"
$win = "$sdk\c\Include\10.0.26100.0"
$qt = "$sdk\qt"
$obsBin = "$env:ProgramFiles\obs-studio\bin\64bit"
$env:PATH = "$vc\bin\Hostx64\x64;$sdk\c\bin\10.0.26100.0\x64;$env:PATH"
$env:INCLUDE = "$vc\include;$win\ucrt;$win\shared;$win\um;$win\winrt;$qt\include;$qt\include\QtCore;$qt\include\QtWidgets;$qt\include\QtGui;$qt\include\QtSvg"
$env:LIB = "$vc\lib\x64;$sdk\c\um\x64;$sdk\c\ucrt\x64;$qt\lib"
$flags='/nologo','/MD','/EHsc','/utf-8','/W3','/O2','/std:c++20','/permissive-','/Zc:__cplusplus','/Zc:preprocessor','/DNDEBUG','/DUNICODE','/D_UNICODE','/DWIN32_LEAN_AND_MEAN','/DNOMINMAX','/D_WIN32_WINNT=0x0A00','/DQT_NO_DEBUG','/DQT_NO_KEYWORDS','/Iv2'
$libs='Qt6Core.lib','Qt6Gui.lib','Qt6Widgets.lib','Qt6Svg.lib','user32.lib','gdi32.lib','crypt32.lib','winhttp.lib','dwmapi.lib','shell32.lib','ole32.lib','advapi32.lib','comctl32.lib','xaudio2.lib','uuid.lib'
function Invoke-CheckedTool([string]$ToolExecutable) {
   & $ToolExecutable @args
   if ($LASTEXITCODE) {throw "$ToolExecutable returned $LASTEXITCODE"}
}
. "$PSScriptRoot\release.ps1"
New-Item -ItemType Directory -Path build\obj,$btOut -Force | Out-Null
