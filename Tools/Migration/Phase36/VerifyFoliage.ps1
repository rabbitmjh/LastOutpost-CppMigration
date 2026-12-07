$ErrorActionPreference = 'Stop'
$root = (Resolve-Path -LiteralPath (Join-Path $PSScriptRoot '../../..')).Path
$project = Join-Path $root 'DefenceSurvival.uproject'
$probe = (Join-Path $PSScriptRoot 'VerifyFoliage.py').Replace('\', '/')
$saved = Join-Path $root 'Saved'
$report = Join-Path $saved 'phase36_foliage.json'
$log = Join-Path $saved 'Logs/Phase36Foliage.log'
$screenshot = Join-Path $saved 'Phase36_GameMap.png'
if (Test-Path -LiteralPath $screenshot) { Remove-Item -LiteralPath $screenshot }
$editor = 'C:/Program Files/Epic Games/UE_5.8/Engine/Binaries/Win64/UnrealEditor.exe'
$options = '"{0}" /Game/Maps/GameMap -unattended -RenderOffscreen -NoSound -EnablePlugins=PythonScriptPlugin -ExecutePythonScript="{1}" -abslog="{2}"' -f $project,$probe,$log
$started = [DateTime]::UtcNow
$process = Start-Process -FilePath $editor -ArgumentList $options -WindowStyle Hidden -PassThru
if (!$process.WaitForExit(145000)) { Stop-Process -Id $process.Id; throw "Foliage probe timed out. See $log" }
if ($process.ExitCode -or (Get-Item -LiteralPath $report).LastWriteTimeUtc -lt $started) {
    throw "No fresh foliage result. See $log"
}
$row = Get-Content -LiteralPath $report -Raw | ConvertFrom-Json
if ($row.error) { throw $row.error }
$row.foliage | Format-Table
$row.landscape | ConvertTo-Json -Compress
"Screenshot: $($row.screenshot)"
if (!$row.foliage.Count -or @($row.foliage | Where-Object { $_.samples -ne $_.nonzero_locations }).Count -or
    @($row.landscape.PSObject.Properties).Count -ne 2 -or @($row.landscape.PSObject.Properties | Where-Object { !$_.Value }).Count) {
    throw "Foliage instance placement or warned landscape collision check failed. See $report."
}
