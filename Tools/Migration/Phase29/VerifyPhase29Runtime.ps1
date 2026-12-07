param([switch] $SkipNavigation)

$ErrorActionPreference = 'Stop'
$root = (Resolve-Path -LiteralPath (Join-Path $PSScriptRoot '../../..')).Path
$saved = Join-Path $root 'Saved'
$project = Join-Path $root 'DefenceSurvival.uproject'
$editor = 'C:/Program Files/Epic Games/UE_5.8/Engine/Binaries/Win64/UnrealEditor.exe'

if (!$SkipNavigation) {
    & "$root/Tools/Migration/Phase27/VerifyPhase27Runtime.ps1" -NavigationOnly -NavigationPhase 29
}
& "$root/Tools/Migration/Phase24/Verify-Phase24Wave.ps1"
& "$root/Tools/Migration/Phase28/VerifyPhase28Runtime.ps1"
& "$root/Tools/Migration/Phase25/Verify-Phase25Runtime.ps1" -ReticleOnly

if ((Get-Content -LiteralPath (Join-Path $saved 'phase16_mode.txt') -Raw).Trim() -ne 'native') {
    throw 'The support probe must use the native runtime.'
}
$probe = (Join-Path $saved 'phase16_support.py').Replace('\', '/')
$report = Join-Path $saved 'phase16_input_native.jsonl'
$log = Join-Path $saved 'Logs/Phase29Support.log'
$prior = if (Test-Path -LiteralPath $report) { @(Get-Content -LiteralPath $report).Count } else { 0 }
$options = '"{0}" /Game/Maps/GameMap -unattended -NullRHI -NoSound -EnablePlugins=PythonScriptPlugin,AudioModulation -ExecutePythonScript="{1}" -abslog="{2}"' -f $project,$probe,$log
$process = Start-Process -FilePath $editor -ArgumentList $options -WindowStyle Hidden -PassThru
if (!$process.WaitForExit(100000)) { Stop-Process -Id $process.Id; throw "Support probe timed out. See $log" }
$fresh = @(Get-Content -LiteralPath $report | Select-Object -Skip $prior)
$rows = @($fresh | ConvertFrom-Json)
if ($process.ExitCode -or $rows.Count -ne 9 -or @($rows | Where-Object error).Count -or
    !$rows[0].targeting -or $rows[0].actors.preview -ne 1 -or $rows[1].targeting -or $rows[1].actors.preview -ne 0 -or
    $rows[3].actors.strike -ne 1 -or $rows[3].strikes -ne 1 -or ($rows[-1].bomb_indices -join ',') -ne '1,2,3,4,5') {
    throw "Air strike preview, cancellation or execution regressed. See $log"
}
$fresh | Set-Content -LiteralPath (Join-Path $saved 'phase29_support.jsonl') -Encoding utf8NoBOM
Write-Output 'Air strike preview, cancellation and five explosions passed.'
