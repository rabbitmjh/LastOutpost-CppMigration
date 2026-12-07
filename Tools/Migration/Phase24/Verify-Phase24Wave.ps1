param([string] $Engine = 'C:/Program Files/Epic Games/UE_5.8/Engine')
$ErrorActionPreference = 'Stop'
$root = (Resolve-Path -LiteralPath (Join-Path $PSScriptRoot '../../..')).Path
$project = (Get-ChildItem -LiteralPath $root -Filter '*.uproject' -File).FullName
$saved = Join-Path $root 'Saved'
$probe = Join-Path $saved 'phase16_flow.py'
$report = Join-Path $saved 'phase16_flow.jsonl'
$prior = if (Test-Path -LiteralPath $report) { (Get-Content -LiteralPath $report | Measure-Object -Line).Lines } else { 0 }
$log = Join-Path $saved 'Logs/Phase24Flow.log'
$options = '"{0}" /Game/Maps/StartMap -unattended -NullRHI -NoSound -EnablePlugins=PythonScriptPlugin,AudioModulation -ExecutePythonScript="{1}" -abslog="{2}"' -f $project,$probe,$log
$editor = Join-Path $Engine 'Binaries/Win64/UnrealEditor.exe'
$x = Start-Process -FilePath $editor -ArgumentList $options -WindowStyle Hidden -PassThru
if (!$x.WaitForExit(160000)) { Stop-Process -Id $x.Id; throw "Wave probe timed out. See $log" }
$rows = @(Get-Content -LiteralPath $report | Select-Object -Skip $prior | ForEach-Object { ConvertFrom-Json $_ })
$wins = @($rows | Where-Object event -eq 'win')
$summary = @($wins) + @($rows | Where-Object event -in 'loss','restart_spawn')
$summary | ConvertTo-Json -Depth 8
if ($x.ExitCode -or ($rows | Where-Object error) -or $wins.Count -ne 2 -or
    'loss' -notin $summary.event -or 'restart_spawn' -notin $summary.event) { throw "Wave probe failed. See $log" }
foreach ($win in $wins) {
    $expectedCounts = @(8,14,22,32,45)
    for ($i = 0; $i -lt $expectedCounts.Count; ++$i) {
        $wave = $win.counts.PSObject.Properties[[string]($i + 1)].Value
        if (($wave.PSObject.Properties.Value | Measure-Object -Sum).Sum -ne $expectedCounts[$i]) {
            throw "Unexpected spawn count in wave $($i + 1), variant $($win.variant)"
        }
    }
}
