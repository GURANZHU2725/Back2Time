#requires -Version 7.4
param([string]$Obs = "$env:ProgramFiles\obs-studio")
$ErrorActionPreference = 'Stop'
Set-Location -LiteralPath "$PSScriptRoot\.."
. .\tests\portable.ps1
$root = Join-Path $PWD ("build\obs-qa-" + (Get-Date -Format 'yyyyMMdd-HHmmss'))
Write-Output "Portable test location: $root"
New-PortableTestObs -Source $Obs -Root $root
$bin = "$root\bin\64bit"
$cfg = "$root\config\obs-studio"
$setup = (Resolve-Path -LiteralPath 'dist\Back2Time-1.0.0-Setup-x64.exe').Path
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
    $p = Start-Process -FilePath "$root\$name.exe" -WorkingDirectory $root -ArgumentList $title -WindowStyle Hidden -PassThru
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
    $settings = @{enabled=$enabled;exe=$exeName;title=$title;auto_stop=$auto;stop_seconds=3;foreground=$false}
    $settings | ConvertTo-Json | Set-Content -LiteralPath "$cfg\plugin_config\back2time\settings.json" -Encoding utf8NoBOM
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
    # Compare the very first start of the portable test profile without the
    # plugin to a later run with it. All installer operations use a local root.
    Start-TestObs '' '' $false $false
    Start-Sleep -Seconds 2
    Assert-Test (!(Get-LogCount 'back2time.dll')) 'baseline without plugin'
    Close-TestObs
    foreach ($mode in '--self-test','--extract') {
        $check = Start-Process -FilePath $setup -WorkingDirectory $sandbox -ArgumentList $mode -WindowStyle Hidden -PassThru
        Assert-Test ($check.WaitForExit(10000) -and $check.ExitCode -eq 0) "installer $mode in isolated directory"
    }
    Assert-Test ((Get-FileHash -LiteralPath $dll).Hash -eq (Get-FileHash -LiteralPath 'dist\back2time.dll').Hash) 'package payload is identical to the standalone plugin'
    # A decoy has the right title but wrong exe. The correct exe has a different
    # title until its fixture receives the qa-matched marker.
    Start-TestObs 'B2T-FIXTURE.EXE' '试录-qa-42' $true
    $one = New-Target 'change-title'
    $two = New-Target 'Back2Time-试录-QA-42' 'b2t-decoy'
    Start-Sleep -Seconds 3
    Assert-Test (!(Get-LogCount 'Recording Start')) 'no cross-window false positive'
    Set-Match $true
    Wait-Log '[Back2Time] Plugin recording started.'
    Set-Match $false
    Start-Sleep -Milliseconds 1600
    Set-Match $true
    Start-Sleep -Seconds 3
    Assert-Test (!(Get-LogCount 'Target absent.') -and (Get-LogCount '==== Recording Start') -eq 1) 'short title change keeps the same recording'
    Set-Control 'step-1'
    Wait-Log '==== Recording Stop'
    Start-Sleep -Seconds 3
    Assert-Test ((Get-LogCount 'Target detected.') -eq 1) 'manual stop suppresses repeat starts'
    Set-Match $false
    Start-Sleep -Seconds 3
    Set-Match $true
    Wait-Log '[Back2Time] Plugin recording started.' 2
    Start-Sleep -Seconds 1
    Set-Match $false
    Wait-Log '==== Recording Stop' 2
    Assert-Test ((Get-LogCount 'Target absent.') -eq 1) 're-arm after absence and delayed automatic stop'
    Set-Control 'step-2'
    Wait-Log '==== Recording Start' 3
    Set-Match $true
    Start-Sleep -Seconds 3
    Set-Match $false
    Start-Sleep -Seconds 6
    Assert-Test ((Get-LogCount 'Target absent.') -eq 1 -and (Get-LogCount '==== Recording Stop') -eq 2) 'independent recording stays active on target exit'
    Set-Control 'step-3'
    Wait-Log '==== Recording Stop' 3
    Close-Target $one
    Close-Target $two
    Close-TestObs

    $hidden = New-Target 'hidden'
    Start-TestObs 'B2T-Fixture.exe' '' $false
    Wait-Log '[Back2Time] Plugin recording started.'
    Close-Target $hidden
    Start-Sleep -Seconds 5
    Assert-Test (!(Get-LogCount 'Target absent.') -and !(Get-LogCount '==== Recording Stop')) 'pre-existing hidden app starts recording, no automatic stop by default'
    Set-Control 'step-1'
    Wait-Log '==== Recording Stop'
    Close-TestObs

    Start-TestObs '' 'B2T-标题-中文-3DE' $true
    $titleOnly = New-Target 'prefix-B2t-标题-中文-3de-end' 'b2t-decoy'
    Wait-Log '[Back2Time] Plugin recording started.'
    Start-Sleep -Seconds 1
    Close-Target $titleOnly
    Wait-Log '==== Recording Stop'
    Assert-Test ((Get-LogCount 'Target absent.') -eq 1) 'title-only, Unicode, case insensitive'
    Close-TestObs

    $hidden = New-Target 'hidden'
    Start-TestObs 'b2t-fixture.exe' '' $true $false
    Start-Sleep -Seconds 3
    Assert-Test (!(Get-LogCount 'Recording Start')) 'disabled plugin never records'
    Close-Target $hidden
    Close-TestObs

    $files = @(Get-ChildItem -LiteralPath "$root\recordings" -Filter '*.mkv')
    Assert-Test ($files.Count -eq 5) 'expected five recordings'
    foreach ($f in $files) {
        $media = & ffprobe.exe -v error -show_entries 'format=duration:stream=codec_name,width,height' -of json $f.FullName | ConvertFrom-Json
        $video = $media.streams | Where-Object codec_name -eq 'h264'
        Assert-Test ($video.width -eq 320 -and $video.height -eq 180 -and [double]$media.format.duration -gt 1) "$($f.Name) playable metadata, $($media.format.duration) seconds"
        & ffmpeg.exe -v error -xerror -i $f.FullName -map 0 -f null -
        if ($LASTEXITCODE) { throw "Decode failed: $f" }
    }
    Write-Host 'PASS  full decoding of all five files'
} finally {
    foreach ($target in $controls) { Close-Target $target }
    try { Close-TestObs } catch { Write-Warning $_ }
}
