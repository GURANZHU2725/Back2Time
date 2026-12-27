#requires -Version 7.4
param([switch]$Package, [switch]$Advanced, [switch]$Nvenc, [switch]$Replay, [string]$Obs = "$env:ProgramFiles\obs-studio")
$ErrorActionPreference = 'Stop'
Set-Location -LiteralPath "$PSScriptRoot\.."
. .\tests\portable.ps1
. "$PSScriptRoot\release.ps1"
$tag = [Guid]::NewGuid().ToString('N').Substring(0,8)
$root = Join-Path $PWD ("build\qa2-" + (Get-Date -Format 'yyyyMMdd-HHmmss') + "-$tag")
Write-Output "Portable test location: $root"
New-PortableTestObs -Source $Obs -Root $root
$bin = "$root\bin\64bit"
$cfg = "$root\config\obs-studio"
$setup = (Join-Path $PWD "$btOut\$btSetup")
$sandbox = (New-Item -ItemType Directory -Path "$root\package").FullName
$pluginRoot = "$sandbox\obs-studio\plugins"
$dll = "$pluginRoot\back2time\bin\64bit\back2time.dll"
$pluginEnv = @{
    OBS_PLUGINS_PATH = $pluginRoot.Replace('\','/') + '/%module%/bin/64bit'
    OBS_PLUGINS_DATA_PATH = $pluginRoot.Replace('\','/')
}
$controls = [System.Collections.Generic.List[System.Diagnostics.Process]]::new()

function Assert-Test($ok, [string]$description) {
    if (!$ok) { throw "FAILED: $description" }
    Write-Host "PASS  $description"
}
function Get-LogCount([string]$pattern) {
    if (!$script:log) { return 0 }
    return @(Select-String -LiteralPath $script:log -SimpleMatch -CaseSensitive $pattern).Count
}
function Wait-Log([string]$pattern, [int]$count = 1) {
    $deadline = [datetime]::UtcNow.AddSeconds(18)
    while ([datetime]::UtcNow -lt $deadline -and !$script:app.HasExited) {
        if ((Get-LogCount $pattern) -ge $count) { return }
        Start-Sleep -Milliseconds 150
    }
    throw "No log entry $count for '$pattern'"
}
function New-Target([string]$title, [string]$name = 'b2t-fixture') {
    $p = Start-Process -FilePath "$root\$name.exe" -WorkingDirectory $root -ArgumentList "$tag-$title" -WindowStyle Hidden -PassThru
    $controls.Add($p)
    return $p
}
function Close-Target($p) {
    if ($p -and !$p.HasExited -and $p.Path -in @("$root\b2t-fixture.exe","$root\b2t-decoy.exe")) {
        Stop-Process -InputObject $p
        $p.WaitForExit()
    }
}
function Set-Match([bool]$on) {
    $file = "$root\qa-matched"
    if ($on) { New-Item -ItemType File -Path $file -Force | Out-Null }
    elseif (Test-Path -LiteralPath $file) { Remove-Item -LiteralPath $file }
}
function Set-Control([string]$step) {
    New-Item -ItemType File -Path "$bin\qa-$step" -Force | Out-Null
}
function Start-TestObs([string]$exeName, [string]$title, [bool]$auto, [bool]$enabled = $true) {
    foreach ($name in 'quit','step-1','step-2','step-3') {
        $file = "$bin\qa-$name"
        if (Test-Path -LiteralPath $file) { Remove-Item -LiteralPath $file }
    }
    # The Windows desktop is shared across parallel portable profiles.
    foreach($rule in $profileData.rules){$rule.title="$tag-$($rule.title)"}
    $profileData | ConvertTo-Json -Depth 6 | Set-Content -LiteralPath "$cfg\plugin_config\back2time\settings.json" -Encoding utf8NoBOM
    $before = @(Get-ChildItem -LiteralPath "$cfg\logs" -Filter '*.txt' -ErrorAction SilentlyContinue).FullName
    $script:log = $null
    $params = '--portable','--multi','--disable-updater','--minimize-to-tray','--disable-shutdown-check','--disable-missing-files-check'
    $script:app = Start-Process -FilePath "$bin\obs64.exe" -WorkingDirectory $bin -ArgumentList $params -Environment $pluginEnv -WindowStyle Hidden -PassThru
    $deadline = [datetime]::UtcNow.AddSeconds(12)
    while (!$script:log -and [datetime]::UtcNow -lt $deadline) {
        Start-Sleep -Milliseconds 250
        $script:log = Get-ChildItem -LiteralPath "$cfg\logs" -Filter '*.txt' -ErrorAction SilentlyContinue |
            Where-Object { $_.FullName -notin $before } | Select-Object -First 1 -ExpandProperty FullName
    }
    Wait-Log 'Switched to scene'
    Assert-Test ((Get-LogCount 'Portable mode: true') -and (Get-LogCount "source: 'Slate' (color_source_v3)")) 'isolated OBS with color source'
    if (Test-Path -LiteralPath $dll) {
        if ($enabled) { Wait-Log '[Back2Time] Detector enabled.' }
        else { Wait-Log '[Back2Time] Ready. Automatic recording off.' }
    }
}
function Close-TestObs {
    if (!$script:app -or $script:app.HasExited) { return }
    Set-Control 'quit'
    if (!$script:app.WaitForExit(10000)) {
        if ($script:app.Path -eq "$bin\obs64.exe") { Stop-Process -InputObject $script:app }
        throw 'Portable OBS did not shut down in time'
    }
    Assert-Test ($script:app.ExitCode -eq 0) 'normal OBS exit'
    $leaks = (Select-String -LiteralPath $script:log -Pattern 'Number of memory leaks: (\d+)').Matches.Groups[1].Value
    Write-Host "      OBS shutdown allocation count = $leaks"
}

try {
        if($Package) {
        foreach ($mode in '--self-test','--extract') {
            $check = Start-Process -FilePath $setup -WorkingDirectory $sandbox -ArgumentList $mode -WindowStyle Hidden -PassThru
            Assert-Test ($check.WaitForExit(10000) -and $check.ExitCode -eq 0) "installer $mode in isolated directory"
        }
    } else {
        New-Item -ItemType Directory -Path (Split-Path -Parent $dll) -Force | Out-Null
        Copy-Item -LiteralPath "$btOut\back2time.dll" -Destination $dll
    }
    Assert-Test ((Get-FileHash -LiteralPath $dll).Hash -eq (Get-FileHash -LiteralPath "$btOut\back2time.dll").Hash) 'package payload matches'
    @{gameBadge=$false;saveBadge=$false;sounds=$false}|ConvertTo-Json|Set-Content -LiteralPath "$cfg\plugin_config\back2time\appearance.json" -Encoding utf8NoBOM
    $profileData=@{version=3;enabled=$true;shared_folder="$root\统一录像";rules=@(
      @{id='one';name='课程';exe='b2t-fixture.exe';title='lecture';organize=$true;folder="$root\未启用的旧目录";separate_folder=$false;auto_stop=$true;stop_seconds=2;fps=30;kbps=2200},
      @{id='two';name='游戏';exe='b2t-decoy.exe';title='Minecraft';organize=$true;auto_stop=$true;stop_seconds=2;fps=5;kbps=1100},
      @{id='three';exe='b2t-fixture.exe';title='native-test';folder="$root\继承画质";separate_folder=$true;auto_stop=$true;stop_seconds=1;fps=25;kbps=0})}
    $ini="$cfg\basic\profiles\B2TQA\basic.ini"
    if($Nvenc){
        $profileData.rules[0].kbps=6000
        $profileData.rules[1].kbps=20000
        $profileData.rules[1].fps=60
        Copy-Item -LiteralPath "$Obs\obs-plugins\64bit\obs-nvenc.dll" -Destination "$root\obs-plugins\64bit"
        Copy-Item -LiteralPath "$Obs\data\obs-plugins\obs-nvenc" -Destination "$root\data\obs-plugins" -Recurse
        (Get-Content $ini -Raw).Replace('RecEncoder=x264','RecEncoder=nvenc').Replace('RecFormat2=mkv','RecFormat2=hybrid_mp4').Replace('CX=320','CX=1920').Replace('CY=180','CY=1080') | Set-Content -LiteralPath $ini
        $scene="$cfg\basic\scenes\B2TQA.json"
        (Get-Content $scene -Raw).Replace('"width":320,"height":180','"width":1920,"height":1080')|Set-Content -LiteralPath $scene
    }
    if ($Advanced) {
        (Get-Content $ini -Raw).Replace('Mode=Simple','Mode=Advanced') | Set-Content -LiteralPath $ini
        $videoDir = "$root\recordings".Replace('\','/')
        @("[AdvOut]","RecType=Standard","Encoder=obs_x264","RecEncoder=obs_x264","RecFilePath=$videoDir","RecFormat2=mkv","RecTracks=5","RecAudioEncoder=ffmpeg_aac","AudioEncoder=ffmpeg_aac","Track1Bitrate=160","Track3Bitrate=128") | Add-Content -LiteralPath $ini
    }
    if($Replay){
        . "$PSScriptRoot\replay-test.ps1"
        return
    }
    Start-TestObs '' '' $true
    $one=New-Target 'Lecture-中文'
    Wait-Log '==== Recording Start'
    Start-Sleep -Seconds 2
    $two=New-Target 'Minecraft' 'b2t-decoy'
    Start-Sleep -Seconds 2
    Assert-Test ((Get-LogCount '==== Recording Start') -eq 1) 'second app does not interrupt first'
    Close-Target $one
    Wait-Log '==== Recording Stop'
    Wait-Log '==== Recording Start' 2
    Start-Sleep -Seconds 4
    Close-Target $two
    Wait-Log '==== Recording Stop' 2
    $three=New-Target 'native-test'
    Wait-Log '==== Recording Start' 3
    Start-Sleep -Seconds 3
    Set-Control 'step-1'
    Wait-Log '==== Recording Stop' 3
    Start-Sleep -Seconds 3
    Assert-Test ((Get-LogCount '==== Recording Start') -eq 3) 'manual stop suppresses restart'
    Close-Target $three
    Set-Control 'step-2'
    Wait-Log '==== Recording Start' 4
    $manual=New-Target 'Lecture-中文'
    Start-Sleep -Seconds 3
    Close-Target $manual
    Start-Sleep -Seconds 4
    Assert-Test ((Get-LogCount '==== Recording Stop') -eq 3) 'independent manual recording was left running'
    Set-Control 'step-3'
    Wait-Log '==== Recording Stop' 4
    Close-TestObs
    Assert-Test (!(Test-Path -LiteralPath "$root\未启用的旧目录")) 'disabled custom application folder ignored'
    $expected=[ordered]@{'统一录像\学习\课程'=30;'统一录像\游戏\游戏'=5;'继承画质'=25;'recordings'=10}
    if($Nvenc){$expected['统一录像\游戏\游戏']=60}
    $persisted=Get-Content $ini -Raw
    Assert-Test ($persisted.Contains("FPSInt=10") -and !$persisted.Contains('统一录像') -and !$persisted.Contains('继承画质')) 'original OBS profile settings intact'
    foreach ($item in $expected.GetEnumerator()) {
        $media = @(Get-ChildItem -LiteralPath "$root\$($item.Key)" -File | Where-Object Extension -in '.mkv','.mp4')
        Assert-Test ($media.Count -eq 1) $item.Key
        $f=$media[0].FullName
        $probe = & ffprobe.exe -v error -show_entries 'format=duration,bit_rate:stream=codec_name,codec_type,r_frame_rate,avg_frame_rate' -of json $f | ConvertFrom-Json
        $fps=($probe.streams|Where-Object codec_type -eq 'video').avg_frame_rate
        $tracks=@($probe.streams|Where-Object codec_type -eq 'audio').Count
        Write-Host "  FPS $fps audio $tracks duration $($probe.format.duration) bitrate $($probe.format.bit_rate)"
        Assert-Test ($fps -eq "$($item.Value)/1" -and $tracks -eq (1+[int]$Advanced.IsPresent)) 'fps and audio selection'
        & ffmpeg.exe -v error -xerror -i $f -map 0 -f null -
        if($LASTEXITCODE){throw 'decode error'}
    }
    if($Nvenc){
        Assert-Test ((Get-LogCount 'Dedicated obs_nvenc_h264_tex CBR 6000') -and (Get-LogCount 'Dedicated obs_nvenc_h264_tex CBR 20000') -and (Get-LogCount 'bitrate:      6000') -and (Get-LogCount 'bitrate:      20000')) 'NVENC effective bitrate selection'
    }else{
        Assert-Test ((Get-LogCount 'bitrate:      2200') -and (Get-LogCount 'bitrate:      1100')) 'x264 effective CBR target settings'
    }
} finally {
    foreach ($target in $controls) { Close-Target $target }
    try { Close-TestObs } catch { Write-Warning $_ }
}
