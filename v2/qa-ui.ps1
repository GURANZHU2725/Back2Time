#requires -Version 7.4
param([switch]$Prefs,[switch]$Reopen,[switch]$Hybrid,[switch]$Movie,[switch]$Empty,[switch]$Rebuild,[switch]$Live,[switch]$Timed,[switch]$History,[switch]$Reduced,[switch]$HistoryFilm,[ValidateSet("profile","tracks","live","none")][string]$Estimate="none")
if($HistoryFilm){$History=$true}
. "$PSScriptRoot\sdk.ps1"
. .\tests\portable.ps1
$root=Join-Path $PWD 'build\visual-qa'
$bin="$root\bin\64bit"
$plugins="$root\obs-plugins\64bit"
$cfg="$root\config\obs-studio"
if(!(Test-Path "$bin\qa-portable-only")){New-PortableTestObs -Source "$env:ProgramFiles\obs-studio" -Root $root}
$user="$cfg\user.ini"
(Get-Content -LiteralPath $user -Raw).Replace('SysTrayWhenStarted=true','SysTrayWhenStarted=false') |Set-Content -LiteralPath $user -NoNewline -Encoding utf8NoBOM
if($Rebuild -or !(Test-Path "$plugins\qa-ui.dll")){
    Invoke-CheckedTool cl.exe @flags /LD /Fobuild\obj\qa-ui.obj v2\qa-ui.cpp /link "/OUT:$plugins\qa-ui.dll" /IMPLIB:build\obj\qa-ui.lib /INCREMENTAL:NO build\obj\obs.lib build\obj\obs-frontend-api.lib @libs
}
if($Movie){
    Invoke-CheckedTool cl.exe @flags /DBT_PREVIEW_TRACE /LD /Fobuild\obj\preview.obj v2\plugin.cpp /link "/OUT:$plugins\back2time.dll" /IMPLIB:build\obj\preview.lib /INCREMENTAL:NO build\obj\version.res build\obj\login.obj build\obj\obs.lib build\obj\obs-frontend-api.lib @libs
    if(Test-Path -LiteralPath "$bin\fx.tsv"){Remove-Item -LiteralPath "$bin\fx.tsv"}
}else{Copy-Item -LiteralPath "$btOut\back2time.dll" -Destination $plugins}
$rules=@(
    @{name='Minecraft';exe='javaw.exe';title='Minecraft';fps=60;kbps=20000;organize=$true},
    @{name='腾讯会议';exe='wemeetapp.exe';fps=30;kbps=6000},
    @{name='在线课程';exe='msedge.exe';title='课程';fps=30;kbps=4800},
    @{name='Blender';exe='blender.exe';fps=60;kbps=18000},
    @{name='哔哩哔哩';exe='bilibili.exe';enabled=$false})
if($Empty -or $Movie){$rules=@()}
$estimateMarker="$bin\qa-estimate"
$fixtureActive=($Empty -or $Live -or $Estimate -eq 'live')
$ini="$cfg\basic\profiles\B2TQA\basic.ini"
$originalProfile=[IO.File]::ReadAllBytes($ini)
if($Hybrid){
    New-Item -ItemType File -Path "$bin\qa-hybrid" -Force |Out-Null
    (Get-Content -LiteralPath $ini -Raw).Replace('RecFormat2=mkv','RecFormat2=hybrid_mp4')|Set-Content -LiteralPath $ini -Encoding utf8NoBOM
}elseif(Test-Path -LiteralPath "$bin\qa-hybrid"){Remove-Item -LiteralPath "$bin\qa-hybrid"}
if($Estimate -ne 'none'){
    $Estimate|Set-Content -LiteralPath $estimateMarker -Encoding ascii
    $iniText=Get-Content -LiteralPath $ini -Raw
    if($Estimate -eq 'profile'){
        $rules[0].kbps=0
        $iniText=$iniText.Replace('RecQuality=Small','RecQuality=Stream')
        $iniText=($iniText -replace '(?m)^[VA]Bitrate=.*$','').Replace('[SimpleOutput]',('[SimpleOutput]','VBitrate=8000','ABitrate=160' -join [Environment]::NewLine))
        $iniText|Set-Content -LiteralPath $ini -Encoding utf8NoBOM
    }elseif($Estimate -eq 'tracks'){
        $iniText.Replace('Mode=Simple','Mode=Advanced')|Set-Content -LiteralPath $ini -Encoding utf8NoBOM
        @("[AdvOut]","RecType=Standard","Encoder=obs_x264","RecEncoder=obs_x264","RecFilePath=$root\recordings","RecFormat2=mkv","RecTracks=5","RecAudioEncoder=ffmpeg_aac","AudioEncoder=ffmpeg_aac","Track1Bitrate=160","Track3Bitrate=128")|Add-Content -LiteralPath $ini
    }else{
        $rules=@(@{name='在线课程';exe='b2t-fixture.exe';title='课程';fps=0;kbps=0;organize=$true;mode=0})
    }
}elseif(Test-Path -LiteralPath $estimateMarker){Remove-Item -LiteralPath $estimateMarker}
if($Prefs){
    New-Item -ItemType File -Path "$bin\qa-prefs" -Force|Out-Null
    $scene="$cfg\basic\scenes\B2TQA.json"
    $originalScene=[IO.File]::ReadAllBytes($scene)
    if(!(Test-Path -LiteralPath '.\build\obj\hdr-chart.mp4')){Invoke-CheckedTool python.exe v2\qa-hdr.py generate}
    $show=Get-Content -LiteralPath $scene -Raw|ConvertFrom-Json
    $source=$show.sources|Where-Object name -eq 'Slate'|Select-Object -First 1
    $source.id='ffmpeg_source';$source.versioned_id='ffmpeg_source'
    $source.settings=@{is_local_file=$true;local_file=(Resolve-Path '.\build\obj\hdr-chart.mp4').ProviderPath.Replace('\','/');looping=$true;hw_decode=$false;restart_on_activate=$false}
    $show|ConvertTo-Json -Depth 32|Set-Content -LiteralPath $scene -Encoding utf8NoBOM
    (Get-Content -LiteralPath $ini -Raw).Replace('CX=320','CX=2560').Replace('CY=180','CY=1440').Replace('FPSInt=10','FPSInt=60') |Set-Content -LiteralPath $ini -Encoding utf8NoBOM
}elseif(Test-Path -LiteralPath "$bin\qa-prefs"){Remove-Item -LiteralPath "$bin\qa-prefs"}
if($Timed){New-Item -ItemType File -Path "$bin\qa-timed" -Force |Out-Null}
elseif(Test-Path -LiteralPath "$bin\qa-timed"){Remove-Item -LiteralPath "$bin\qa-timed"}
if($Movie){New-Item -ItemType File -Path "$bin\qa-movie" -Force |Out-Null}
elseif(Test-Path -LiteralPath "$bin\qa-movie"){Remove-Item -LiteralPath "$bin\qa-movie"}
$appearance="$cfg\plugin_config\back2time\appearance.json"
@{mode=1;day=420;night=1140;reduceMotion=[bool]$Reduced;sounds=[bool]$Movie;volume=20;saveBadge=(!$fixtureActive)}|ConvertTo-Json |Set-Content -LiteralPath $appearance -Encoding utf8NoBOM
if($History){
    @($btHistory.version) -join ','|Set-Content -LiteralPath "$bin\qa-history" -Encoding ascii
}elseif(Test-Path -LiteralPath "$bin\qa-history"){Remove-Item -LiteralPath "$bin\qa-history"}
foreach($marker in 'qa-history-film','qa-reduced'){
    if(($marker -eq 'qa-history-film' -and $HistoryFilm) -or ($marker -eq 'qa-reduced' -and $Reduced)){
        New-Item -ItemType File -Path "$bin\$marker" -Force|Out-Null
    }elseif(Test-Path -LiteralPath "$bin\$marker"){Remove-Item -LiteralPath "$bin\$marker"}
}
if($Live){
    $rules=@(@{name='在线课程';exe='b2t-fixture.exe';title='课程';fps=30;kbps=6000;organize=$true;mode=1;replay_seconds=15;replay_shortcut=4})
    New-Item -ItemType File -Path "$bin\qa-live" -Force|Out-Null
}elseif(Test-Path -LiteralPath "$bin\qa-live"){Remove-Item -LiteralPath "$bin\qa-live"}
$settings="$cfg\plugin_config\back2time\settings.json"
$common=if($Empty -or $Live -or $Estimate -eq 'live'){''}else{'D:/Recordings'}
if($Reopen){
    if(!(Test-Path -LiteralPath $settings)){throw 'run regular UI checks before -Reopen'}
    New-Item -ItemType File -Path "$bin\qa-reopen" -Force |Out-Null
}else{
    if(Test-Path -LiteralPath "$bin\qa-reopen"){Remove-Item -LiteralPath "$bin\qa-reopen"}
    @{version=3;shared_folder=$common;enabled=($Live -or $Estimate -eq 'live');rules=$rules} | ConvertTo-Json -Depth 5 | Set-Content -LiteralPath $settings -Encoding utf8NoBOM
}
if($History){$settingsHash=(Get-FileHash -LiteralPath $settings).Hash}
$case='configured'
if($Empty){$case='empty'}
if($fixtureActive){$fixture=Start-Process -FilePath "$root\b2t-fixture.exe" -WindowStyle Hidden -PassThru -ArgumentList 'Back2Time-课程测试'}
try {
    $params = '--portable','--multi','--disable-updater','--minimize-to-tray','--disable-shutdown-check','--disable-missing-files-check'
    $app=Start-Process -FilePath "$bin\obs64.exe" -WorkingDirectory $bin -ArgumentList $params -Environment @{OBS_PLUGINS_PATH='';OBS_PLUGINS_DATA_PATH=''} -WindowStyle Hidden -PassThru
    if(!$app.WaitForExit($(if($Timed){85000}else{32000}))){
        if($app.Path -eq "$bin\obs64.exe"){Stop-Process -InputObject $app}
        throw 'GUI smoke test timed out'
    }
    $log=Get-ChildItem -LiteralPath "$cfg\logs"|Sort-Object LastWriteTime|Select-Object -Last 1
    Select-String -LiteralPath $log.FullName -Pattern 'UI-QA|Back2Time|memory leaks|QLayout:|QPainter:|stylesheet'|ForEach-Object {$_.Line}|Select-Object -First 88
    if(Select-String -LiteralPath $log.FullName -Pattern 'QBackingStore::|QPainter::|QWidget::repaint'){throw 'Qt paint regression'}
    if($app.ExitCode -or !(Select-String -LiteralPath $log.FullName -SimpleMatch '[UI-QA] complete')){throw 'GUI verification failed'}
    if($History){
        if((Get-FileHash -LiteralPath $settings).Hash -ne $settingsHash){throw 'history browsing modified rules'}
        if((Get-Content -LiteralPath $appearance -Raw|ConvertFrom-Json).hdr){throw 'history browsing saved a draft preference'}
        Write-Host 'PASS read-only history leaves application rules and HDR preference intact'
        if($HistoryFilm){
            & ffmpeg.exe -nostdin -v error -y -framerate 30 -i "$bin\history-frames\%03d.bmp" -frames:v 252 -an -c:v libx264 -crf 14 -preset veryfast -vf 'pad=ceil(iw/2)*2:ceil(ih/2)*2' -pix_fmt yuv420p -movflags +faststart "$root\history.mp4"
            if($LASTEXITCODE){throw 'history film failed'}
        }
        return
    }
    if($Prefs){
        $savedPreferences=Get-Content -LiteralPath $appearance -Raw|ConvertFrom-Json
        $s=Get-Content -LiteralPath $settings -Raw|ConvertFrom-Json
        if(!$savedPreferences.hdr -or $savedPreferences.white -ne 240 -or $savedPreferences.replayMkv -or !$savedPreferences.matchCanvas -or $savedPreferences.saveBadge -or !$savedPreferences.gameBadge -or $s.rules[0].mode){throw 'settings persisted incorrectly'}
        Write-Host 'PASS global HDR, encoding, replay and notification choices persisted separately from application edits'
        return
    }
    if($Estimate -ne 'none'){
        if($Estimate -eq 'live'){
            $test=Get-ChildItem -LiteralPath "$root\recordings\学习\在线课程" -Filter '*.mkv' -File|Sort-Object LastWriteTime|Select-Object -Last 1
            if(!$test){throw 'missing live estimation take'}
            & ffmpeg.exe -v error -xerror -i $test.FullName -map 0 -f null -
            if($LASTEXITCODE){throw 'live file decode error'}
            & ffprobe.exe -v error -show_entries 'format=duration,size,bit_rate' -of json $test.FullName
        }
        return
    }
    if($Timed){
        $savedPreferences=Get-Content -LiteralPath $appearance -Raw | ConvertFrom-Json
        $s=Get-Content -LiteralPath $settings -Raw | ConvertFrom-Json
        if(!$savedPreferences.reduceMotion -or $savedPreferences.mode -ne 1 -or $s.rules[0].mode -or $s.rules[0].replay_seconds){throw 'appearance or recording draft persisted incorrectly'}
        Write-Host 'PASS appearance persisted, recording draft discarded'
        return
    }
    if($Movie){
        Invoke-CheckedTool python.exe v2/mix-preview.py
        & ffmpeg.exe -hide_banner -loglevel error -y -framerate 30 -i "$bin\frames\%04d.bmp" -i "$root\feedback.wav" -t 13.4 -c:a aac -b:a 96k -c:v libx264 -pix_fmt yuv420p -crf 16 -preset veryfast -movflags +faststart "$root\motion.mp4"
        if($LASTEXITCODE){throw 'movie encoding failed'}
        return
    }
    if($Live){
        if(!(Select-String -LiteralPath $log.FullName -SimpleMatch 'Replay saved and verified.') -or (Select-String -LiteralPath $log.FullName -SimpleMatch '==== Recording Start')){throw 'live replay save failed'}
        if(@(Select-String -LiteralPath $log.FullName -SimpleMatch 'Replay ready: only').Count -ne 1){throw 'changing the folder reset the active buffer'}
        $clip=Get-ChildItem -LiteralPath "$root\切换后\学习\在线课程\即刻回放" -File |Sort-Object LastWriteTime|Select-Object -Last 1
        & ffmpeg.exe -v error -xerror -i $clip.FullName -map 0 -f null -
        if($LASTEXITCODE){throw 'clip decode failed'}
        $duration=ffprobe.exe -v error -show_entries 'format=duration' -of default=nk=1:nw=1 $clip.FullName
        if($LASTEXITCODE -or [double]$duration -lt 3){throw "too little old buffer retained: $duration"}
        Write-Host "PASS saved $duration sec of existing buffer to changed root and exited portable OBS"
        return
    }
    $s=Get-Content -LiteralPath $settings -Raw |ConvertFrom-Json
    if ($s.version -ne 3 -or $s.rules[0].separate_folder -ne $false){throw 'new rule did not default to shared'}
    if (!$Empty -and ($s.shared_folder -ne 'D:/Recordings' -or $s.rules[0].folder -ne 'E:/Games' -or !$s.rules[1].separate_folder -or $s.rules[1].folder -ne 'E:/Meetings')){throw 'shared and individual paths were not persisted separately'}
    if ($Empty -and $s.rules[0].exe -ne 'b2t-fixture.exe'){throw 'picker did not persist'}
    if (!$Empty -and ($s.rules[0].kbps -ne 6000 -or $s.rules[0].fps -ne 30 -or $s.rules[1].exe -ne 'wemeetapp.exe')){throw 'saved preset incorrect'}
    if (!$Empty -and ($s.rules[0].mode -ne 1 -or $s.rules[0].replay_seconds -ne 47 -or $s.rules[0].replay_shortcut -ne 1 -or $s.rules[1].mode -ne 0)){throw 'per-app replay edits failed to persist'}
    Copy-Item -LiteralPath "$bin\preview-studio.png" -Destination "$root\$case.png"
}finally{
    if($Prefs){[IO.File]::WriteAllBytes($scene,$originalScene)}
    if($Prefs -or $Hybrid -or $Estimate -ne 'none'){[IO.File]::WriteAllBytes($ini,$originalProfile)}
    if($fixtureActive -and !$fixture.HasExited){Stop-Process -InputObject $fixture}
}
