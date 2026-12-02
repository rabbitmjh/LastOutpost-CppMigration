$ErrorActionPreference = 'Stop'
$root = (Resolve-Path -LiteralPath (Join-Path $PSScriptRoot '../../..')).Path
$project = (Get-ChildItem -LiteralPath $root -Filter '*.uproject' -File).FullName
$map = Join-Path $root 'Content/Maps/GameMap.umap'
$backup = Join-Path $root ('Saved/GameMap-before-navigation-' + [Guid]::NewGuid().ToString('N') + '.umap')
Copy-Item -LiteralPath $map -Destination $backup
if ((Get-FileHash -LiteralPath $map).Hash -ne (Get-FileHash -LiteralPath $backup).Hash) {
    throw 'GameMap backup hash mismatch.'
}
Write-Output "Verified GameMap backup: $backup"
$log = Join-Path $root 'Saved/Logs/Phase21RebuildNavigation.log'
$arguments = '"{0}" -run=ResavePackages -Package=/Game/Maps/GameMap -BuildNavigationData -ini:Engine:[/Script/NavigationSystem.NavigationSystemV1]:bWaitForAsyncLoadingBeforeBuildingNavigationAutomatically=False -Unattended -NullRHI -NoSound -NoP4 -EnablePlugins=AudioModulation -abslog="{1}"' -f $project,$log
$editor = 'C:/Program Files/Epic Games/UE_5.8/Engine/Binaries/Win64/UnrealEditor-Cmd.exe'
$process = Start-Process -FilePath $editor -ArgumentList $arguments -WindowStyle Hidden -PassThru
if (!$process.WaitForExit(210000)) {
    Stop-Process -Id $process.Id
    throw "Navigation rebuild timed out. See $log"
}
if ($process.ExitCode -or !(Select-String -LiteralPath $log -SimpleMatch 'Building navigation data for /Game/Maps/GameMap' -Quiet)) {
    throw "Navigation rebuild failed ($($process.ExitCode)). See $log"
}
if ((Get-FileHash -LiteralPath $map).Hash -eq (Get-FileHash -LiteralPath $backup).Hash) {
    throw "Navigation rebuild did not update the map. See $log"
}
