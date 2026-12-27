$ErrorActionPreference='Stop'
Set-Location -LiteralPath "$PSScriptRoot\.."
. "$PSScriptRoot\release.ps1"
$dir=(New-Item -ItemType Directory -Path ('build\wizard-'+(Get-Date -Format yyyyMMdd-HHmmss))).FullName
$h=Get-Content -LiteralPath tests\dialog-test.c -Raw
$h=$h.Substring(0,$h.IndexOf('    cancel_installer(&si);'))+'    cancel_installer(&si);SetThreadDesktop(original);CloseDesktop(desktop);return 0;}'
$h=$h.Replace('1.0.0',$btVersion).Replace('PostMessageW(window, WM_CLOSE, 0, 0);','Sleep(400);snapshot(window);PostMessageW(window, WM_CLOSE, 0, 0);')
$h=$h.Substring(0,$h.IndexOf('static HWND show_dialog'))+$h.Substring($h.IndexOf('static void snapshot'))
$h|Set-Content -LiteralPath "$dir\check.c" -Encoding utf8NoBOM
Copy-Item -LiteralPath "$btOut\$btSetup" -Destination $dir
& gcc.exe -std=c17 -Isrc -DUNICODE -D_UNICODE -O2 -Wall -Werror "$dir\check.c" -o "$dir\check.exe" -lgdi32 -luser32
if($LASTEXITCODE){throw 'Installer test compile failed'}
Push-Location -LiteralPath $dir
try {
    & .\check.exe
    if($LASTEXITCODE){throw 'Installer cancel test failed'}
    Add-Type -AssemblyName System.Drawing
    $img=[System.Drawing.Image]::FromFile("$dir\dialog.bmp")
    $img.Save("$dir\setup.png",[System.Drawing.Imaging.ImageFormat]::Png)
    $img.Dispose()
    Write-Host "$dir\setup.png"
    $installer="$dir\$btSetup"
    $cases=@($btHistory |Select-Object -Skip 1 -ExpandProperty version) + 'unknown'
    foreach($case in $cases){
        $root="$dir\$case"
        $target=New-Item -ItemType Directory -Path "$root\obs-studio\plugins\back2time\bin\64bit" -Force
        $dll="$target\back2time.dll"
        if($case -ne 'unknown'){
            $ver=$case
            $sub=if($ver -eq '1.0.0'){''}elseif($ver -eq '2.0.0'){'v2'}else{'v'+($ver -replace '\.0$','')}
            $oldDll=Join-Path "$PSScriptRoot\..\dist" $sub 'back2time.dll'
            if(!(Test-Path -LiteralPath $oldDll)){throw "Missing $ver for upgrade test"}
            Copy-Item -LiteralPath $oldDll -Destination $dll
        }else{
            [IO.File]::WriteAllBytes($dll,[byte[]]::new(677376))
        }
        $before=(Get-FileHash -LiteralPath $dll).Hash
        $p=Start-Process -FilePath $installer -ArgumentList '--extract' -WorkingDirectory $root -WindowStyle Hidden -PassThru
        if(!$p.WaitForExit(10000)){throw 'Installer test timed out'}
        $after=(Get-FileHash -LiteralPath $dll).Hash
        if($case -ne 'unknown'){
            if($p.ExitCode -or $after -ne (Get-FileHash -LiteralPath "$PSScriptRoot\..\$btOut\back2time.dll").Hash){throw "$ver upgrade failed"}
            Write-Host "PASS $ver to $btVersion upgrade in temporary folder"
        }elseif($p.ExitCode -eq 0 -or $after -ne $before){throw 'unknown DLL protection failed'}
        else{Write-Host 'PASS protected unknown same-size DLL'}
    }
}finally{Pop-Location}
