param(
    [switch] $Apply,
    [ValidateSet('Weapon','Footsteps','Support','WidgetFlow','CombatAnimation','LevelFlow','LegacyWave','ActorFlow','BehaviorCallbacks')]
    [string[]] $Scope = @('Weapon','Footsteps','Support')
)
$ErrorActionPreference = 'Stop'
$root = (Resolve-Path -LiteralPath (Join-Path $PSScriptRoot '../../..')).Path
$project = (Get-ChildItem -LiteralPath $root -Filter '*.uproject' -File).FullName
$editor = 'C:/Program Files/Epic Games/UE_5.8/Engine/Binaries/Win64/UnrealEditor-Cmd.exe'
$cases = @{
    Weapon = @('Content/Blueprints/weapons/BP_BaseWeapon.uasset')
    Footsteps = @('Content/Blueprints/Player/BP_Character.uasset')
    Support = @('Content/Blueprints/weapons/Grenade/BP_Grenade.uasset', 'Content/Blueprints/AirStrike/BP_AirStrike.uasset')
    WidgetFlow = @('Content/Blueprints/UI/WBP_UI.uasset', 'Content/Blueprints/UI/WBP_HPBar.uasset',
        'Content/Blueprints/UI/StartMap/WBP_StartMap.uasset', 'Content/Blueprints/UI/StartMap/WBP_StartHowTo.uasset',
        'Content/Blueprints/UI/WinEndMap/WBP_WinEndMap.uasset', 'Content/Blueprints/UI/LostEndMap/WBP_LostEndMap.uasset',
        'Content/Framework/PC_MyController.uasset')
    CombatAnimation = @('Content/Animation/Drone/ABP_Drone.uasset',
        'Content/Animation/Monsters/Lizard/Dragonide/ABP_Dragonide.uasset',
        'Content/Animation/Monsters/Skeleton/ABP_Skeleton.uasset',
        'Content/Animation/Player/ABP_PlayerCharacter.uasset', 'Content/Animation/Player/Unarmed/ABP_Unarmed_Player.uasset')
    LevelFlow = @('Content/Maps/GameMap.umap','Content/Maps/StartMap.umap','Content/Maps/WinEndMap.umap','Content/Maps/LostEndMap.umap')
    LegacyWave = @('Content/Blueprints/Wave/BP_WaveManager.uasset')
    ActorFlow = @('Content/Blueprints/Drone/AIC_Drone.uasset','Content/Blueprints/Drone/BP_Drone.uasset',
        'Content/Blueprints/Monsters/AIC_Monster.uasset','Content/Blueprints/Monsters/BP_MonsterBase.uasset',
        'Content/Blueprints/Monsters/Skeleton/BP_Skeleton.uasset',
        'Content/Blueprints/Monsters/Lizard/Dragonide/BP_Dragonide.uasset',
        'Content/Blueprints/Monsters/Lizard/Dragonide/BP_Dragonide_Weapon.uasset')
    BehaviorCallbacks = @('Content/Blueprints/Drone/BTService_FindTarget_Drone.uasset',
        'Content/Blueprints/Drone/BTT_AutoAttack.uasset','Content/Blueprints/Drone/BTT_FlyToTarget.uasset',
        'Content/Blueprints/Monsters/BTService_FindTarget_Monster.uasset','Content/Blueprints/Monsters/BTTask_Attack.uasset')
}
if ($Apply) {
    $backup = Join-Path $root ('Saved/Phase19-20Backup-' + [Guid]::NewGuid().ToString('N'))
    New-Item -Path $backup -ItemType Directory | Out-Null
    foreach ($name in $Scope) {
        foreach ($entry in $cases[$name]) {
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
    foreach ($name in $Scope) {
        $log = Join-Path $root "Saved/Logs/Phase19-20-$name-$pass.log"
        $options = '"{0}" -run=OutpostScoreGraph -{1} -{2} -unattended -NullRHI -NoSound -EnablePlugins=AudioModulation -abslog="{3}"' -f $project,$name,$pass,$log
        $process = Start-Process -FilePath $editor -ArgumentList $options -WindowStyle Hidden -PassThru
        if (!$process.WaitForExit(110000)) { Stop-Process -Id $process.Id; throw "Timed out: $name $pass" }
        if ($process.ExitCode) { throw "Failed: $name $pass, see $log" }
        Select-String -LiteralPath $log -SimpleMatch 'Disconnect ', 'Success -' | ForEach-Object Line
    }
}
