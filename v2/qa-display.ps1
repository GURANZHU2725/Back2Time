# Read local display capability and SDR white only. No source or screen pixels.
. "$PSScriptRoot\sdk.ps1"
Invoke-CheckedTool cl.exe @flags /Fobuild\obj\qa-display.obj v2\qa-display.cpp /link /OUT:build\obj\qa-display.exe @libs
$env:PATH="$obsBin;$env:PATH"
Invoke-CheckedTool .\build\obj\qa-display.exe
