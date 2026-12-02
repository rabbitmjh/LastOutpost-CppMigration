param(
    [string] $Audit = 'Saved/blueprint_audit.tsv',
    [string] $Output = 'Docs/Migration/Phase17BlueprintCoverage.csv'
)
$ErrorActionPreference = 'Stop'
$rows = Import-Csv -LiteralPath $Audit -Delimiter "`t"
$kinds = @('Graph','Entry','Function','ExecEdge','DataEdge','PureCall','Binding','Delegate','Notify')
$inventory = @($rows | Group-Object Asset | ForEach-Object {
    $kindCounts = @{}
    foreach ($bucket in $_.Group | Group-Object Kind) { $kindCounts[$bucket.Name] = $bucket.Count }
    $category = $_.Group | Where-Object Kind -Match 'Blueprint$|^RegistryOnly$|^UnreadMap$' | Select-Object -First 1
    if (!$category -and !$kindCounts.Notify) { return }
    $line = [ordered]@{
        Asset = $_.Name
        Kind = if ($category) { $category.Kind } else { 'NotifyOwner' }
        Parent = if ($category) { $category.Detail } else { '' }
    }
    foreach ($kind in $kinds) { $line[$kind] = [int] $kindCounts[$kind] }
    [pscustomobject] $line
})
if (!$inventory -or !($inventory | Where-Object DataEdge -GT 0)) { throw 'Incomplete audit output, including connected data pins.' }
$inventory | Export-Csv -LiteralPath $Output -NoTypeInformation -Encoding utf8NoBOM
$rows | Group-Object Kind | Select-Object Count,Name
