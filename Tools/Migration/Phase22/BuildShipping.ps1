$ErrorActionPreference = 'Stop'
$root = (Resolve-Path -LiteralPath (Join-Path $PSScriptRoot '../../..')).Path
$project = (Get-ChildItem -LiteralPath $root -Filter '*.uproject' -File).FullName
$engine = 'C:/Program Files/Epic Games/UE_5.8/Engine'
$archive = Join-Path $root ('Packaging/LastOutpost-Cpp-Win64-Phase22-' + (Get-Date -Format yyyyMMdd-HHmmss))
$log = Join-Path $root 'Saved/Logs/Phase22UAT.log'
$maps = @('StartMap','GameMap','WinEndMap','LostEndMap')
$mapArgument = ($maps | ForEach-Object { "/Game/Maps/$_" }) -join '+'
$options = @('BuildCookRun', "-project=$project", '-noP4', '-unattended', '-utf8output',
    '-platform=Win64', '-clientconfig=Shipping', '-build', '-cook', "-map=$mapArgument", '-stage',
    '-package', '-pak', '-iostore', '-compressed', '-distribution', '-archive', "-archivedirectory=$archive")
& "$engine/Build/BatchFiles/RunUAT.bat" @options *> $log
if ($LASTEXITCODE) { throw "Win64 Shipping packaging failed ($LASTEXITCODE). See $log" }

$staged = Join-Path $archive 'Windows'
$container = Join-Path $staged 'DefenceSurvival/Content/Paks/DefenceSurvival-Windows.utoc'
$manifest = Join-Path $root 'Saved/phase22_iostore.csv'
$ioLog = Join-Path $root 'Saved/Logs/Phase22IoStore.log'
& "$engine/Binaries/Win64/UnrealPak.exe" "-ListContainer=$container" "-csv=$manifest" *> $ioLog
if ($LASTEXITCODE) { throw "Reading the new IoStore failed. See $ioLog" }
$packages = @(Import-Csv -LiteralPath $manifest | ForEach-Object {
    if ($_.Filename -match '/DefenceSurvival/Content/(.+)\.(?:uasset|umap)$') { "/Game/$($Matches[1])" }
} | Sort-Object -Unique)
foreach ($map in $maps) {
    if ("/Game/Maps/$map" -notin $packages) { throw "Shipping container is missing $map" }
}
$packages | Set-Content -LiteralPath (Join-Path $root 'Saved/phase22_cooked.txt') -Encoding utf8NoBOM

$binary = Join-Path $staged 'DefenceSurvival/Binaries/Win64/DefenceSurvival-Win64-Shipping.exe'
$results = foreach ($map in $maps) {
    $launch = @{
        FilePath = $binary
        WorkingDirectory = Split-Path -Parent $binary
        ArgumentList = "/Game/Maps/$map -unattended -NullRHI -NoSound -NoSplash"
        WindowStyle = 'Hidden'
        PassThru = $true
    }
    $process = Start-Process @launch
    try {
        if ($process.WaitForExit(12000)) { throw "$map exited early with $($process.ExitCode)" }
        [pscustomobject]@{ Map = $map; AliveAfterSeconds = 12 }
    }
    finally {
        if (!$process.HasExited) { Stop-Process -Id $process.Id }
    }
}
$results | Export-Csv -LiteralPath (Join-Path $root 'Saved/phase22_shipping_smoke.csv') -NoTypeInformation -Encoding utf8NoBOM
$archive | Set-Content -LiteralPath (Join-Path $root 'Saved/phase22_archive.txt') -Encoding utf8NoBOM
$results
Write-Output "Archive: $archive"
