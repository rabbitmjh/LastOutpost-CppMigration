param([ValidateSet(26, 27, 30, 35)] [int] $Phase = 26, [switch] $CombatOnly)

$ErrorActionPreference = 'Stop'
$root = (Resolve-Path -LiteralPath (Join-Path $PSScriptRoot '../../..')).Path
$saved = Join-Path $root 'Saved'
$project = (Get-ChildItem -LiteralPath $root -Filter '*.uproject' -File).FullName
$editor = 'C:/Program Files/Epic Games/UE_5.8/Engine/Binaries/Win64/UnrealEditor.exe'

function Invoke-CombatProbe([string] $Name) {
    $probe = Join-Path $saved "phase16_$Name.py"
    if ($Phase -in 30, 35 -and $Name -eq 'drone') {
        $body = [IO.File]::ReadAllText($probe).Replace('"DroneAttack"', '"AttackNativeTarget"')
        $probe = Join-Path $saved "phase${Phase}_drone_probe.py"
        [IO.File]::WriteAllText($probe, $body)
    }
    if ($Phase -in 30, 35 -and $Name -eq 'monster') {
        $body = [IO.File]::ReadAllText($probe).Replace("            monster.call_method(`"Attack`",args=(`"None`",))", '')
        $body = $body.Replace('            observed=observed or bool(brain and brain.is_running() and prop(monster,"TargetActor")==p)', @'
            acquired=bool(brain and brain.is_running() and prop(monster,"TargetActor")==p)
            if acquired and not observed:
                monster.call_method("StartNativeAttack",args=("None",))
            observed=observed or acquired
'@)
        $body = $body.Replace('now-start>3.5', 'now-start>6')
        $probe = Join-Path $saved "phase${Phase}_monster_probe.py"
        [IO.File]::WriteAllText($probe, $body)
    }
    $probe = $probe.Replace('\', '/')
    $report = Join-Path $saved "phase16_${Name}_native.jsonl"
    $log = Join-Path $saved "Logs/Phase${Phase}_$Name.log"
    $before = if (Test-Path -LiteralPath $report) { @(Get-Content -LiteralPath $report).Count } else { 0 }
    $options = '"{0}" /Game/Maps/GameMap -unattended -NullRHI -NoSound -EnablePlugins=PythonScriptPlugin,AudioModulation -ExecutePythonScript="{1}" -abslog="{2}"' -f $project,$probe,$log
    $process = Start-Process -FilePath $editor -ArgumentList $options -WindowStyle Hidden -PassThru
    if (!$process.WaitForExit(120000)) { Stop-Process -Id $process.Id; throw "Phase $Phase $Name probe timed out." }
    if ($process.ExitCode) { throw "Phase $Phase $Name probe failed. See $log" }
    $fresh = @(Get-Content -LiteralPath $report | Select-Object -Skip $before)
    $rows = @($fresh | ConvertFrom-Json)
    if (!$rows.Count -or @($rows | Where-Object error).Count) { throw "Phase $Phase $Name probe returned no usable results. See $report" }
    $fresh | Set-Content -LiteralPath (Join-Path $saved "phase${Phase}_$Name.jsonl") -Encoding utf8NoBOM
    $rows
}

if ((Get-Content -LiteralPath (Join-Path $saved 'phase16_mode.txt') -Raw).Trim() -ne 'native') {
    throw 'The combat probes must use the native runtime.'
}
if (!$CombatOnly) { & "$root/Tools/Migration/Phase25/Verify-Phase25Runtime.ps1" }

$monsters = @(Invoke-CombatProbe 'monster')
$attacks = @($monsters | Where-Object { $null -ne $_.attack_damage })
$returns = @($monsters | Where-Object returned)
if (!$monsters[-1].done -or ($attacks.attack_damage -join ',') -ne '5,10,15' -or
    @($returns | Where-Object { $_.returned.hidden -and !$_.reused.hidden -and $_.reused.hp -gt 0 }).Count -ne 3) {
    throw 'Monster hit, death or pool reuse checks failed.'
}
$drone = @(Invoke-CombatProbe 'drone')
if ($drone.Count -ne 1 -or !$drone[0].behavior_running -or !$drone[0].moved -or !$drone[0].entered -or
    !$drone[0].exited -or $drone[0].hp_after -ne 490) {
    throw 'Drone follow, fire or overlap checks failed.'
}
Write-Output "Phase $Phase monster and drone combat checks passed."
