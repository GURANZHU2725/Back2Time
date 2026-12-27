#requires -Version 7.4
# Private OBS only, synthetic inputs. Does not load game capture or desktop capture.
param([string]$Version='current',[string]$Tag='test',[int]$Fps=30,[int]$Kbps=14000,
      [int]$Count=1,[switch]$Pace,[switch]$Heavy,[switch]$ExtraLoad,[switch]$Steady,[switch]$Adaptive,[int]$White=0,
      [ValidateSet('none','auto','manual','custom','external')][string]$WhiteTest='none',
      [ValidateSet('pq','sdr','hlg')][string]$Color='sdr',
      [ValidateSet('h264','hevc','av1')][string]$Codec='h264',
      [ValidateSet('hybrid_mp4','mkv')][string]$Format='hybrid_mp4',
      [switch]$SourceHDR,[switch]$Moving,[switch]$SaveMp4,[switch]$Opus,[switch]$ForceSDR,
      [ValidateSet(0,1,2)][int]$Mode=0,[switch]$Notify,[string]$Obs="$env:ProgramFiles\obs-studio")
. "$PSScriptRoot\sdk.ps1"
. .\tests\portable.ps1
if($Version -eq 'current'){$Version=$btSeries}
$simulate=$WhiteTest -ne 'none'
if($simulate){
    if($Version -ne $btSeries -or !$SourceHDR -or !$Adaptive -or $Pace -or $Mode -or $Count -ne 1 -or $Color -ne 'sdr' -or $Fps -ne 60){throw 'White fixture needs current version, -SourceHDR -Adaptive -Fps 60, single full recording with SDR output'}
    $White=if($WhiteTest -eq 'manual'){203}else{0}
}
$initialWhite=if($WhiteTest -eq 'custom'){240}else{300}
if($Tag -notmatch '^[a-z0-9-]+$' -or $Version -notin '2.6','2.7',$btSeries){throw 'bad test name'}
if($Moving -and ($SourceHDR -or !$Pace -or $Color -ne 'sdr')){throw 'Motion fixture requires a standard SDR pacing run'}
$id=[Guid]::NewGuid().ToString('N').Substring(0,8)
$root=Join-Path $PWD "build\pipe27-$Tag-$id"
Write-Output "Testing $root"
New-PortableTestObs -Source $Obs -Root $root
$bin="$root\bin\64bit";$cfg="$root\config\obs-studio";$plugins="$root\obs-plugins\64bit"
$pref="$cfg\plugin_config\back2time"
Copy-Item -LiteralPath "$Obs\obs-plugins\64bit\obs-nvenc.dll","dist\v$Version\back2time.dll" -Destination $plugins
Copy-Item -LiteralPath "$Obs\data\obs-plugins\obs-nvenc" -Destination "$root\data\obs-plugins" -Recurse
if($simulate){
    New-Item -ItemType File -Path "$bin\qa-white"|Out-Null
    if($WhiteTest -eq 'external'){New-Item -ItemType File -Path "$bin\qa-external"|Out-Null}
    Invoke-CheckedTool cl.exe @flags /LD "/Fo$root\qa-white.obj" v2\qa-white.cpp /link "/OUT:$plugins\back2time.dll" "/IMPLIB:$root\qa-white.lib" /INCREMENTAL:NO build\obj\version.res build\obj\login.obj build\obj\obs.lib build\obj\obs-frontend-api.lib @libs
}
if($Mode){
    Invoke-CheckedTool cl.exe @flags /LD "/Fo$root\qa-replay.obj" v2\qa-replay.cpp /link "/OUT:$plugins\qa-replay.dll" "/IMPLIB:$root\qa-replay.lib" /INCREMENTAL:NO build\obj\obs.lib build\obj\obs-frontend-api.lib @libs
}
if($Pace){
    if($ExtraLoad){New-Item -ItemType File -Path "$bin\pacing-extra"|Out-Null}
    if($Heavy){New-Item -ItemType File -Path "$bin\pacing-load"|Out-Null}
    Invoke-CheckedTool cl.exe @flags v2\qa-pacing.cpp "/Fo$root\pacing.obj" "/Fe$bin\pacing.exe" /link d3d11.lib d3dcompiler.lib dxgi.lib user32.lib
}
$videoDir="$root\recordings".Replace('\','/')
$ini="$cfg\basic\profiles\B2TQA\basic.ini"
$cx,$cy=if($Pace){2560,1440}else{960,540}
$rec=if($Codec -eq 'h264'){'obs_nvenc_h264_tex'}elseif($Codec -eq 'hevc'){'obs_nvenc_hevc_tex'}else{'obs_nvenc_av1_tex'}
$cf,$cs=if($Color -eq 'sdr'){'NV12','709'}elseif($Color -eq 'hlg'){'P010','2100HLG'}else{'P010','2100PQ'}
$tracks=if($Pace){63}else{5}
@"
[General]
Name=B2TQA
[Output]
Mode=Advanced
FilenameFormatting=Pipe-%CCYY-%MM-%DD-%hh-%mm-%ss
[AdvOut]
RecType=Standard
Encoder=obs_nvenc_h264_tex
RecEncoder=$rec
RecFilePath=$videoDir
RecFormat2=$Format
RecTracks=$tracks
RecAudioEncoder=$(if($Opus){'ffmpeg_opus'}else{'ffmpeg_aac'})
AudioEncoder=ffmpeg_aac
Track1Bitrate=160
Track3Bitrate=128
[Video]
BaseCX=$cx
BaseCY=$cy
OutputCX=$cx
OutputCY=$cy
FPSType=0
FPSCommon=60
ColorFormat=$cf
ColorSpace=$cs
ColorRange=Partial
SdrWhiteLevel=$initialWhite
HdrNominalPeakLevel=1000
[Audio]
SampleRate=48000
ChannelSetup=Stereo
"@ |Set-Content -LiteralPath $ini -Encoding utf8NoBOM
$scene="$cfg\basic\scenes\B2TQA.json"
$json=Get-Content -LiteralPath $scene -Raw|ConvertFrom-Json
if($SourceHDR){
    if(!(Test-Path '.\build\obj\hdr-chart.mp4')){Invoke-CheckedTool python.exe v2\qa-hdr.py generate}
    $json.sources[0].id='ffmpeg_source';$json.sources[0].versioned_id='ffmpeg_source'
    $json.sources[0].settings=@{is_local_file=$true;local_file=(Resolve-Path '.\build\obj\hdr-chart.mp4').ProviderPath.Replace('\','/');looping=$true;hw_decode=$false;restart_on_activate=$false}
}elseif($Moving){
    $motionFile=Join-Path $PWD 'build\obj\qa-motion-1440.mp4'
    if(!(Test-Path -LiteralPath $motionFile)){
        Invoke-CheckedTool ffmpeg.exe -nostdin -v error -f lavfi -i 'testsrc2=size=2560x1440:rate=60:duration=12' -vf 'scroll=h=0.0024:v=0.0008' '-c:v' h264_nvenc -preset p3 '-b:v' 32M -color_primaries bt709 -color_trc bt709 -colorspace bt709 -color_range tv -an $motionFile
    }
    $json.sources[0].id='ffmpeg_source';$json.sources[0].versioned_id='ffmpeg_source'
    $json.sources[0].settings=@{is_local_file=$true;local_file=$motionFile.Replace('\','/');looping=$true;hw_decode=$false;restart_on_activate=$false}
}else{$json.sources[0].settings.width=$cx;$json.sources[0].settings.height=$cy}
$json|ConvertTo-Json -Depth 8 |Set-Content -LiteralPath $scene -Encoding utf8NoBOM
$rule=@{id='pace';name='测量';exe='b2t-fixture.exe';title=$id;category='游戏';organize=$false;mode=$Mode;
        replay_seconds=10;replay_shortcut=4;fps=$Fps;kbps=$Kbps;auto_stop=$true;stop_seconds=1}
@{version=3;enabled=$true;rules=@($rule)}|ConvertTo-Json -Depth 6 |Set-Content -LiteralPath "$pref\settings.json" -Encoding utf8NoBOM
@{sounds=$false;gameBadge=$false;saveBadge=[bool]$Notify;matchCanvas=[bool]$Steady;hdr=[bool]$Adaptive;white=$White;forceSDR=[bool]$ForceSDR;replayMkv=(!$SaveMp4)}|ConvertTo-Json | Set-Content -LiteralPath "$pref\appearance.json" -Encoding utf8NoBOM
function Wait-TestLog([string]$match,[int]$total){
    $max=(Get-Date).AddSeconds(16)
    while(!$app.HasExited -and (Get-Date) -lt $max){
        if($script:log -and @(Select-String -SimpleMatch -LiteralPath $script:log -Pattern $match).Count -ge $total){return}
        Start-Sleep -Milliseconds 120
    }
    if($script:log){Get-Content -LiteralPath $script:log -Tail 24|Write-Host}
    throw "Missing $match $total"
}
$app=$fixture=$probe=$null
try{
    $params='--portable','--multi','--disable-updater','--minimize-to-tray','--disable-shutdown-check','--disable-missing-files-check'
    $app=Start-Process -FilePath "$bin\obs64.exe" -WorkingDirectory $bin -ArgumentList $params -WindowStyle Hidden -Environment @{OBS_PLUGINS_PATH='';OBS_PLUGINS_DATA_PATH=''} -PassThru
    $max=(Get-Date).AddSeconds(10)
    do{Start-Sleep -Milliseconds 150;$script:log=(Get-ChildItem -LiteralPath "$cfg\logs" -Filter '*.txt' -ErrorAction SilentlyContinue|Select-Object -First 1).FullName}while(!$script:log -and (Get-Date) -lt $max -and !$app.HasExited)
    Wait-TestLog 'Detector enabled.' 1
    if($Pace){$probe=Start-Process -FilePath "$bin\pacing.exe" -WorkingDirectory $bin -WindowStyle Hidden -PassThru}
    Start-Sleep -Milliseconds 2450
    for($i=1;$i -le $Count;$i++){
        if($probe -and $probe.HasExited){throw "pacing exited $($probe.ExitCode)"}
        $fixture=Start-Process -FilePath "$root\b2t-fixture.exe" -WindowStyle Hidden -ArgumentList "test-$id" -PassThru
        if($Mode -ne 1){Wait-TestLog 'Plugin recording started.' $i}
        if($Mode){
            Wait-TestLog 'Replay ready:' $i
            Start-Sleep -Milliseconds 3300
            New-Item -ItemType File -Path "$bin\qa-clip" -Force|Out-Null
            Wait-TestLog 'Replay saved and verified.' $i
            Start-Sleep -Milliseconds 420
        }else{Start-Sleep -Milliseconds $(if($Pace){1000}elseif($simulate){11900}else{2130})}
        if(!$fixture.HasExited -and $fixture.Path -eq "$root\b2t-fixture.exe"){Stop-Process -InputObject $fixture}
        if($Mode -ne 1){Wait-TestLog '==== Recording Stop' $i}
        if($Mode){Wait-TestLog 'Replay stopped.' $i}
        Start-Sleep -Milliseconds $(if($Pace){2390}else{1370})
    }
}finally{
    if($probe -and !$probe.HasExited){
        New-Item -ItemType File -Path "$bin\pacing-quit" -Force|Out-Null
        if(!$probe.WaitForExit(5000) -and $probe.Path -eq "$bin\pacing.exe"){Stop-Process -InputObject $probe}
    }
    if($fixture -and !$fixture.HasExited -and $fixture.Path -eq "$root\b2t-fixture.exe"){Stop-Process -InputObject $fixture}
    if($app -and !$app.HasExited){
        New-Item -ItemType File -Path "$bin\qa-quit" -Force|Out-Null
        if(!$app.WaitForExit(12000) -and $app.Path -eq "$bin\obs64.exe"){Stop-Process -InputObject $app}
    }
}
if($Version -ne '2.6'){
    if($Mode -ne 1 -and @(Select-String -LiteralPath $script:log -SimpleMatch 'Save verified: recording.').Count -ne $Count){throw 'recording confirmation failed'}
    if($Mode -ne 0 -and @(Select-String -LiteralPath $script:log -SimpleMatch 'Save verified: replay.').Count -ne $Count){throw 'replay confirmation failed'}
}
if($simulate){
    $first,$after,$last=switch($WhiteTest){
        auto {440,240,300}
        manual {203,203,300}
        custom {240,240,240}
        external {440,320,320}
    }
    foreach($message in "before change $first.0","after change $after.0","after stop $last.0"){
        if(!(Select-String -LiteralPath $script:log -SimpleMatch "[White-QA] $message")){
            Select-String -LiteralPath $script:log -SimpleMatch -Pattern '[White-QA]','[Back2Time] HDR'|ForEach-Object Line|Write-Host
            throw "Missing $WhiteTest reference reading $message"
        }
    }
    if(!(Select-String -LiteralPath $ini -Pattern "^SdrWhiteLevel=$initialWhite$")){throw 'SDR white in test profile was modified'}
    Write-Output "PASS $WhiteTest reference $first -> $after, after stop $last, profile $initialWhite"
}
if($app.ExitCode -or ($probe -and $probe.ExitCode)){throw 'unclean exit'}
if(($cf,$cs,'60'|Where-Object {!(Select-String -LiteralPath $ini -Pattern "^(ColorFormat|ColorSpace|FPSCommon)=$_$")})){throw 'profile not restored'}
Select-String -LiteralPath $script:log -Pattern 'Target detected|Plugin recording started|Dedicated |[[]Back2Time[]] (HDR|Start|Video|Replay saved|Save|Smooth|Using)|memory leaks|lagged frames|frames missed'|ForEach-Object {$_.Line}
$files=@(Get-ChildItem -LiteralPath "$root\recordings" -File -Recurse |Where-Object Extension -in '.mkv','.mp4')
if($files.Count -ne $Count*(1+[int]($Mode -eq 2))){throw "wrong count $($files.Count)"}
foreach($item in $files){
    $clip=($item.Directory.Name -eq '即刻回放')
    $ext=if($clip){if($SaveMp4 -and !$Opus){'.mp4'}else{'.mkv'}}elseif($Format -eq 'mkv'){'.mkv'}else{'.mp4'}
    if($item.Extension -ne $ext){throw "wrong format $($item.Name)"}
    $data=ffprobe.exe -v error -count_packets -show_entries 'format=duration,format_name:stream=codec_type,codec_name,nb_read_packets,r_frame_rate,avg_frame_rate,pix_fmt,color_range,color_space,color_transfer,color_primaries' -of json $item.FullName|ConvertFrom-Json
    $v=$data.streams[0]
    $expected=if(($Steady -and !($Mode -eq 0 -and $Kbps -and $Fps -and $Fps -lt 60 -and 60%$Fps -eq 0 -and $Format -eq 'hybrid_mp4')) -or !$Fps){60}else{$Fps}
    $native=($Color -ne 'sdr' -and !($Adaptive -and ($ForceSDR -or $Codec -eq 'h264')))
    $expectedTransfer=if(!$native){'bt709'}elseif($Color -eq 'pq'){'smpte2084'}else{'arib-std-b67'}
    $expectedPrimaries=if($native){'bt2020'}else{'bt709'}
    if($v.color_transfer -ne $expectedTransfer -or $v.color_primaries -ne $expectedPrimaries -or $v.color_range -ne 'tv' -or ($v.pix_fmt -like '*10le') -ne $native){throw "wrong colour metadata $($v|ConvertTo-Json -Compress)"}
    if($Opus -and @($data.streams |Where-Object codec_name -eq 'opus').Count -ne 2){throw 'Opus was not preserved'}
    $seconds=[double]$data.format.duration
    if([Math]::Abs([int]$v.nb_read_packets/$seconds - $expected) -gt 2 -or $v.r_frame_rate -ne "$expected/1"){throw "frame rate or duration $($v.nb_read_packets) frames at $($v.r_frame_rate), $seconds seconds"}
    if($data.streams.Count -ne $(if($Pace){7}else{3})){throw 'audio track count'}
    Write-Output "PASS $($item.Name) $($v.codec_name) $($v.pix_fmt) $($v.color_transfer) $($v.color_primaries) $($v.r_frame_rate) fps $seconds s, $($data.streams.Count-1) audio"
    & ffmpeg.exe -v error -xerror -i $item.FullName -map 0 -f null -
    if($LASTEXITCODE){throw 'decode error'}
    if($Moving){
        # Compare the decoded picture at thumbnail scale so encoder noise in
        # an accidentally frozen image is unlikely to masquerade as motion.
        $delta=ffmpeg.exe -nostdin -v error -ss 0.25 -t 1 -i $item.FullName -map 0:v:0 -vf 'scale=96:54,format=gray,tblend=all_mode=difference,signalstats,metadata=mode=print:key=lavfi.signalstats.YAVG:file=-' -f null -
        if($LASTEXITCODE){throw 'frame motion analysis failed'}
        $changed=@($delta|Where-Object {$_ -match '^lavfi\.signalstats\.YAVG=([0-9.]+)' -and [double]$Matches[1] -gt 0.5})
        if($changed.Count -lt $expected*0.8){throw "motion missing: $($changed.Count)"}
        Write-Output "Motion verified: $($changed.Count) frames changed in 1s."
    }
    if($simulate){Invoke-CheckedTool python.exe v2\qa-hdr.py follow $item.FullName $WhiteTest}
    elseif($SourceHDR){Invoke-CheckedTool python.exe v2\qa-hdr.py measure $item.FullName}
}
if($Pace){
    $pixels=[long](Get-Content -LiteralPath "$bin\pacing-pixels.txt")
    Write-Output "PS invocations per test frame: $pixels"
    Invoke-CheckedTool python.exe v2\qa-pacing.py $root
}
