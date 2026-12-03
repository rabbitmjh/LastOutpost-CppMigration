param(
    [string] $Output,
    [string] $AfterAudit = 'Saved/blueprint_audit.tsv',
    [switch] $Phase26,
    [switch] $Phase27,
    [switch] $Phase28,
    [switch] $Phase29,
    [switch] $Phase30
)
$ErrorActionPreference = 'Stop'
if (!$Output) {
    $Output = if ($Phase26) { 'Docs/Migration/Phase26Results.csv' } elseif ($Phase27) { 'Docs/Migration/Phase27Results.csv' } elseif ($Phase28) { 'Docs/Migration/Phase28Results.csv' } elseif ($Phase29) { 'Docs/Migration/Phase29Results.csv' } elseif ($Phase30) { 'Docs/Migration/Phase30Results.csv' } else { 'Docs/Migration/EventGraphBatchResults.csv' }
}
$planPath = if ($Phase26) { 'Saved/phase26_plan.tsv' } elseif ($Phase27) { 'Saved/phase27_plan.tsv' } elseif ($Phase28) { 'Saved/phase28_plan.tsv' } elseif ($Phase29) { 'Saved/phase29_plan.tsv' } elseif ($Phase30) { 'Saved/phase30_plan.tsv' } else { 'Saved/eventgraph_batch_plan.tsv' }
$beforePath = if ($Phase26) { 'Saved/phase26_before.tsv' } elseif ($Phase27) { 'Saved/phase27_before.tsv' } elseif ($Phase28) { 'Saved/phase28_before.tsv' } elseif ($Phase29) { 'Saved/phase29_before.tsv' } elseif ($Phase30) { 'Saved/phase30_before.tsv' } else { 'Saved/eventgraph_batch_before.tsv' }
$plan = Import-Csv $planPath -Delimiter "`t" -Header Package,Extension,Before,After
$before = Import-Csv $beforePath -Delimiter "`t"
$after = Import-Csv $AfterAudit -Delimiter "`t"
$beforeCounts = $before | Where-Object { $_.Kind -eq 'Graph' -and $_.Graph -eq 'EventGraph' } | Group-Object Asset -AsHashTable -AsString
$afterCounts = $after | Where-Object { $_.Kind -eq 'Graph' -and $_.Graph -eq 'EventGraph' } | Group-Object Asset -AsHashTable -AsString
$results = foreach ($entry in $plan) {
    if ($beforeCounts[$entry.Package].Detail -ne $entry.Before -or $afterCounts[$entry.Package].Detail -ne $entry.After) {
        throw "EventGraph count mismatch for $($entry.Package)"
    }
    [pscustomobject]@{
        Asset = $entry.Package
        Before = [int]$entry.Before
        After = [int]$entry.After
        Removed = [int]$entry.Before - [int]$entry.After
    }
}
$changed = @($results.Asset)
$graphKinds = @('NodeIdentity','Node','ExecEdge','DataEdge','Graph','Notify')
$weaponChildren = @('/Game/Blueprints/weapons/BP_Pistol_Lyra','/Game/Blueprints/weapons/BP_Rifle_M4A1',
    '/Game/Blueprints/weapons/BP_Shotgun_Lyra')
$protect = {
    param($Rows)
    $Rows | Where-Object { $_.Kind -in $graphKinds -and ($_.Graph -ne 'EventGraph' -or $_.Asset -notin $changed) } |
        ForEach-Object {
            $label = $_.Detail
            # The same child node resolves to AActor after the empty BP override is removed.
            if (!$Phase26 -and !$Phase27 -and !$Phase28 -and !$Phase29 -and !$Phase30 -and $_.Asset -in $weaponChildren -and $_.Kind -eq 'Node' -and $_.Graph -eq 'EventGraph' -and
                $_.NodeClass -eq 'K2Node_CallParentFunction' -and $label -in @(
                    '/Game/Blueprints/weapons/BP_BaseWeapon.SKEL_BP_BaseWeapon_C::ReceiveBeginPlay',
                    '/Script/Engine.Actor::ReceiveBeginPlay')) {
                $label = 'ReceiveBeginPlay'
            }
            "$($_.Asset)|$($_.Kind)|$($_.Graph)|$($_.NodeClass)|$label"
        } | Sort-Object
}
$protectedBefore = @(& $protect $before)
$protectedAfter = @(& $protect $after)
$difference = if ($protectedBefore.Count -and $protectedAfter.Count) { Compare-Object $protectedBefore $protectedAfter }
if (!$protectedBefore.Count -or !$protectedAfter.Count -or $difference) {
    $detail = ($difference | Select-Object -First 8 | ForEach-Object { "$($_.SideIndicator) $($_.InputObject)" }) -join [Environment]::NewLine
    throw ("A protected graph or animation notify changed." + [Environment]::NewLine + $detail)
}
$results | Export-Csv -LiteralPath $Output -NoTypeInformation -Encoding utf8NoBOM
[pscustomobject]@{ Assets = @($results).Count; Removed = ($results | Measure-Object Removed -Sum).Sum }
