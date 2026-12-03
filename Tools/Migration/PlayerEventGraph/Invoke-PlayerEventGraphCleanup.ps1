$ErrorActionPreference = 'Stop'
$root = (Resolve-Path -LiteralPath (Join-Path $PSScriptRoot '../../..')).Path
$saved = Join-Path $root 'Saved'
$project = (Get-ChildItem -LiteralPath $root -Filter '*.uproject' -File).FullName
$dryRun = Join-Path $saved 'Logs/BlueprintAudit.log'
if (!(Select-String -LiteralPath $dryRun -SimpleMatch 'PlayerGraph done:' -Quiet)) { throw 'Player EventGraph dry run required.' }
$before = Join-Path $saved ('BP_Character-before-prune-' + [Guid]::NewGuid().ToString('N') + '.uasset')
$asset = Join-Path $root 'Content/Blueprints/Player/BP_Character.uasset'
Copy-Item -LiteralPath $asset -Destination $before
if ((Get-FileHash -LiteralPath $asset).Hash -ne (Get-FileHash -LiteralPath $before).Hash) { throw 'Backup hash mismatch.' }
$log = Join-Path $saved 'Logs/PlayerEventGraphRemove.log'
$argsText = '"{0}" -run=OutpostScoreGraph -SavePlayerGraph -unattended -NullRHI -NoSound -EnablePlugins=AudioModulation -abslog="{1}"' -f $project,$log
$x = Start-Process 'C:/Program Files/Epic Games/UE_5.8/Engine/Binaries/Win64/UnrealEditor-Cmd.exe' -ArgumentList $argsText -WindowStyle Hidden -PassThru
if (!$x.WaitForExit(150000)) { Stop-Process -Id $x.Id; throw 'Player EventGraph cleanup timed out.' }
if ($x.ExitCode -or !(Select-String -LiteralPath $log -SimpleMatch 'PlayerGraph done:' -Quiet)) { throw "Player EventGraph cleanup failed. See $log" }
Select-String -LiteralPath $log -SimpleMatch 'PlayerGraph retained', 'PlayerGraph done:', 'Success -' | ForEach-Object Line
