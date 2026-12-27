# A separate, never-distributed plugin build with a private desktop foreground fixture.
#requires -Version 7.4
. "$PSScriptRoot\sdk.ps1"
. .\tests\portable.ps1
$root=Join-Path $PWD 'build\game-qa'
$bin="$root\bin\64bit"
$plugins="$root\obs-plugins\64bit"
$cfg="$root\config\obs-studio"
if(!(Test-Path "$bin\qa-portable-only")){New-PortableTestObs -Source "$env:ProgramFiles\obs-studio" -Root $root}
New-Item -ItemType File -Path "$bin\qa-notice-only" -Force | Out-Null
Invoke-CheckedTool cl.exe @flags /LD /Fobuild\obj\qa-game-plugin.obj v2\qa-game-plugin.cpp /link "/OUT:$plugins\back2time.dll" /IMPLIB:build\obj\qa-game-plugin.lib /INCREMENTAL:NO build\obj\version.res build\obj\login.obj build\obj\obs.lib build\obj\obs-frontend-api.lib @libs
Invoke-CheckedTool gcc.exe -O2 -Wall -Werror -o "$bin\bk-game.exe" v2/qa-game-runner.c -luser32
$prefdir="$cfg\plugin_config\back2time"
New-Item -ItemType Directory -Path $prefdir -Force|Out-Null
foreach($label in 'clip','full'){
    $shot="$bin\receipt-live-$label.png"
    if(Test-Path -LiteralPath $shot){Remove-Item -LiteralPath $shot}
}
$started=Get-Date
foreach($case in 0,1,2,3){
    $rule=@{name='测试游戏';exe='bk-game.exe';title='BK2T game fixture';category='游戏';kbps=6000;fps=30;organize=$true;mode=($case%3);replay_seconds=15;replay_shortcut=4}
    @{version=2;enabled=$true;rules=@($rule)}|ConvertTo-Json -Depth 5|Set-Content -LiteralPath "$prefdir\settings.json" -Encoding utf8NoBOM
    @{mode=1;gameBadge=($case -ne 3);saveBadge=($case -ne 3);sounds=$false}|ConvertTo-Json|Set-Content -LiteralPath "$prefdir\appearance.json" -Encoding utf8NoBOM
    $image="$bin\badge-real.png"
    if(Test-Path -LiteralPath $image){Remove-Item -LiteralPath $image}
    $app=Start-Process -FilePath "$bin\bk-game.exe" -WorkingDirectory $bin -Environment @{OBS_PLUGINS_PATH='';OBS_PLUGINS_DATA_PATH=''} -WindowStyle Hidden -PassThru
    if(!$app.WaitForExit(35000)){throw "Private desktop timeout"}
    $log=Get-ChildItem -LiteralPath "$cfg\logs"|Sort-Object LastWriteTime|Select-Object -Last 1
    if(!$log){throw "No OBS log. Host returned $($app.ExitCode)"}
    Select-String -LiteralPath $log.FullName -Pattern 'Badge-QA|Replay ready|Plugin recording started|memory leaks'|ForEach-Object {$_.Line}
    if($app.ExitCode -or !(Select-String -LiteralPath $log.FullName -SimpleMatch '[Badge-QA] PASS')){throw "Failed private desktop test $case, exit=$($app.ExitCode)"}
    if($case -ne 3){Copy-Item -LiteralPath $image -Destination "$root\$case.png"}
    elseif(Test-Path -LiteralPath $image){throw "Disabled alert shown"}
}
$files=@(Get-ChildItem -LiteralPath "$root\recordings" -Recurse -File -Filter '*.mkv'|Where-Object {$_.CreationTime -gt $started})
if($files.Count -ne 5){throw "expected three recordings and two clips"}
foreach($label in 'clip','full'){
    if(!(Test-Path -LiteralPath "$bin\receipt-live-$label.png")){throw "missing saved $label screenshot"}
}
$files |ForEach-Object {
    & ffmpeg.exe -v error -xerror -i $_.FullName -map 0 -f null -
    if($LASTEXITCODE){throw 'recording decode failed'}
}
