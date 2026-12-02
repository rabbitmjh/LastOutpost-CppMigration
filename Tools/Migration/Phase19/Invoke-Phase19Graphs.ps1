param([switch] $Apply)
$ErrorActionPreference = 'Stop'
$root = (Resolve-Path -LiteralPath (Join-Path $PSScriptRoot '../../..')).Path
$project = (Get-ChildItem -LiteralPath $root -Filter '*.uproject' -File).FullName
$editor = 'C:/Program Files/Epic Games/UE_5.8/Engine/Binaries/Win64/UnrealEditor-Cmd.exe'
$cases = @{
    Weapon = @('Content/Blueprints/weapons/BP_BaseWeapon.uasset')
    Footsteps = @('Content/Blueprints/Player/BP_Character.uasset')
    Support = @('Content/Blueprints/weapons/Grenade/BP_Grenade.uasset', 'Content/Blueprints/AirStrike/BP_AirStrike.uasset')
}
if ($Apply) {
    $backup = Join-Path $root ('Saved/Phase19-20Backup-' + [Guid]::NewGuid().ToString('N'))
    New-Item -Path $backup -ItemType Directory | Out-Null
    foreach ($asset in $cases.Values) {
        foreach ($entry in $asset) {
            $source = Join-Path $root $entry
            $copy = Join-Path $backup (Split-Path -Leaf $entry)
            Copy-Item -LiteralPath $source -Destination $copy
            if ((Get-FileHash -LiteralPath $source).Hash -ne (Get-FileHash -LiteralPath $copy).Hash) {
                throw "Blueprint backup hash mismatch: $entry"
            }
        }
    }
    Write-Output "Verified Blueprint backup: $backup"
}
foreach ($pass in @('DryRun') + $(if ($Apply) { 'ApplyMigration' })) {
    foreach ($name in @('Weapon', 'Footsteps', 'Support')) {
        $log = Join-Path $root "Saved/Logs/Phase19-20-$name-$pass.log"
        $options = '"{0}" -run=OutpostScoreGraph -{1} -{2} -unattended -NullRHI -NoSound -EnablePlugins=AudioModulation -abslog="{3}"' -f $project,$name,$pass,$log
        $process = Start-Process -FilePath $editor -ArgumentList $options -WindowStyle Hidden -PassThru
        if (!$process.WaitForExit(110000)) { Stop-Process -Id $process.Id; throw "Timed out: $name $pass" }
        if ($process.ExitCode) { throw "Failed: $name $pass, see $log" }
        Select-String -LiteralPath $log -SimpleMatch 'Disconnect ', 'Success -' | ForEach-Object Line
    }
}
