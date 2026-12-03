param([switch] $NavigationOnly, [ValidateSet(27, 29, 36)] [int] $NavigationPhase = 27)

$ErrorActionPreference = 'Stop'
$root = (Resolve-Path -LiteralPath (Join-Path $PSScriptRoot '../../..')).Path
$saved = Join-Path $root 'Saved'
$project = Join-Path $root 'DefenceSurvival.uproject'
$editor = 'C:/Program Files/Epic Games/UE_5.8/Engine/Binaries/Win64/UnrealEditor.exe'

if (!$NavigationOnly) {
    & "$PSScriptRoot/VerifyMouseLook.ps1"
    & "$root/Tools/Migration/Phase26/Verify-Phase26Runtime.ps1" -Phase 27
}

$probe = (Join-Path $root 'Tools/Migration/Phase21/VerifyNavigation.py').Replace('\', '/')
$report = Join-Path $saved 'phase21_navigation.json'
$log = Join-Path $saved "Logs/Phase${NavigationPhase}Navigation.log"
$options = '"{0}" /Game/Maps/GameMap -unattended -NullRHI -NoSound -EnablePlugins=PythonScriptPlugin,AudioModulation -ExecutePythonScript="{1}" -abslog="{2}"' -f $project,$probe,$log
$started = [DateTime]::UtcNow
$process = Start-Process -FilePath $editor -ArgumentList $options -WindowStyle Hidden -PassThru
if (!$process.WaitForExit(110000)) { Stop-Process -Id $process.Id; throw 'Navigation probe timed out.' }
if ($process.ExitCode -or (Get-Item -LiteralPath $report).LastWriteTimeUtc -lt $started) {
    throw "Navigation probe did not produce a fresh report. See $log"
}
$row = Get-Content -LiteralPath $report -Raw | ConvertFrom-Json
if ($row.result -ne 'reached') { throw "Long-range navigation failed. See $report" }
$row.samples.PSObject.Properties.Value |
    Where-Object { $_.initial -gt 1000 -and $_.closest -lt 250 -and $_.target_acquired }
Copy-Item -LiteralPath $report -Destination (Join-Path $saved "phase${NavigationPhase}_navigation.json")
