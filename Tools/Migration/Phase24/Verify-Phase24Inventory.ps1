param(
    [string] $Audit = 'Saved/blueprint_audit.tsv',
    [string] $Before = 'Docs/Migration/Phase23DeletionInventory.csv'
)
$ErrorActionPreference = 'Stop'
$baseline = @(Import-Csv -LiteralPath $Before)
$rows = @(Import-Csv -LiteralPath $Audit -Delimiter "`t")
$identities = @($rows | Where-Object Kind -eq 'NodeIdentity')
if (!$identities.Count) { throw 'Missing UE node identity rows.' }
$target = @($baseline | Where-Object Disposition -eq 'MigrateFirst')
if ($target.Count -ne 6) { throw 'Phase 23 baseline did not identify six nodes.' }
foreach ($node in $target) {
    if ($identities | Where-Object {
        $_.Asset -eq $node.Asset -and $_.Graph -eq $node.Graph -and $_.NodeClass -eq $node.Node
    }) { throw "An obsolete node remains: $($node.Asset) $($node.Node)" }
}
$animBlueprints = @($rows | Where-Object Kind -eq 'AnimBlueprint' | Select-Object -ExpandProperty Asset)
$beforeRows = @($baseline | Where-Object Disposition -eq 'PreserveAnimation' |
    ForEach-Object { "$($_.Asset)|$($_.Graph)|$($_.Node)|$($_.Class)" } | Sort-Object)
$afterRows = @($identities | Where-Object { $_.Asset -in $animBlueprints -and $_.Graph -ne 'EventGraph' } |
    ForEach-Object { "$($_.Asset)|$($_.Graph)|$($_.NodeClass)|$($_.Detail)" } | Sort-Object)
if (!$beforeRows.Count -or (Compare-Object -ReferenceObject $beforeRows -DifferenceObject $afterRows)) {
    throw 'An Animation Blueprint graph identity changed.'
}
[pscustomobject]@{ RemovedNodes = $target.Count; PreservedAnimationNodes = $afterRows.Count }
