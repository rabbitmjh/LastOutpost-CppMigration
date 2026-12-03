param([ValidateSet(22, 32, 33, 37, 38, 39, 40)] [int] $Phase = 22)

$ErrorActionPreference = 'Stop'
$root = (Resolve-Path -LiteralPath (Join-Path $PSScriptRoot '../../..')).Path
$engine = 'C:/Program Files/Epic Games/UE_5.8/Engine'
$project = (Get-ChildItem -LiteralPath $root -Filter '*.uproject' -File).FullName
$saved = Join-Path $root 'Saved'
$archive = Get-Content -LiteralPath (Join-Path $saved "phase${Phase}_archive.txt")
$release = Join-Path $archive 'Windows/DefenceSurvival/Binaries/Win64/DefenceSurvival-Win64-Shipping.exe'
$probe = Join-Path (Split-Path -Parent $release) 'DefenceSurvival-FlowProbe.exe'
$projectBinary = Join-Path $root 'Binaries/Win64/DefenceSurvival-Win64-Shipping.exe'
$module = Join-Path $root 'Source/DefenceSurvival/Private/DefenceSurvival.cpp'
$instrumentation = Join-Path $PSScriptRoot 'PackagedFlowProbe.cpp'
$hash = (Get-FileHash -LiteralPath $release).Hash
$originalModule = [IO.File]::ReadAllBytes($module)
$buildLog = Join-Path $saved "Logs/Phase${Phase}ProbeBuild.log"

try {
    [IO.File]::WriteAllBytes($module, [IO.File]::ReadAllBytes($instrumentation))
    $dotnet = Join-Path $engine 'Binaries/ThirdParty/DotNet/10.0/win-x64/dotnet.exe'
    $buildTool = Join-Path $engine 'Binaries/DotNET/UnrealBuildTool/UnrealBuildTool.dll'
    & $dotnet $buildTool DefenceSurvival Win64 Shipping "-Project=$project" -WaitMutex -NoUBA "-Log=$buildLog" *> (Join-Path $saved "Logs/Phase${Phase}ProbeBuildStdout.log")
    if ($LASTEXITCODE) { throw "Probe build failed. See $buildLog" }
    Copy-Item -LiteralPath $projectBinary -Destination $probe
}
finally {
    [IO.File]::WriteAllBytes($module, $originalModule)
    Copy-Item -LiteralPath $release -Destination $projectBinary -Force
}

$report = Join-Path $saved "phase${Phase}_packaged_flow.txt"
$userDir = Join-Path $saved "Phase${Phase}FlowProbeUser"
New-Item -ItemType Directory -Path $userDir -Force | Out-Null
if (Test-Path -LiteralPath $report) { Clear-Content -LiteralPath $report }
$arguments = '-NullRHI -unattended -NoSplash -NoSound -UserDir="{0}" -OutpostFlowReport="{1}"' -f $userDir,$report
if ($Phase -ge 32) { $arguments += ' -OutpostVerifyMouse' }
if ($Phase -ge 38) { $arguments += ' -OutpostVerifyAim' }
try {
    $process = Start-Process -FilePath $probe -WorkingDirectory (Split-Path -Parent $probe) -ArgumentList $arguments -WindowStyle Hidden -PassThru
    if (!$process.WaitForExit(130000)) { Stop-Process -Id $process.Id; throw 'Shipping flow timed out.' }
    Get-Content -LiteralPath $report
    if ($process.ExitCode -or (Get-Content -LiteralPath $report -Tail 1) -ne 'PASS') {
        throw "Shipping flow probe failed ($($process.ExitCode))."
    }
    if ($Phase -ge 33) {
        $grenadeReport = Join-Path $saved "phase${Phase}_packaged_grenade.txt"
        if (Test-Path -LiteralPath $grenadeReport) { Clear-Content -LiteralPath $grenadeReport }
        $grenadeArguments = '-NullRHI -unattended -NoSplash -NoSound -UserDir="{0}" -OutpostFlowReport="{1}" -OutpostVerifyGrenade' -f $userDir,$grenadeReport
        $process = Start-Process -FilePath $probe -WorkingDirectory (Split-Path -Parent $probe) -ArgumentList $grenadeArguments -WindowStyle Hidden -PassThru
        if (!$process.WaitForExit(125000)) { Stop-Process -Id $process.Id; throw 'Shipping grenade probe timed out.' }
        Get-Content -LiteralPath $grenadeReport
        if ($process.ExitCode -or (Get-Content -LiteralPath $grenadeReport -Tail 1) -ne 'PASS') {
            throw "Shipping grenade probe failed ($($process.ExitCode))."
        }
    }
    if ($Phase -ge 40) {
        $pauseReport = Join-Path $saved "phase${Phase}_packaged_pause.txt"
        if (Test-Path -LiteralPath $pauseReport) { Clear-Content -LiteralPath $pauseReport }
        $pauseArguments = '-NullRHI -unattended -NoSplash -NoSound -UserDir="{0}" -OutpostFlowReport="{1}" -OutpostVerifyPause' -f $userDir,$pauseReport
        $process = Start-Process -FilePath $probe -WorkingDirectory (Split-Path -Parent $probe) -ArgumentList $pauseArguments -WindowStyle Hidden -PassThru
        if (!$process.WaitForExit(125000)) { Stop-Process -Id $process.Id; throw 'Shipping pause probe timed out.' }
        Get-Content -LiteralPath $pauseReport
        if ($process.ExitCode -or (Get-Content -LiteralPath $pauseReport -Tail 1) -ne 'PASS') {
            throw "Shipping pause probe failed ($($process.ExitCode))."
        }
    }
}
finally {
    Move-Item -LiteralPath $probe -Destination (Join-Path $saved "Phase${Phase}PackagedFlowProbe.exe") -Force
    if ((Get-FileHash -LiteralPath $release).Hash -ne $hash) { throw 'Release executable hash changed.' }
}
