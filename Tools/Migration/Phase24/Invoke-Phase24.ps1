param(
    [Parameter(Mandatory)]
    [ValidateSet('InstallCurves', 'DryRemove', 'Remove')]
    [string] $Mode,
    [string] $Engine = 'C:/Program Files/Epic Games/UE_5.8/Engine'
)
$ErrorActionPreference = 'Stop'
$root = (Resolve-Path -LiteralPath (Join-Path $PSScriptRoot '../../..')).Path
$saved = Join-Path $root 'Saved'
$project = (Get-ChildItem -LiteralPath $root -Filter '*.uproject' -File).FullName
$log = Join-Path $saved "Logs/Phase24-$Mode.log"
$playerAsset = 'Content/Blueprints/Player/BP_Character.uasset'
if ($Mode -ne 'DryRemove') {
    $backup = Join-Path $saved ('Phase24Backup-' + [Guid]::NewGuid().ToString('N'))
    New-Item -Path $backup -ItemType Directory | Out-Null
    $assets = @($playerAsset)
    if ($Mode -eq 'Remove') {
        $assets += 'Content/Blueprints/Monsters/BP_MonsterBase.uasset','Content/Blueprints/Wave/BP_WaveManager.uasset'
    }
    foreach ($asset in $assets) {
        $original = Join-Path $root $asset
        $copy = Join-Path $backup (Split-Path -Leaf $asset)
        Copy-Item -LiteralPath $original -Destination $copy
        if ((Get-FileHash -LiteralPath $original).Hash -ne (Get-FileHash -LiteralPath $copy).Hash) {
            throw "Backup hash mismatch for $asset"
        }
    }
    Write-Output "Verified backup $backup"
}
$options = '"{0}" -run=OutpostScoreGraph -unattended -NullRHI -NoSound -EnablePlugins=AudioModulation -abslog="{1}"' -f $project,$log
if ($Mode -ne 'InstallCurves') { $options += ' -Phase24Remove' }
if ($Mode -ne 'DryRemove') { $options += ' -Phase24Save' }
$editor = Join-Path $Engine 'Binaries/Win64/UnrealEditor-Cmd.exe'
$x = Start-Process -FilePath $editor -ArgumentList $options -WindowStyle Hidden -PassThru
if (!$x.WaitForExit(150000)) { Stop-Process -Id $x.Id; throw "Phase 24 commandlet timed out. See $log" }
if ($x.ExitCode) { throw "Phase 24 commandlet exited $($x.ExitCode). See $log" }
$proof = if ($Mode -eq 'InstallCurves') { 'Phase24 curve StandHeight:' } else { 'Phase24 removed BP_MonsterBase.OnMonsterDied signature' }
if (!(Select-String -LiteralPath $log -SimpleMatch $proof -Quiet)) { throw "Phase 24 result marker not found. See $log" }
Select-String -LiteralPath $log -SimpleMatch 'Phase24 ', 'Success -' | ForEach-Object Line
