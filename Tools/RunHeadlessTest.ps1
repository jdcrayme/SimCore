# Runs the SimCore automation suite headless and reports PASS/FAIL.
#
#   .\Tools\RunHeadlessTest.ps1                 # full SimCore filter
#   .\Tools\RunHeadlessTest.ps1 -TestFilter SimCore.TrackGeometry
#
# Exit codes: 0 clean, 1 failures, 2 timeout/error.
param(
	[string] $TestFilter = 'SimCore',
	[int] $TimeoutSec = 600,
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
	"-ExecCmds=Automation RunTests $TestFilter;Quit",
	'-nullrhi', '-unattended', '-nosplash', '-noaudio', '-stdout', '-fullstdoutlogoutput'
) -RedirectStandardOutput $Log -RedirectStandardError "$Log.err" -PassThru -NoNewWindow

$Deadline = (Get-Date).AddSeconds($TimeoutSec)
while ((Get-Date) -lt $Deadline -and -not $Proc.HasExited) {
	Start-Sleep -Seconds 5
	if ((Test-Path $Log) -and (Select-String -Path $Log -Pattern 'TEST COMPLETE.*' -ErrorAction SilentlyContinue)) { break }
}
if (-not $Proc.HasExited) { Stop-Process -Id $Proc.Id -Force -ErrorAction SilentlyContinue }

if (-not (Test-Path $Log)) { Write-Host "TIMEOUT/error; no log at $Log"; exit 2 }
$Passed = (Select-String -Path $Log -Pattern 'Automation Test Succeeded' -ErrorAction SilentlyContinue).Count
$Failed = (Select-String -Path $Log -Pattern 'Automation Test Failed' -ErrorAction SilentlyContinue).Count
Write-Host "=== SimCore suite result: $Passed passed, $Failed failed (filter: $TestFilter) ==="
if ($Failed -gt 0) { exit 1 }
exit 0
