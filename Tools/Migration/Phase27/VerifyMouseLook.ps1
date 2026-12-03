param([switch] $Baseline)
$ErrorActionPreference = 'Stop'
$root = (Resolve-Path -LiteralPath (Join-Path $PSScriptRoot '../../..')).Path
$project = Join-Path $root 'DefenceSurvival.uproject'
$probe = (Join-Path $PSScriptRoot 'VerifyMouseLook.py').Replace('\', '/')
$report = Join-Path $root 'Saved/phase27_mouse.json'
$log = Join-Path $root 'Saved/Logs/Phase27Mouse.log'
$editor = 'C:/Program Files/Epic Games/UE_5.8/Engine/Binaries/Win64/UnrealEditor.exe'
$options = '"{0}" /Game/Maps/GameMap -unattended -NullRHI -NoSound -EnablePlugins=PythonScriptPlugin,AudioModulation -ExecutePythonScript="{1}" -abslog="{2}"' -f $project,$probe,$log
$started = [DateTime]::UtcNow
$process = Start-Process -FilePath $editor -ArgumentList $options -WindowStyle Hidden -PassThru
if (!$process.WaitForExit(100000)) { Stop-Process -Id $process.Id; throw 'Mouse look probe timed out.' }
if ($process.ExitCode -or (Get-Item -LiteralPath $report).LastWriteTimeUtc -lt $started) {
    throw "Mouse look probe did not produce a fresh report. See $log"
}
$row = Get-Content -LiteralPath $report -Raw | ConvertFrom-Json
if ($row.error) { throw $row.error }
Get-Content -LiteralPath $report -Raw
if (!$Baseline -and (!$row.mouse_context -or !$row.mouse_key -or $row.samples.Count -ne 2 -or
    @($row.samples | Where-Object { [Math]::Abs($_.yaw) -lt 0.1 -or [Math]::Abs($_.pitch) -lt 0.1 }).Count)) {
    throw 'Mouse mapping or FPS/TPS rotation check failed.'
}
