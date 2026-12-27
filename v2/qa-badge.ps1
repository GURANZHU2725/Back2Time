param([switch]$Film)
. "$PSScriptRoot\sdk.ps1"
New-Item -ItemType Directory -Path build\badge-qa -Force|Out-Null
Invoke-CheckedTool cl.exe @flags /Fobuild\obj\qa-badge.obj v2\qa-badge.cpp /link /OUT:build\badge-qa\qa-badge.exe build\obj\version.res @libs
$env:PATH="$obsBin;$env:PATH"
$env:QT_PLUGIN_PATH=$obsBin
Push-Location .\build\badge-qa
try {
    if($Film) {
        Invoke-CheckedTool .\qa-badge.exe --film
        & ffmpeg.exe -v error -y -framerate 60 -i 'frames\%04d.bmp' -an -c:v libx264 -pix_fmt yuv420p -crf 14 -movflags +faststart badge.mp4
        if($LASTEXITCODE){throw "badge video export failed"}
        & ffmpeg.exe -v error -y -framerate 60 -i 'frames\%04d.bmp' -filter_complex 'fps=25,split[a][b];[a]palettegen=stats_mode=full[p];[b][p]paletteuse=dither=bayer:bayer_scale=3:diff_mode=rectangle' -loop 0 badge.gif
        if($LASTEXITCODE){throw "badge GIF export failed"}
    }else{Invoke-CheckedTool .\qa-badge.exe}
}finally{Pop-Location}
