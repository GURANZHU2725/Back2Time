# Dot-sourced by integration.ps1 -Replay, against the same portable OBS.
. "$PSScriptRoot\sdk.ps1"
$probeDll="$root\obs-plugins\64bit\qa-replay.dll"
Invoke-CheckedTool cl.exe @flags /LD /Fobuild\obj\qa-replay.obj v2\qa-replay.cpp /link "/OUT:$probeDll" /IMPLIB:build\obj\qa-replay.lib /INCREMENTAL:NO build\obj\obs.lib build\obj\obs-frontend-api.lib @libs
$oneBase="$root\统一录像\学习\课程"
$twoBase="$root\统一录像\游戏\游戏"
$profileData.rules[0].mode=1
$profileData.rules[0].replay_seconds=5
$profileData.rules[0].replay_shortcut=1
$profileData.rules[1].mode=2
$profileData.rules[1].replay_seconds=7
$profileData.rules[1].replay_shortcut=4
$profileData.rules[1].fps=if($Nvenc){60}else{25}
$profileData.rules[2].mode=1
$profileData.rules[2].replay_seconds=30
$profileData.rules[2].replay_shortcut=4
$profileData.rules+=@{id='four';name='沿用设置';exe='b2t-fixture.exe';title='shared-profile';fps=30;kbps=0;folder="$root\原生录制";separate_folder=$true;mode=2;replay_seconds=15;replay_shortcut=4;auto_stop=$true;stop_seconds=1}
Start-TestObs '' '' $true
$one=New-Target 'lecture-回放'
Wait-Log 'Replay ready: only, 5 seconds'
Start-Sleep -Seconds 8
Assert-Test (!(Get-LogCount '==== Recording Start') -and !(Get-ChildItem -LiteralPath $oneBase -File -Recurse)) 'replay only: no full recording or clip before save'
Wait-Log 'Replay shortcut registered'
Set-Control 'hotkey'
Wait-Log 'Replay shortcut received.'
Wait-Log 'Replay saved and verified.'
Start-Sleep -Seconds 2
Set-Control 'clip'
Wait-Log 'Replay saved and verified.' 2
Assert-Test (@(Get-ChildItem -LiteralPath "$oneBase\即刻回放" -File).Count -eq 2) 'two distinct clips in application directory'
Set-Control 'step-1'
Set-Control 'step-2'
Wait-Log '==== Recording Start'
Start-Sleep -Seconds 2
Close-Target $one
Wait-Log 'Replay stopped.'
Assert-Test (!(Get-LogCount '==== Recording Stop')) 'private replay end leaves independent recording active'
Set-Control 'step-3'
Wait-Log '==== Recording Stop'
Start-Sleep -Seconds 1
$two=New-Target 'Minecraft' 'b2t-decoy'
Wait-Log 'Replay ready: shared, 7 seconds'
Start-Sleep -Seconds 10
Set-Control 'clip'
Wait-Log 'Replay saved and verified.' 3
Start-Sleep -Seconds 2
Assert-Test ((Get-LogCount '==== Recording Start') -eq 2 -and (Get-LogCount '==== Recording Stop') -eq 1) 'saving from shared encoders does not stop the full take'
Close-Target $two
Wait-Log 'Replay stopped.' 2
Wait-Log '==== Recording Stop' 2
Start-Sleep -Seconds 1
$three=New-Target 'native-test'
Wait-Log 'Replay ready: only, 30 seconds'
Start-Sleep -Seconds 3
Close-Target $three
Wait-Log 'Replay stopped.' 3
Assert-Test (!(Get-ChildItem -LiteralPath "$root\继承画质" -File -Recurse)) 'unsaved replay discarded on target exit'
$four=New-Target 'shared-profile'
Wait-Log 'Replay ready: shared, 15 seconds'
Start-Sleep -Seconds 5
Set-Control 'clip'
Wait-Log 'Replay saved and verified.' 4
Close-Target $four
Wait-Log 'Replay stopped.' 4
Wait-Log '==== Recording Stop' 3
Close-TestObs
Assert-Test ((Get-Content $ini -Raw).Contains('FPSInt=10')) 'OBS fps profile unchanged'
$groups=@(
 @{dir="$oneBase\即刻回放";count=2;fps=30;min=3.6;max=5.6},
 @{dir="$twoBase\即刻回放";count=1;fps=$profileData.rules[1].fps;min=5.5;max=7.6},
 @{dir=$twoBase;count=1;fps=$profileData.rules[1].fps;min=11;max=60}
 @{dir="$root\原生录制\即刻回放";count=1;fps=30;min=2;max=12},
 @{dir="$root\原生录制";count=1;fps=30;min=5;max=30}
)
foreach($g in $groups){
 $files=@(Get-ChildItem -LiteralPath $g.dir -File | Where-Object Extension -in '.mkv','.mp4')
 Assert-Test ($files.Count -eq $g.count) "expected $($g.count) output(s)"
 foreach($media in $files){
  $p=& ffprobe.exe -v error -show_entries 'format=duration,bit_rate:stream=codec_type,avg_frame_rate,codec_name,width,height' -of json $media.FullName | ConvertFrom-Json
  $v=$p.streams|Where-Object codec_type -eq 'video'
  $audio=@($p.streams|Where-Object codec_type -eq 'audio').Count
  Write-Host "$($media.Name) $($v.width)x$($v.height) $($v.avg_frame_rate) FPS, $audio audio, $($p.format.duration) sec"
  Assert-Test ($v.avg_frame_rate -eq "$($g.fps)/1" -and $audio -eq (1+[int]$Advanced.IsPresent)) 'frame rate and audio tracks'
  Assert-Test ([double]$p.format.duration -ge $g.min -and [double]$p.format.duration -le $g.max) 'expected rolling duration or full recording length'
  & ffmpeg.exe -v error -xerror -i $media.FullName -map 0 -f null -
  if($LASTEXITCODE){throw 'clip decode failed'}
 }
}
