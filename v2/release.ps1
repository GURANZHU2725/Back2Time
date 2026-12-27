# Version metadata and the embedded release history come from the same catalog.
$btHistory=@(Get-Content -LiteralPath "$PSScriptRoot\releases.json" -Raw -Encoding utf8 |ConvertFrom-Json -ErrorAction Stop)
if(!$btHistory.Count){throw 'empty release history'}
$priorRelease=$null
foreach($release in $btHistory){
    if($release.version -notmatch '^\d+\.\d+\.\d+$' -or ($priorRelease -and [version]$release.version -ge $priorRelease)){
        throw "Releases must be unique and newest first at $($release.version)"
    }
    $priorRelease=[version]$release.version
    if(!$release.name -or !$release.title -or !$release.notes.Count){throw "Missing release notes for $priorRelease"}
    foreach($note in $release.notes){
        if($note.Count -ne 3 -or !$note[0] -or !$note[1] -or !$note[2]){throw "Incomplete release note for $priorRelease"}
    }
}
$btVersion=$btHistory[0].version
$btSeries=$btVersion -replace '\.0$',''
$btOut="dist\v$btSeries"
$btSetup="Back2Time-$btVersion-Setup-x64.exe"
