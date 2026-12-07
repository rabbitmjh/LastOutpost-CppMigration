param(
    [string] $Audit = 'Saved/blueprint_audit.tsv',
    [string] $ShippingSeed = 'Saved/phase22_cooked.txt',
    [string] $Output = 'Docs/Migration/Phase23DeletionInventory.csv',
    [string] $RegistryOutput = 'Docs/Migration/Phase23RegistryInventory.csv'
)
$ErrorActionPreference = 'Stop'
$rows = @(Import-Csv -LiteralPath $Audit -Delimiter "`t")
$shipping = [Collections.Generic.HashSet[string]]::new([StringComparer]::OrdinalIgnoreCase)
foreach ($package in Get-Content -LiteralPath $ShippingSeed) { [void] $shipping.Add($package) }
$assets = @($rows | Where-Object Kind -eq 'RegistryAsset')
$nodes = @($rows | Where-Object Kind -eq 'NodeIdentity')
if (!$assets.Count -or !$nodes.Count) { throw 'Run the updated Blueprint audit first.' }
$refs = $rows | Where-Object Kind -eq 'Referencer' | Group-Object Asset -AsHashTable -AsString
$assets | Sort-Object Asset,NodeClass -Unique | ForEach-Object {
    [pscustomobject]@{
        Asset = $_.Asset
        Kind = $_.NodeClass
        InShipping = $shipping.Contains($_.Asset)
        Scope = $_.Detail
        OutsideReferencers = ($refs[$_.Asset] | Where-Object NodeClass -eq 'OutsideClosure' |
            Select-Object -ExpandProperty Detail -Unique) -join '; '
    }
} | Export-Csv -LiteralPath $RegistryOutput -NoTypeInformation -Encoding utf8NoBOM
$animOwners = @($rows | Where-Object Kind -eq 'AnimBlueprint' | Select-Object -ExpandProperty Asset)
$labels = @($rows | Where-Object Kind -eq 'Node')
if ($labels.Count -ne $nodes.Count) { throw 'Node rows and identity rows disagree.' }

$inventory = for ($index = 0; $index -lt $nodes.Count; $index++) {
    $node = $nodes[$index]
    $label = $labels[$index]
    if ($node.Asset -ne $label.Asset -or $node.Graph -ne $label.Graph -or $node.Detail -ne $label.NodeClass) {
        throw "Node mismatch at row $index."
    }
    $asset = $node.Asset
    $graph = $node.Graph
    $id = $node.NodeClass
    $disposition = 'ReferenceReview'
    $reason = 'Resolve node-level callers and generated references before deleting.'
    if ($asset -match '/AnimModifiers/') {
        $disposition = 'EditorToolReview'
        $reason = 'Check animation authoring and baked results before replacing or retiring.'
    } elseif ($asset -match '/_ExternalAsset/' -and !$shipping.Contains($asset)) {
        $disposition = 'OutsideShippingHold'
        $reason = 'Check editor and demo consumers before deleting.'
    } elseif ($asset -match '/BP_Character$' -and $node.Detail -eq 'K2Node_Timeline') {
        $disposition = 'MigrateFirst'
        $reason = 'Native crouch code reads generated crouch and stand components and arm track values.'
    } elseif ($asset -match '/BP_MonsterBase$|/BP_WaveManager$' -and $label.Detail -match 'On Monster Died|OnMonsterDied') {
        $disposition = 'MigrateFirst'
        $reason = 'Trace Blueprint subscribers before removing the legacy broadcast and binding.'
    } elseif ($asset -match '/BP_Character$' -and $node.Detail -eq 'K2Node_EnhancedInputAction') {
        $disposition = 'NativeReplacementCandidate'
        $reason = 'Input moved to SetupPlayerInputComponent. Confirm no linked triggers or external consumers at deletion.'
    } elseif ($asset -match '/BP_BaseWeapon$|/BP_WaveManager$' -and $label.Detail -match '(?:^|::)(Shooting|SetDamageShoot|ImpactFX|addPhysics|MonsterHitNiagara|StartWave|NextWave|SpawnOneMonster|OnMonsterDead)$') {
        $disposition = 'NativeReplacementCandidate'
        $reason = 'Previously disconnected entry or old caller. Validate this node and its links before removal.'
    }
    if ($asset -in $animOwners -and $graph -ne 'EventGraph') {
        $disposition = 'PreserveAnimation'
        $reason = 'Retain the AnimGraph, transitions, state graphs, and any animation helper graphs.'
    }
    [pscustomobject]@{
        Asset = $asset
        Graph = $graph
        Node = $id
        Class = $node.Detail
        Label = $label.Detail
        InShipping = $shipping.Contains($asset)
        Disposition = $disposition
        Reason = $reason
    }
}
$candidates = $inventory | Where-Object Disposition -in 'MigrateFirst','NativeReplacementCandidate'
if ($candidates | Group-Object Asset,Graph,Node | Where-Object Count -gt 1) {
    throw 'Deletion candidates must have unique asset, graph, and node coordinates.'
}
$inventory | Export-Csv -LiteralPath $Output -NoTypeInformation -Encoding utf8NoBOM
