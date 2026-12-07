param(
    [string] $Audit = 'Saved/blueprint_audit.tsv',
    [string] $Baseline = 'Docs/Migration/Phase23DeletionInventory.csv',
    [string] $ApplyLog = 'Saved/Logs/Phase25Remove.log',
    [string] $Output
)
$ErrorActionPreference = 'Stop'
$summary = (Select-String -LiteralPath $ApplyLog -Pattern 'Phase25 done: (\d+) removed, (\d+) held' | Select-Object -Last 1).Matches
if (!$summary) { throw 'No saved cleanup result found.' }
$before = @(Import-Csv -LiteralPath $Baseline)
$candidates = @($before | Where-Object Disposition -eq 'NativeReplacementCandidate')
if ($candidates.Count -ne 38) { throw 'Expected the 38 Phase 23 candidates.' }
$rows = @(Import-Csv -LiteralPath $Audit -Delimiter "`t")
$identities = @($rows | Where-Object Kind -eq 'NodeIdentity')
if (!$identities.Count) { throw 'Missing UE node identity rows.' }
$results = foreach ($node in $candidates) {
    $present = $identities | Where-Object {
        $_.Asset -eq $node.Asset -and $_.Graph -eq $node.Graph -and $_.NodeClass -eq $node.Node
    }
    $node | Select-Object Asset,Graph,Node,Class,Label,@{Name='Result'; Expression={
        if ($present) { 'Held' } else { 'Removed' }
    }}
}
$removedCount = @($results | Where-Object Result -eq 'Removed').Count
if ($removedCount -ne [int]$summary[0].Groups[1].Value) { throw "Audit found $removedCount removed nodes, which differs from the commandlet." }
& "$PSScriptRoot/../Phase24/Verify-Phase24Inventory.ps1" -Audit $Audit -Before $Baseline | Out-Null
if ($Output) { $results | Export-Csv -LiteralPath $Output -NoTypeInformation -Encoding utf8NoBOM }
[pscustomobject]@{ RemovedCandidates = $removedCount; HeldCandidates = $candidates.Count - $removedCount }
