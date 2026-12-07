param(
    [Parameter(Mandatory)] [string] $PackageSeed,
    [string] $Engine = 'C:/Program Files/Epic Games/UE_5.8/Engine',
    [string] $CommandletSource = $PSScriptRoot,
    [ValidateSet('Audit', 'Inspect', 'DryRun')] [string] $Mode = 'Audit',
    [switch] $Phase26,
    [switch] $Phase27,
    [switch] $Phase28,
    [switch] $Phase29,
    [switch] $Phase30,
    [switch] $Phase31,
    [switch] $Phase35,
    [switch] $VerifyWorldLayout
)
$ErrorActionPreference = 'Stop'
$seed = (Resolve-Path -LiteralPath $PackageSeed).Path
$projectRoot = (Resolve-Path -LiteralPath (Join-Path $PSScriptRoot '../../..')).Path
$module = Join-Path $projectRoot 'Source/DefenceSurvival'
$rules = Join-Path $module 'DefenceSurvival.Build.cs'
$project = (Get-ChildItem -LiteralPath $projectRoot -Filter '*.uproject' -File).FullName
$saved = Join-Path $projectRoot 'Saved'
$input = Join-Path $saved 'audit_package_seed.txt'
$output = Join-Path $saved 'blueprint_audit.tsv'
$logDir = Join-Path $saved 'Logs'
$log = Join-Path $logDir 'BlueprintAudit.log'
$temporary = @('OutpostScoreGraphCommandlet.cpp', 'OutpostScoreGraphCommandlet.h') |
    ForEach-Object { Join-Path $module "Private/$_" }
if ($temporary | Where-Object { Test-Path -LiteralPath $_ }) {
    throw 'Commandlet source already exists in the project module.'
}
$original = [IO.File]::ReadAllBytes($rules)
try {
    New-Item -Path $logDir -ItemType Directory -Force | Out-Null
    if ($seed -ne $input) { Copy-Item -LiteralPath $seed -Destination $input -Force }
    foreach ($path in $temporary) {
        Copy-Item -LiteralPath (Join-Path $CommandletSource (Split-Path -Leaf $path)) -Destination $path
        # Alternate commandlets share an object filename. A copied source may predate that object.
        (Get-Item -LiteralPath $path).LastWriteTimeUtc = [DateTime]::UtcNow
    }
    $rulesText = [IO.File]::ReadAllText($rules)
    if (!$rulesText.Contains('        PCHUsage')) { throw 'Could not identify the Build.cs insertion point.' }
    $editorDependencies = '        PrivateDependencyModuleNames.AddRange(new[] { "UnrealEd", "BlueprintGraph", "AssetRegistry", "UMGEditor" });'
    [IO.File]::WriteAllText($rules, $rulesText.Replace('        PCHUsage', "$editorDependencies`r`n        PCHUsage"))
    $dotnet = Get-ChildItem -LiteralPath (Join-Path $Engine 'Binaries/ThirdParty/DotNet') -Filter dotnet.exe -Recurse |
        Where-Object { $_.Directory.Name -eq 'win-x64' } | Sort-Object FullName -Descending | Select-Object -First 1
    if (!$dotnet) { throw 'Engine .NET runtime not found.' }
    $buildTool = Join-Path $Engine 'Binaries/DotNET/UnrealBuildTool/UnrealBuildTool.dll'
    & $dotnet.FullName $buildTool DefenceSurvivalEditor Win64 Development "-Project=$project" -WaitMutex -NoUBA "-Log=$logDir/BlueprintAuditBuild.log"
    if ($LASTEXITCODE) { throw "Editor build failed ($LASTEXITCODE)." }
    if ($Mode -eq 'Audit' -and (Test-Path -LiteralPath $output)) { Remove-Item -LiteralPath $output }
    $arguments = '"{0}" -run=OutpostScoreGraph -unattended -NullRHI -NoSound -EnablePlugins=AudioModulation -abslog="{1}"' -f $project,$log
    if ($Mode -ne 'Audit') { $arguments += " -$Mode" }
    if ($Phase26) { $arguments += " -Phase26" }
    if ($Phase27) { $arguments += " -Phase27" }
    if ($Phase28) { $arguments += " -Phase28" }
    if ($Phase29) { $arguments += " -Phase29" }
    if ($VerifyWorldLayout) { $arguments += " -VerifyWorldLayout" }
    if ($Phase30) { $arguments += " -Phase30" }
    if ($Phase31) { $arguments += " -Phase31" }
    if ($Phase35) { $arguments += " -Phase35" }
    $process = Start-Process -FilePath (Join-Path $Engine 'Binaries/Win64/UnrealEditor-Cmd.exe') -ArgumentList $arguments -WindowStyle Hidden -PassThru
    $process.WaitForExit()
    if ($process.ExitCode -or ($Mode -eq 'Audit' -and !(Test-Path -LiteralPath $output))) { throw "Blueprint audit failed ($($process.ExitCode)). See $log." }
    if ($Mode -eq 'Audit') { Get-Item -LiteralPath $output }
}
finally {
    [IO.File]::WriteAllBytes($rules, $original)
    foreach ($path in $temporary) {
        if (Test-Path -LiteralPath $path) { Remove-Item -LiteralPath $path }
    }
}
