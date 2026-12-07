param([switch] $Phase26, [switch] $Phase27, [switch] $Phase28, [switch] $Phase29, [switch] $Phase30, [switch] $Phase35)
$ErrorActionPreference = 'Stop'
$root = (Resolve-Path -LiteralPath (Join-Path $PSScriptRoot '../../..')).Path
$saved = Join-Path $root 'Saved'
$project = (Get-ChildItem -LiteralPath $root -Filter '*.uproject' -File).FullName
$dryLog = Join-Path $saved 'Logs/BlueprintAudit.log'
if (!(Select-String -LiteralPath $dryLog -SimpleMatch 'BatchGraph done:' -Quiet)) { throw 'Batch dry run required.' }
$planName = if ($Phase26) { 'phase26_plan.tsv' } elseif ($Phase27) { 'phase27_plan.tsv' } elseif ($Phase28) { 'phase28_plan.tsv' } elseif ($Phase29) { 'phase29_plan.tsv' } elseif ($Phase30) { 'phase30_plan.tsv' } elseif ($Phase35) { 'phase35_plan.tsv' } else { 'eventgraph_batch_plan.tsv' }
$beforeName = if ($Phase26) { 'phase26_before.tsv' } elseif ($Phase27) { 'phase27_before.tsv' } elseif ($Phase28) { 'phase28_before.tsv' } elseif ($Phase29) { 'phase29_before.tsv' } elseif ($Phase30) { 'phase30_before.tsv' } elseif ($Phase35) { 'phase35_before.tsv' } else { 'eventgraph_batch_before.tsv' }
$plan = @(Import-Csv -LiteralPath (Join-Path $saved $planName) -Delimiter "`t" -Header Package,Extension,Before,After)
$scope = @('/Game/Blueprints/AirStrike/BP_AirStrike','/Game/Blueprints/Wave/BP_WaveManager',
    '/Game/Blueprints/weapons/BP_BaseWeapon','/Game/Blueprints/weapons/Grenade/BP_Grenade')
if ($Phase26) {
    $scope = (Import-Csv -LiteralPath (Join-Path $root 'Docs/Migration/EventGraphBatchDryRun.csv')) |
        Where-Object { $_.Result -eq 'SaveDeferred' -and $_.Asset -match '^/Game/(Animation/|M4A1/Animations/|Weapons/.*/Animations/)' }
    $scope = @($scope.Asset)
    if ($scope.Count -ne 8 -or @($plan | Where-Object { $_.After -ne '0' }).Count -or
        ($plan | Measure-Object Before -Sum).Sum -ne 208) {
        throw 'Phase 26 must remove exactly the 208 audited Animation Blueprint EventGraph nodes.'
    }
}
if ($Phase27 -or $Phase28 -or $Phase29) {
    $packagePattern = if ($Phase27) { '^/Game/Blueprints/(Monsters/|Drone/|ObjectPool/BP_MonsterPool$)' }
        elseif ($Phase28) { '^/Game/(Blueprints/UI/|Framework/|Inputs/Touch/)' }
        else { '^/Game/(Maps/(GameMap|LostEndMap|StartMap|WinEndMap)|Blueprints/(AirStrike/BP_AirStrikePreview|Lights/BP_FloodLight|Wave/BP_MonsterSpawnPoint|weapons/BP_(Pistol_Lyra|Rifle_M4A1|Shotgun_Lyra)))$' }
    $expectedAssets = if ($Phase27) { 14 } elseif ($Phase28) { 13 } else { 10 }
    $scope = (Import-Csv -LiteralPath (Join-Path $root 'Docs/Migration/EventGraphBatchDryRun.csv')) |
        Where-Object { $_.Result -eq 'SaveDeferred' -and $_.Asset -match $packagePattern }
    $expected = $scope | ForEach-Object { "$($_.Asset)|$($_.Before)|$($_.After)" }
    $actual = $plan | ForEach-Object { "$($_.Package)|$($_.Before)|$($_.After)" }
    if (@($scope).Count -ne $expectedAssets -or (Compare-Object $expected $actual)) {
        throw 'The plan must match the audited EventGraph changes for the selected phase.'
    }
    $scope = @($scope.Asset)
}
if ($Phase30) {
    $expected = @(
        '/Game/Blueprints/Drone/BP_Drone|10|0'
        '/Game/Blueprints/Monsters/BP_MonsterBase|26|25'
        '/Game/Blueprints/Player/BP_Character|55|25'
        '/Game/Blueprints/UI/WBP_UI|41|0'
        '/Game/Blueprints/weapons/BP_BaseWeapon|14|2'
    )
    $actual = @($plan | ForEach-Object { "$($_.Package)|$($_.Before)|$($_.After)" })
    if ($actual.Count -ne $expected.Count -or (Compare-Object $expected $actual)) {
        throw 'Phase 30 plan differs from the reviewed EventGraph removals.'
    }
    $scope = @($plan.Package | Sort-Object -Unique)
}
if ($Phase35) {
    $expected = @('/Game/Blueprints/Monsters/BP_MonsterBase|25|22', '/Game/Blueprints/Player/BP_Character|25|23')
    $actual = @($plan | ForEach-Object { "$($_.Package)|$($_.Before)|$($_.After)" })
    if ($actual.Count -ne $expected.Count -or (Compare-Object $expected $actual)) {
        throw 'Phase 35 plan differs from the two reviewed EventGraph branches.'
    }
    $scope = @($plan.Package | Sort-Object -Unique)
}
if ($plan.Count -ne $scope.Count -or (Compare-Object ($plan.Package | Sort-Object) ($scope | Sort-Object))) {
    throw 'The dry run does not match the selected Blueprint packages.'
}
$backup = Join-Path $saved ('EventGraphBatchBackup-' + [Guid]::NewGuid().ToString('N'))
foreach ($entry in $plan) {
    $extension = if ($Phase29 -and $entry.Package.StartsWith('/Game/Maps/')) { 'umap' } else { 'uasset' }
    if ($entry.Extension -ne $extension) { throw "Unexpected package type for $($entry.Package)." }
    $relative = $entry.Package.Substring(6) + '.' + $entry.Extension
    $original = Join-Path (Join-Path $root 'Content') $relative
    $copy = Join-Path $backup $relative
    New-Item -Path (Split-Path -Parent $copy) -ItemType Directory -Force | Out-Null
    Copy-Item -LiteralPath $original -Destination $copy
    if ((Get-FileHash -LiteralPath $original).Hash -ne (Get-FileHash -LiteralPath $copy).Hash) {
        throw "Backup hash mismatch: $relative"
    }
}
Copy-Item -LiteralPath (Join-Path $saved 'blueprint_audit.tsv') -Destination (Join-Path $saved $beforeName)
Write-Output "SHA-256 verified for $($plan.Count) assets. Backup $backup."
$log = Join-Path $saved 'Logs/EventGraphBatchSave.log'
$options = '"{0}" -run=OutpostScoreGraph -SaveEventGraphBatch -unattended -NullRHI -NoSound -EnablePlugins=AudioModulation -abslog="{1}"' -f $project,$log
if ($Phase26) { $options += " -Phase26" }
if ($Phase27) { $options += " -Phase27" }
if ($Phase28) { $options += " -Phase28" }
if ($Phase29) { $options += " -Phase29" }
if ($Phase30) { $options += " -Phase30" }
if ($Phase35) { $options += " -Phase35" }
$editor = 'C:/Program Files/Epic Games/UE_5.8/Engine/Binaries/Win64/UnrealEditor-Cmd.exe'
$x = Start-Process -FilePath $editor -ArgumentList $options -WindowStyle Hidden -PassThru
if (!$x.WaitForExit(210000)) { Stop-Process -Id $x.Id; throw "Batch timed out. See $log" }
if ($x.ExitCode -or !(Select-String -LiteralPath $log -SimpleMatch 'BatchGraph done:' -Quiet)) { throw "Batch failed ($($x.ExitCode)). See $log" }
Select-String -LiteralPath $log -SimpleMatch 'BatchGraph done:', 'Success -' | ForEach-Object Line
if ($Phase29) {
    $layoutLog = Join-Path $saved 'Logs/Phase29WorldLayout.log'
    $options = $options.Replace('-SaveEventGraphBatch', '-VerifyWorldLayout').Replace($log, $layoutLog)
    $x = Start-Process -FilePath $editor -ArgumentList $options -WindowStyle Hidden -PassThru
    if (!$x.WaitForExit(120000)) { Stop-Process -Id $x.Id; throw "World layout check timed out. See $layoutLog" }
    if ($x.ExitCode -or !(Select-String -LiteralPath $layoutLog -SimpleMatch 'world layout matches after reload.' -Quiet)) {
        throw "World layout check failed ($($x.ExitCode)). See $layoutLog"
    }
    Select-String -LiteralPath $layoutLog -SimpleMatch 'world layout matches after reload.' | ForEach-Object Line
}
