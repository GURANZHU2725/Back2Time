# Regenerate the Windows icon from the vector source and export both palettes.
. "$PSScriptRoot\sdk.ps1"
Invoke-CheckedTool cl.exe @flags /Fobuild\obj\make-icon.obj v2\make-icon.cpp /link /OUT:build\obj\make-icon.exe Qt6Core.lib Qt6Gui.lib Qt6Svg.lib
$env:PATH="$obsBin;$env:PATH"
Invoke-CheckedTool .\build\obj\make-icon.exe v2/Back2Time.svg v2/Back2Time.ico docs/brand/Back2Time.png
Invoke-CheckedTool .\build\obj\make-icon.exe docs/brand/Back2Time-Mint.svg docs/brand/Back2Time-Mint.ico docs/brand/Back2Time-Mint.png
