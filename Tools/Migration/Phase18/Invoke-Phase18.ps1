param(
    [ValidateSet('DryRun','ApplyMigration','Verify')]
    [string] $Mode = 'DryRun',
    [string] $Engine = 'C:/Program Files/Epic Games/UE_5.8/Engine'
)
$ErrorActionPreference = 'Stop'
$root = (Resolve-Path -LiteralPath (Join-Path $PSScriptRoot '../../..')).Path
$project = (Get-ChildItem -LiteralPath $root -Filter '*.uproject' -File).FullName
$editor = Join-Path $Engine 'Binaries/Win64/UnrealEditor.exe'
$logs = Join-Path $root 'Saved/Logs'
$log = Join-Path $logs "Phase18-$Mode.log"
$startedAt = [DateTime]::UtcNow

if ($Mode -eq 'Verify') {
    $script = Join-Path $PSScriptRoot 'VerifyPlayer.py'
    $arguments = '"{0}" /Game/Maps/GameMap -unattended -NullRHI -NoSound -NoSplash -EnablePlugins=PythonScriptPlugin,AudioModulation -ExecutePythonScript="{1}" -abslog="{2}"' -f $project,$script,$log
}
else {
    if ($Mode -eq 'ApplyMigration') {
        $backup = Join-Path $root ('Saved/Phase18Backup-' + [Guid]::NewGuid().ToString('N'))
        New-Item -Path $backup -ItemType Directory | Out-Null
        $assets = @('Content/Blueprints/Player/BP_Character.uasset',
            'Content/Inputs/Touch/UI_Thumbstick.uasset','Content/Inputs/Touch/UI_TouchSimple.uasset')
        foreach ($asset in $assets) {
            $source = Join-Path $root $asset
            $copy = Join-Path $backup (Split-Path -Leaf $asset)
            Copy-Item -LiteralPath $source -Destination $copy
            if ((Get-FileHash -LiteralPath $source).Hash -ne (Get-FileHash -LiteralPath $copy).Hash) {
                throw "Backup hash mismatch: $asset"
            }
        }
        Write-Output "Verified Blueprint backup: $backup"
    }

    $editor = Join-Path $Engine 'Binaries/Win64/UnrealEditor-Cmd.exe'
    $arguments = '"{0}" -run=OutpostScoreGraph -{1} -unattended -NullRHI -NoSound -EnablePlugins=AudioModulation -abslog="{2}"' -f $project,$Mode,$log
}

$process = Start-Process -FilePath $editor -ArgumentList $arguments -WindowStyle Hidden -PassThru
if (!$process.WaitForExit(150000)) {
    Stop-Process -Id $process.Id
    throw "Timed out. See $log"
}
if ($process.ExitCode) { throw "Unreal exited with $($process.ExitCode). See $log" }
if ($Mode -eq 'Verify') {
    $report = Join-Path $root 'Saved/phase18_pie.jsonl'
    if ((Get-Item -LiteralPath $report).LastWriteTimeUtc -lt $startedAt) {
        throw 'PIE did not produce a fresh report.'
    }
    $rows = @(Get-Content -LiteralPath $report | ForEach-Object { ConvertFrom-Json $_ })
    Get-Content -LiteralPath $report
    if (($rows | Where-Object case -eq 'error') -or $rows[-1].case -ne 'done') { throw 'PIE validation did not pass.' }
}
