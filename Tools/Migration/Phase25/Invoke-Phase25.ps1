param([string] $Engine = 'C:/Program Files/Epic Games/UE_5.8/Engine')
$ErrorActionPreference = 'Stop'
$root = (Resolve-Path -LiteralPath (Join-Path $PSScriptRoot '../../..')).Path
$saved = Join-Path $root 'Saved'
$project = (Get-ChildItem -LiteralPath $root -Filter '*.uproject' -File).FullName
$dryRun = Join-Path $saved 'Logs/BlueprintAudit.log'
if (!(Select-String -LiteralPath $dryRun -SimpleMatch 'Phase25 done:' -Quiet)) { throw 'Run the Phase 25 dry run first.' }
$backup = Join-Path $saved ('Phase25Backup-' + [Guid]::NewGuid().ToString('N'))
New-Item -Path $backup -ItemType Directory | Out-Null
foreach ($path in @('Content/Blueprints/Player/BP_Character.uasset',
    'Content/Blueprints/Wave/BP_WaveManager.uasset', 'Content/Blueprints/weapons/BP_BaseWeapon.uasset')) {
    $original = Join-Path $root $path
    $copy = Join-Path $backup (Split-Path -Leaf $path)
    Copy-Item -LiteralPath $original -Destination $copy
    if ((Get-FileHash -LiteralPath $original).Hash -ne (Get-FileHash -LiteralPath $copy).Hash) {
        throw "Backup hash mismatch for $path"
    }
}
Copy-Item -LiteralPath $dryRun -Destination (Join-Path $saved 'Logs/Phase25DryRun.log')
Write-Output "Verified backup: $backup"
$log = Join-Path $saved 'Logs/Phase25Remove.log'
$arguments = '"{0}" -run=OutpostScoreGraph -Phase25Save -unattended -NullRHI -NoSound -EnablePlugins=AudioModulation -abslog="{1}"' -f $project,$log
$editor = Join-Path $Engine 'Binaries/Win64/UnrealEditor-Cmd.exe'
$process = Start-Process -FilePath $editor -ArgumentList $arguments -WindowStyle Hidden -PassThru
if (!$process.WaitForExit(150000)) { Stop-Process -Id $process.Id; throw "Cleanup timed out. See $log" }
if ($process.ExitCode -or !(Select-String -LiteralPath $log -SimpleMatch 'Phase25 done:' -Quiet)) {
    throw "Phase 25 cleanup failed ($($process.ExitCode)). See $log."
}
Select-String -LiteralPath $log -SimpleMatch 'Phase25 done:', 'Success -' | ForEach-Object Line
