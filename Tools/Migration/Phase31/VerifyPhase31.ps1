param(
    [string] $Audit = 'Saved/blueprint_audit.tsv',
    [string] $Before = 'Saved/phase31_before.tsv',
    [string] $AnimationBefore = 'Saved/phase26_before.tsv'
)
$ErrorActionPreference = 'Stop'
$rows = @(Import-Csv -LiteralPath $Audit -Delimiter "`t")
$previous = @(Import-Csv -LiteralPath $Before -Delimiter "`t")
$animationBaseline = @(Import-Csv -LiteralPath $AnimationBefore -Delimiter "`t")
$packagePaths = @($rows | Where-Object Kind -eq 'Package' | Select-Object -ExpandProperty Asset)
if (!$packagePaths.Count -or !@($rows | Where-Object Kind -eq 'ResolvedCall').Count) {
    throw 'Run the Unreal audit with -Phase31 before comparing results.'
}
$identityFields = @('Graph','NodeIdentity','Node','ExecEdge','DataEdge','Notify','Binding')
$signature = {
    param($InputRows)
    @($InputRows | ForEach-Object { "$($_.Asset)|$($_.Kind)|$($_.Graph)|$($_.NodeClass)|$($_.Detail)" } | Sort-Object)
}
$beforeGraph = & $signature ($previous | Where-Object { $_.Kind -in $identityFields })
$afterGraph = & $signature ($rows | Where-Object { $_.Kind -in $identityFields })
if (!$beforeGraph.Count -or (Compare-Object $beforeGraph $afterGraph)) {
    throw 'Graph, binding or Notify evidence differs from the Phase 30 saved packages.'
}

$animBlueprints = @($animationBaseline | Where-Object Kind -eq 'AnimBlueprint' | Select-Object -ExpandProperty Asset)
$animationRows = {
    param($InputRows)
    $InputRows | Where-Object {
        ($_.Kind -eq 'Notify' -and $_.Asset -in $packagePaths) -or
        ($_.Asset -in $animBlueprints -and $_.Graph -ne 'EventGraph' -and $_.Kind -in $identityFields)
    }
}
$beforeAnimation = & $signature (& $animationRows $animationBaseline)
$afterAnimation = & $signature (& $animationRows $rows)
if (!$beforeAnimation.Count -or (Compare-Object $beforeAnimation $afterAnimation)) {
    throw 'A preserved animation graph or Notify changed since before Phase 26.'
}
& "$PSScriptRoot/../Phase24/Verify-Phase24Inventory.ps1" -Audit $Audit

$eventGraphs = @($rows | Where-Object { $_.Kind -eq 'Graph' -and $_.Graph -eq 'EventGraph' -and
    $_.Asset -notmatch '/(_ExternalAsset|AnimModifiers)/' })
$remaining = @($eventGraphs | Where-Object { [int]$_.Detail -gt 0 })
$unresolved = @($rows | Where-Object Kind -eq 'UnresolvedCall')
$unresolvedEvents = @($unresolved | Where-Object { $_.Asset -in $eventGraphs.Asset -and $_.Graph -eq 'EventGraph' })
if ($unresolvedEvents.Count) {
    $unresolvedEvents | Format-Table Asset,Graph,NodeClass,Detail
    throw 'Project EventGraphs contain unresolved function call nodes.'
}
[pscustomobject]@{
    RuntimeSeedClosurePackages = $packagePaths.Count
    ProjectEventGraphs = $eventGraphs.Count
    NonEmptyProjectEventGraphs = $remaining.Count
    ProjectEventGraphNodes = ($remaining | Measure-Object -Property Detail -Sum).Sum
    UnresolvedProjectEventGraphCalls = $unresolvedEvents.Count
    UnresolvedCallsInAllAuditedGraphs = $unresolved.Count
}
