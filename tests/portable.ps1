# Dot-sourced by integration.ps1. A new local portable profile each run.
function New-PortableTestObs([string]$Source, [string]$Root) {
    $bin = "$Root\bin\64bit"
    $plugins = "$Root\obs-plugins\64bit"
    $cfg = "$Root\config\obs-studio"
    $recordings = "$Root\recordings"
    New-Item -ItemType Directory -Path $Root -ErrorAction Stop | Out-Null
    $folders = $bin,$plugins,$recordings,"$Root\data\obs-plugins","$cfg\basic\scenes",
        "$cfg\basic\profiles\B2TQA","$cfg\plugin_config\back2time"
    New-Item -ItemType Directory -Path $folders -Force | Out-Null
    Copy-Item -Path "$Source\bin\64bit\*" -Exclude '*.pdb' -Destination $bin -Recurse
    Copy-Item -LiteralPath "$Source\data\libobs","$Source\data\obs-studio" -Destination "$Root\data" -Recurse
    # No input capture modules, browser sources, microphone or desktop audio.
    foreach ($name in 'image-source','obs-transitions','obs-x264','obs-ffmpeg','obs-outputs','rtmp-services') {
        Copy-Item -LiteralPath "$Source\obs-plugins\64bit\$name.dll" -Destination $plugins
        Copy-Item -LiteralPath "$Source\data\obs-plugins\$name" -Destination "$Root\data\obs-plugins" -Recurse
    }
    $argsC = '-std=c17','-DUNICODE','-D_UNICODE','-Wall','-Wextra','-Werror','-O2','-s','-static-libgcc','-Isrc'
    & gcc.exe @argsC -municode -mwindows tests/fixture.c -o "$Root\b2t-fixture.exe"
    if ($LASTEXITCODE) { throw 'Fixture compilation failed' }
    Copy-Item -LiteralPath "$Root\b2t-fixture.exe" -Destination "$Root\b2t-decoy.exe"
    & gcc.exe @argsC -shared tests/qa-frontend.c "$bin\obs.dll" "$bin\obs-frontend-api.dll" -o "$plugins\b2t-qa.dll"
    if ($LASTEXITCODE) { throw 'QA driver compilation failed' }
    New-Item -ItemType File -Path "$bin\qa-portable-only","$Root\portable_mode.txt" | Out-Null
    @'
[General]
LastVersion=536870914
Language=en-US
EnableAutoUpdates=false
FirstRun=true
'@ | Set-Content -LiteralPath "$cfg\global.ini" -Encoding ascii
    @'
[General]
FirstRun=true
Language=en-US
[Basic]
Profile=B2TQA
ProfileDir=B2TQA
SceneCollection=B2TQA
SceneCollectionFile=B2TQA
[BasicWindow]
SysTrayEnabled=true
SysTrayWhenStarted=true
SysTrayMinimizeToTray=false
WarnBeforeStoppingRecord=false
WarnBeforeStartingRecord=false
ShowMissingFilesDialog=false
'@ | Set-Content -LiteralPath "$cfg\user.ini" -Encoding ascii
    $videoDir = $recordings.Replace('\','/')
    @"
[General]
Name=B2TQA
[Output]
Mode=Simple
FilenameFormatting=Test-%CCYY-%MM-%DD-%hh-%mm-%ss
[SimpleOutput]
FilePath=$videoDir
RecQuality=Small
RecFormat2=mkv
RecEncoder=x264
StreamEncoder=x264
RecAudioEncoder=aac
[Video]
BaseCX=320
BaseCY=180
OutputCX=320
OutputCY=180
FPSType=1
FPSInt=10
[Audio]
SampleRate=48000
ChannelSetup=Stereo
"@ | Set-Content -LiteralPath "$cfg\basic\profiles\B2TQA\basic.ini" -Encoding utf8NoBOM
    @'
{
  "name":"B2TQA", "current_scene":"Test", "current_program_scene":"Test",
  "scene_order":[{"name":"Test"}],
  "sources":[
    {"name":"Slate","id":"color_source","versioned_id":"color_source_v3","uuid":"4527da1e-fda7-4651-aa66-fcc311e2a332",
     "settings":{"width":320,"height":180,"color":4288202784}},
    {"name":"Test","id":"scene","versioned_id":"scene","uuid":"44a36f79-b5d4-429b-8d41-71082d955a61",
     "settings":{"id_counter":1,"items":[{"name":"Slate","source_uuid":"4527da1e-fda7-4651-aa66-fcc311e2a332","id":1,"visible":true,"scale":{"x":1.0,"y":1.0},"pos":{"x":0,"y":0}}]}}
  ]
}
'@ | Set-Content -LiteralPath "$cfg\basic\scenes\B2TQA.json" -Encoding ascii
}
