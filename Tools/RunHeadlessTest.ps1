# Runs the SimCore regression suite headless and reports PASS/FAIL.
#
#   .\Tools\RunHeadlessTest.ps1
#
# Mechanism: boots the game on the engine default map and runs the
# `Combat.GeometrySelfTest` console command registered by the SimCore
# module (relative-geometry math, registry/track lifecycle, damage/kill
# message flow - the same suite SimFramework gates its merges on).
# The IMPLEMENT_SIMPLE_AUTOMATION_TEST suite under
# Source/SimCoreDev/Private/DevTest covers the same ground through the
# editor Automation tab (the raw `Automation RunTests` console path does
# not start in a map-less headless boot - verified 2025-11).
#
# Exit codes: 0 clean, 1 failures, 2 timeout/error.
param(
	[int] $TimeoutSec = 420,
	[string] $EngineCmd = 'E:\Unreal\UE_5.8\Engine\Binaries\Win64\UnrealEditor-Cmd.exe'
)

$ErrorActionPreference = 'Stop'
$RepoDir = Split-Path -Parent $PSScriptRoot
$Uproject = Join-Path $RepoDir 'SimCoreDev.uproject'
if (-not (Test-Path $Uproject)) { Write-Error "Project not found: $Uproject"; exit 2 }

# Stale engines hold plugin DLLs and lock the next launch's log output.
Get-Process UnrealEditor-Cmd, UnrealEditor -ErrorAction SilentlyContinue | Stop-Process -Force
Start-Sleep -Seconds 2

$Log = Join-Path $Env:TEMP 'SimCoreDev_Headless.log'
Remove-Item $Log, "$Log.err" -ErrorAction SilentlyContinue

$Proc = Start-Process -FilePath $EngineCmd -ArgumentList @(
	"`"$Uproject`"",
	'-game', '-nullrhi', '-unattended', '-nosplash', '-noaudio', '-stdout', '-fullstdoutlogoutput',
	'-ExecCmds=Combat.GeometrySelfTest,Quit'
) -RedirectStandardOutput $Log -RedirectStandardError "$Log.err" -PassThru -NoNewWindow

$Deadline = (Get-Date).AddSeconds($TimeoutSec)
while ((Get-Date) -lt $Deadline -and -not $Proc.HasExited) {
	Start-Sleep -Seconds 5
	if ((Test-Path $Log) -and (Select-String -Path $Log -Pattern 'GeometrySelfTest result:' -ErrorAction SilentlyContinue)) { break }
}
if (-not $Proc.HasExited) { Stop-Process -Id $Proc.Id -Force -ErrorAction SilentlyContinue }

if (-not (Test-Path $Log)) { Write-Host "TIMEOUT/error; no log at $Log"; exit 2 }
$Result = Select-String -Path $Log -Pattern 'GeometrySelfTest result: (CLEAN|FAILURES)' -ErrorAction SilentlyContinue | Select-Object -Last 1
if (-not $Result) { Write-Host "TIMEOUT: no GeometrySelfTest result after $TimeoutSec s. Log: $Log"; exit 2 }

Write-Host "=== SimCore suite result: $($Result.Line -replace '^.*Display:\s*', '') ==="
Select-String -Path $Log -Pattern 'LogSimCore.*\[(PASS|FAIL|SKIP)\]' | ForEach-Object {
	Write-Host ('  ' + ($_.Line -replace '^.*Display:\s*', ''))
}
if ($Result.Line -notmatch 'CLEAN \(0 failures\)') { exit 1 }
exit 0
