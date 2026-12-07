param([switch] $UIOnly)

$ErrorActionPreference = 'Stop'
$root = (Resolve-Path -LiteralPath (Join-Path $PSScriptRoot '../../..')).Path
$project = Join-Path $root 'DefenceSurvival.uproject'
$probe = (Join-Path $PSScriptRoot 'VerifyUI.py').Replace('\', '/')
$report = Join-Path $root 'Saved/phase28_ui.json'
$log = Join-Path $root 'Saved/Logs/Phase28UI.log'
$editor = 'C:/Program Files/Epic Games/UE_5.8/Engine/Binaries/Win64/UnrealEditor.exe'
$options = '"{0}" /Game/Maps/StartMap -unattended -RenderOffscreen -NoSound -EnablePlugins=PythonScriptPlugin,AudioModulation -ExecutePythonScript="{1}" -abslog="{2}"' -f $project,$probe,$log
$started = [DateTime]::UtcNow
$process = Start-Process -FilePath $editor -ArgumentList $options -WindowStyle Hidden -PassThru
if (!$process.WaitForExit(110000)) { Stop-Process -Id $process.Id; throw 'UI probe timed out.' }
if ($process.ExitCode -or (Get-Item -LiteralPath $report).LastWriteTimeUtc -lt $started) {
    throw "UI probe did not produce a fresh report. See $log"
}
$row = Get-Content -LiteralPath $report -Raw | ConvertFrom-Json
if (!$row.passed) { throw "UI probe failed in $($row.state). $($row.error)" }
$row.checks

if (!$UIOnly) {
    & "$root/Tools/Migration/Phase27/VerifyMouseLook.ps1"
    & "$root/Tools/Migration/Phase18/Invoke-Phase18.ps1" -Mode Verify
    Copy-Item -LiteralPath (Join-Path $root 'Saved/phase18_pie.jsonl') -Destination (Join-Path $root 'Saved/phase28_touch.jsonl')
}
