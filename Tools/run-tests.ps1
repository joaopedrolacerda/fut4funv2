<#
.SYNOPSIS
  Compila o fut4fun e roda a suíte de testes Fut.* antes de publicar uma versão.

.DESCRIPTION
  Cada teste abre o jogo em uma instância própria, executa um comando Fut.* e fecha.
  O resultado é lido da linha "Fut<Nome> PASS|FAIL" no log. Os logs ficam em Saved\Tests.
  Sai com código 1 se a compilação ou algum teste falhar.

.EXAMPLE
  .\Tools\run-tests.ps1
  .\Tools\run-tests.ps1 -NoBuild -Only Goal,Drill
  .\Tools\run-tests.ps1 -Visual     # inclui Fut.Visual e Fut.Chest com renderização (mais lento)
#>
param(
    [switch]$NoBuild,
    [switch]$Visual,
    [string[]]$Only
)
$ErrorActionPreference = 'Stop'
$root = Split-Path -Parent $PSScriptRoot
$project = Join-Path $root 'fut4fun.uproject'
$engine = Join-Path $HOME 'Epic Games\UE_5.9\Engine'
if (-not (Test-Path $engine)) { $engine = Join-Path $env:ProgramFiles 'Epic Games\UE_5.9\Engine' }
$editor = Join-Path $engine 'Binaries\Win64\UnrealEditor-Cmd.exe'
if (-not (Test-Path $editor)) { throw "Unreal Engine 5.9 não encontrada em $engine" }
$logs = Join-Path $root 'Saved\Tests'
New-Item -ItemType Directory -Force $logs | Out-Null

if (-not $NoBuild) {
    Write-Host 'Compilando fut4funEditor Win64 Development…'
    & (Join-Path $engine 'Build\BatchFiles\Build.bat') fut4funEditor Win64 Development "-Project=$project" -WaitMutex -NoHotReloadFromIDE *> (Join-Path $logs 'build.log')
    if ($LASTEXITCODE -ne 0) {
        Get-Content (Join-Path $logs 'build.log') | Select-String 'error' | Select-Object -First 20 | ForEach-Object { Write-Host $_ -ForegroundColor Red }
        throw 'A compilação falhou. Veja Saved\Tests\build.log'
    }
}

# Name, extra arguments. Headless tests skip rendering and, where sound is not under test, audio.
# Fut.Chest and Fut.Visual take screenshots and Fut.Audio needs a real audio device, so they render offscreen.
$headless = @('-nullrhi', '-nosound')
$offscreen = @('-windowed', '-ResX=1280', '-ResY=720', '-RenderOffscreen')
$tests = @(
    @{ Name = 'Smoke';   Args = $headless },
    @{ Name = 'Dribble'; Args = $headless },
    @{ Name = 'Goal';    Args = $headless },
    @{ Name = 'Drill';   Args = $headless },
    @{ Name = 'Gamepad'; Args = $headless },
    @{ Name = 'Chest';   Args = $offscreen + '-nosound' },
    # -unattended turns the audio device off, so the audio test runs without it.
    @{ Name = 'Audio';   Args = $offscreen; Attended = $true }
)
if ($Visual) {
    $tests += @{ Name = 'Visual'; Args = $offscreen + '-nosound' }
}
if ($Only) {
    $Only = $Only | ForEach-Object { $_ -split ',' } | ForEach-Object { $_.Trim() }
    $tests = $tests | Where-Object { $Only -contains $_.Name }
}

$results = @()
foreach ($test in $tests) {
    $name = $test.Name
    $log = Join-Path $logs "$name.log"
    Write-Host -NoNewline ("{0,-10}" -f $name)
    $arguments = @($project, '-game', '/Engine/Maps/Entry', "-ExecCmds=Fut.$name", '-nop4', '-nosplash', '-stdout') + $test.Args
    if (-not $test.Attended) { $arguments += @('-benchmark', '-fps=60', '-unattended') }
    $started = Get-Date
    $process = Start-Process -FilePath $editor -ArgumentList $arguments -RedirectStandardOutput $log -NoNewWindow -PassThru
    # A test that hangs is a failure, not a reason to wait forever.
    if (-not $process.WaitForExit(240000)) { $process.Kill(); $line = $null }
    else { $line = Select-String -Path $log -Pattern "Fut$name (PASS|FAIL).*" | Select-Object -Last 1 }
    $seconds = [int]((Get-Date) - $started).TotalSeconds
    if ($line -and $line.Matches[0].Groups[1].Value -eq 'PASS') {
        Write-Host ("PASS  ({0}s)" -f $seconds) -ForegroundColor Green
        $results += $true
    } else {
        $detail = if ($line) { $line.Matches[0].Value } else { 'sem resultado no log (travou ou não iniciou)' }
        Write-Host ("FAIL  ({0}s)  {1}" -f $seconds, $detail) -ForegroundColor Red
        $results += $false
    }
}
$failed = ($results | Where-Object { -not $_ }).Count
Write-Host ''
if ($failed -gt 0) {
    Write-Host "$failed de $($results.Count) testes falharam. Logs em Saved\Tests." -ForegroundColor Red
    exit 1
}
Write-Host "Todos os $($results.Count) testes passaram." -ForegroundColor Green
