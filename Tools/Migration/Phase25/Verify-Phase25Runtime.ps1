param([switch] $ReticleOnly)
$ErrorActionPreference = 'Stop'
$root = (Resolve-Path -LiteralPath (Join-Path $PSScriptRoot '../../..')).Path
if (!$ReticleOnly) {
    & "$root/Tools/Migration/Phase18/Invoke-Phase18.ps1" -Mode Verify
    Copy-Item -LiteralPath (Join-Path $root 'Saved/phase18_pie.jsonl') -Destination (Join-Path $root 'Saved/phase25_player.jsonl')
    & "$root/Tools/Migration/Phase24/Verify-Phase24Wave.ps1"
}

$project = (Get-ChildItem -LiteralPath $root -Filter '*.uproject' -File).FullName
$script = Join-Path $root 'Saved/reticle_probe.py'
$report = Join-Path $root 'Saved/reticle_probe.jsonl'
$log = Join-Path $root 'Saved/Logs/Phase25Reticle.log'
$editor = 'C:/Program Files/Epic Games/UE_5.8/Engine/Binaries/Win64/UnrealEditor.exe'
$arguments = '"{0}" /Game/Maps/GameMap -unattended -NullRHI -NoSound -EnablePlugins=PythonScriptPlugin,AudioModulation -ExecutePythonScript="{1}" -abslog="{2}"' -f $project,$script.Replace('\','/'),$log
$started = [DateTime]::UtcNow
$process = Start-Process -FilePath $editor -ArgumentList $arguments -WindowStyle Hidden -PassThru
if (!$process.WaitForExit(100000)) { Stop-Process -Id $process.Id; throw "Reticle test timed out. See $log" }
if ($process.ExitCode -or (Get-Item -LiteralPath $report).LastWriteTimeUtc -lt $started) { throw 'Reticle test did not create a fresh report.' }
$row = Get-Content -LiteralPath $report -Tail 1 | ConvertFrom-Json
if ($row.error -or $row.first_target_damage -ne 5 -or $row.second_target_damage -ne 0 -or $row.cover_damage -ne 5) {
    throw "Reticle test failed. See $report"
}
$row
Copy-Item -LiteralPath $report -Destination (Join-Path $root 'Saved/phase25_reticle.jsonl')
