$ErrorActionPreference = 'Stop'
$root = (Resolve-Path -LiteralPath (Join-Path $PSScriptRoot '../../..')).Path
$project = Join-Path $root 'DefenceSurvival.uproject'
$saved = Join-Path $root 'Saved'
$probe = (Join-Path $root 'Tools/Migration/Phase21/VerifyAudio.py').Replace('\', '/')
$report = Join-Path $saved 'phase32_audio.json'
$log = Join-Path $saved 'Logs/Phase32Audio.log'
$editor = 'C:/Program Files/Epic Games/UE_5.8/Engine/Binaries/Win64/UnrealEditor.exe'
$options = '"{0}" /Game/Maps/GameMap -unattended -RenderOffscreen -OutpostPhase32Audio -ExecCmds="au.DisableAppVolume 1" -ini:EditorPerProjectUserSettings:[/Script/UnrealEd.LevelEditorPlaySettings]:EnableGameSound=True -EnablePlugins=PythonScriptPlugin,AudioModulation -ExecutePythonScript="{1}" -abslog="{2}"' -f $project,$probe,$log
$started = [DateTime]::UtcNow
$process = Start-Process -FilePath $editor -ArgumentList $options -WindowStyle Hidden -PassThru
if (!$process.WaitForExit(210000)) { Stop-Process -Id $process.Id; throw "Audio probe timed out. See $log" }
$device = @(Select-String -LiteralPath $log -Pattern 'LogAudioMixer:.*Using Audio (Hardware )?Device' | ForEach-Object Line)
$device
if ($process.ExitCode -or !(Test-Path -LiteralPath $report) -or (Get-Item -LiteralPath $report).LastWriteTimeUtc -lt $started) {
    throw "Audio probe did not return a fresh report. See $log"
}
$row = Get-Content -LiteralPath $report -Raw | ConvertFrom-Json
Get-Content -LiteralPath $report -Raw
if (!$device.Count -or $row.result -ne 'mixed' -or $row.peak -le 0 -or $row.peak_speed -le 250 -or
    $row.clip_before - $row.clip_after -ne 1) {
    throw "Audio capture or movement/fire verification did not pass. See $report and $log."
}
