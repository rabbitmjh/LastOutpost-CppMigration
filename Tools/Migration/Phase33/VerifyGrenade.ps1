param([switch] $Baseline, [switch] $Phase39)

$ErrorActionPreference = 'Stop'
$root = (Resolve-Path -LiteralPath (Join-Path $PSScriptRoot '../../..')).Path
$project = Join-Path $root 'DefenceSurvival.uproject'
$probe = (Join-Path $PSScriptRoot 'VerifyGrenade.py').Replace('\', '/')
$report = Join-Path $root 'Saved/phase33_grenade.json'
$log = Join-Path $root 'Saved/Logs/Phase33Grenade.log'
$editor = 'C:/Program Files/Epic Games/UE_5.8/Engine/Binaries/Win64/UnrealEditor.exe'
$options = '"{0}" /Game/Maps/GameMap -unattended -NullRHI -NoSound -EnablePlugins=PythonScriptPlugin -ExecutePythonScript="{1}" -abslog="{2}"' -f $project,$probe,$log
if ($Phase39) { $options += ' -OutpostPhase39' }
$started = [DateTime]::UtcNow
$process = Start-Process -FilePath $editor -ArgumentList $options -WindowStyle Hidden -PassThru
if (!$process.WaitForExit(110000)) { Stop-Process -Id $process.Id; throw "Grenade probe timed out. See $log" }
if ($process.ExitCode -or (Get-Item -LiteralPath $report).LastWriteTimeUtc -lt $started) {
    throw "Grenade probe did not produce a fresh report. See $log"
}
$row = Get-Content -LiteralPath $report -Raw | ConvertFrom-Json
if ($row.error) { throw $row.error }
if ($Baseline) {
    Copy-Item -LiteralPath $report -Destination (Join-Path $root 'Saved/phase33_grenade_before.json')
}
$first = $row.samples[0]
$rise = ($row.samples | ForEach-Object { $_.location[2] } | Measure-Object -Maximum).Maximum - $first.location[2]
$impactError = if ($row.first_impact -and $row.preview_location) {
    [Math]::Sqrt(
        [Math]::Pow($row.first_impact[0] - $row.preview_location[0], 2) +
        [Math]::Pow($row.first_impact[1] - $row.preview_location[1], 2) +
        [Math]::Pow($row.first_impact[2] - $row.preview_location[2], 2))
}
if (!$Baseline) {
    $predicted = $row.preview_velocity
    $horizontalError = [Math]::Sqrt([Math]::Pow($first.velocity[0] - $predicted[0], 2) +
        [Math]::Pow($first.velocity[1] - $predicted[1], 2))
    $airborne = @($row.samples | Where-Object { $_.t -lt $row.impact_time })
    $descending = @($airborne | Where-Object { $_.velocity[2] -lt -50 })
    $gravity = if ($airborne.Count -ge 2) {
        ($airborne[-1].velocity[2] - $first.velocity[2]) / ($airborne[-1].t - $first.t)
    }
    if ($row.stock_before - $row.stock_after -ne 1 -or $row.flight_seconds -lt 2.3 -or
        $row.flight_seconds -gt 2.7 -or $row.root_physics -or $row.speed_limit -ne 0 -or
        $predicted[2] -lt 200 -or $first.velocity[2] -lt 200 -or $horizontalError -gt 15 -or
        $rise -lt 30 -or !$descending.Count -or !$gravity -or [Math]::Abs($gravity + 980) -gt 120 -or
        !$row.preview_impact -or $null -eq $impactError -or $impactError -gt 45) {
        throw "Grenade arc, first impact, fuse or stock check failed. See $report"
    }
}
[pscustomobject]@{
    PreviewVelocity = $row.preview_velocity -join ', '
    FirstVelocity = $row.samples[0].velocity -join ', '
    GravityScale = $row.gravity_scale
    SpeedLimit = $row.speed_limit
    InitialSpeed = $row.initial_speed
    Root = $row.root_class
    SimulatesPhysics = $row.root_physics
    Radius = $row.root_radius
    Rise = $rise
    ImpactError = $impactError
    FlightSeconds = $row.flight_seconds
    StockBefore = $row.stock_before
    StockAfter = $row.stock_after
}
