. "$PSScriptRoot\sdk.ps1"
Invoke-CheckedTool cl.exe @flags /Fobuild\obj\qa-capture.obj v2\qa-capture.cpp /link /OUT:build\obj\qa-capture.exe build\obj\version.res @libs d3d11.lib runtimeobject.lib dxgi.lib
$env:PATH="$obsBin;$env:PATH"
$env:QT_PLUGIN_PATH=$obsBin
Invoke-CheckedTool .\build\obj\qa-capture.exe
