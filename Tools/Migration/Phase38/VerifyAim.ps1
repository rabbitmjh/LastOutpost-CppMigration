param([switch] $Baseline)
$ErrorActionPreference = 'Stop'
$root = (Resolve-Path (Join-Path $PSScriptRoot '../../..')).Path
$project = Join-Path $root 'DefenceSurvival.uproject'
$probe = (Join-Path $PSScriptRoot 'VerifyAim.py').Replace('\','/')
$report = Join-Path $root 'Saved/phase38_aim.json'
$log = Join-Path $root 'Saved/Logs/Phase38Aim.log'
$editor = 'C:/Program Files/Epic Games/UE_5.8/Engine/Binaries/Win64/UnrealEditor.exe'
$argsLine = '"{0}" /Game/Maps/GameMap -unattended -NullRHI -NoSound -EnablePlugins=PythonScriptPlugin -ExecutePythonScript="{1}" -abslog="{2}"' -f $project,$probe,$log
$start = [DateTime]::UtcNow
$process = Start-Process -FilePath $editor -ArgumentList $argsLine -WindowStyle Hidden -PassThru
if (!$process.WaitForExit(110000)) { Stop-Process -Id $process.Id; throw 'Aim test timed out.' }
if ($process.ExitCode -or !(Test-Path $report) -or (Get-Item $report).LastWriteTimeUtc -lt $start) {
    throw "Aim test did not write a fresh result. See $log"
}
$row = Get-Content -LiteralPath $report -Raw | ConvertFrom-Json
if (!$row.passed -or $row.rows.Count -ne 3) { throw "Aim test failed. $($row.error)" }
if ($Baseline) {
    Copy-Item -LiteralPath $report -Destination (Join-Path $root 'Saved/phase38_aim_before.json')
} else {
    $failed = @($row.rows | Where-Object { $_.scope_error_degrees -gt 0.5 -or $_.look_change_degrees -lt 4 -or $_.target_damage -le 0 -or
        $_.hip_rotation_error -gt 0.1 -or !$_.camera_uses_control_rotation -or !$_.hip_uses_control_rotation })
    if ($failed.Count) { throw "ADS axis, reticle hit or hip camera regression. See $report" }
}
$row.rows | Select-Object weapon, scope_error_degrees, look_change_degrees, target_damage, camera_uses_control_rotation, hip_uses_control_rotation
