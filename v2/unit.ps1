. "$PSScriptRoot\sdk.ps1"
Invoke-CheckedTool cl.exe @flags /Fobuild\obj\qa-unit.obj v2\qa-unit.cpp /link /OUT:build\obj\qa-unit.exe build\obj\login.obj build\obj\version.res @libs
Invoke-CheckedTool cl.exe @flags /Fobuild\obj\qa-window.obj v2\qa-window.cpp /link /OUT:build\obj\qa-window.exe @libs
$env:PATH="$obsBin;$env:PATH"
$env:QT_PLUGIN_PATH=$obsBin
Push-Location .\build\obj
try {
    Invoke-CheckedTool .\qa-unit.exe
    Invoke-CheckedTool .\qa-window.exe
}finally{Pop-Location}
