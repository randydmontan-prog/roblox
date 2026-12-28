# Neon Redline: from a bare Windows PC to a running game. Safe to run again; finished steps are skipped.
#   -Rebake      rebuild materials and maps
#   -Benchmark   repeat the frame-rate test
param([switch]$Rebake, [switch]$Benchmark)
$ErrorActionPreference = 'Stop'
$Root = Split-Path -Parent $PSScriptRoot
$Project = Join-Path $Root 'ApexGT.uproject'
$Logs = Join-Path $Root 'Saved\Setup'
New-Item -ItemType Directory -Force $Logs | Out-Null

function Say($Text) { Write-Host "`n== $Text" -ForegroundColor Cyan }
function Stop-Setup($Text) { Write-Host "`n$Text" -ForegroundColor Yellow; exit 1 }

function Install-App($Id, $Name, $Extra) {
    if (-not (Get-Command winget -ErrorAction SilentlyContinue)) { Stop-Setup "Windows 'App Installer' is missing. Install it from the Microsoft Store, then run this again." }
    Say "Installing $Name"
    $list = @('install', '--id', $Id, '-e', '--accept-package-agreements', '--accept-source-agreements') + $Extra
    & winget @list | Out-Host
}

# Waits for the editor alone; helpers it leaves running must not hold this up.
function Invoke-Editor([string[]]$List) {
    $p = Start-Process $Editor -PassThru -ArgumentList $List
    $null = $p.Handle
    $p.WaitForExit()
}

function Find-Unreal {
    $key = Get-ItemProperty 'HKLM:\SOFTWARE\EpicGames\Unreal Engine\5.9' -ErrorAction SilentlyContinue
    if ($key -and (Test-Path (Join-Path $key.InstalledDirectory 'Engine\Build\BatchFiles\Build.bat'))) { return $key.InstalledDirectory }
    $dat = Join-Path $env:ProgramData 'Epic\UnrealEngineLauncher\LauncherInstalled.dat'
    if (Test-Path $dat) {
        foreach ($app in (Get-Content $dat -Raw | ConvertFrom-Json).InstallationList) {
            if ($app.AppName -eq 'UE_5.9' -and (Test-Path (Join-Path $app.InstallLocation 'Engine\Build\BatchFiles\Build.bat'))) { return $app.InstallLocation }
        }
    }
    return $null
}

function Test-Compiler {
    $where = Join-Path ${env:ProgramFiles(x86)} 'Microsoft Visual Studio\Installer\vswhere.exe'
    if (-not (Test-Path $where)) { return $false }
    return [bool](& $where -latest -products * -version '[17.14,19.0)' -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath)
}

# 1. C++ compiler
if (-not (Test-Compiler)) {
    $parts = '--passive --wait --norestart --add Microsoft.VisualStudio.Workload.NativeDesktop --add Microsoft.VisualStudio.Workload.NativeGame --includeRecommended'
    Install-App 'Microsoft.VisualStudio.2022.Community' 'Visual Studio 2022 with C++ game tools (about 15 GB)' @('--force', '--override', $parts)
    if (-not (Test-Compiler)) { Stop-Setup "Visual Studio's C++ tools are not ready. Open 'Visual Studio Installer', choose Modify, tick 'Game development with C++', update to 17.14 or newer, then run this again." }
}

# 2. Unreal Engine. Epic only allows this through its launcher, with your own sign-in.
$Engine = Find-Unreal
if (-not $Engine) {
    $launcher = Join-Path ${env:ProgramFiles(x86)} 'Epic Games\Launcher'
    if (-not (Test-Path $launcher)) { Install-App 'EpicGames.EpicGamesLauncher' 'Epic Games Launcher' @() }
    Say 'Your turn: sign in to the Epic Games Launcher, open Unreal Engine > Library, press +, choose 5.9 and press Install.'
    Write-Host 'It is a large download. Leave this window open; it continues by itself when the install finishes.'
    try { Start-Process 'com.epicgames.launcher://' } catch { Write-Host 'Open the Epic Games Launcher from the Start menu.' }
    while (-not ($Engine = Find-Unreal)) { Start-Sleep -Seconds 20 }
}
Write-Host "Unreal Engine: $Engine"
$Editor = Join-Path $Engine 'Engine\Binaries\Win64\UnrealEditor.exe'

# 3. Compile
Say 'Building the game'
$BuildLog = Join-Path $Logs 'build.txt'
$ErrorActionPreference = 'Continue'
& (Join-Path $Engine 'Engine\Build\BatchFiles\Build.bat') ApexGTEditor Win64 Development "-Project=$Project" -WaitMutex 2>&1 | Tee-Object -FilePath $BuildLog
$failed = $LASTEXITCODE -ne 0
$ErrorActionPreference = 'Stop'
if ($failed) {
    $errors = Select-String -Path $BuildLog -Pattern 'error [A-Z]+\d+|: error|fatal error' | Select-Object -First 60 -ExpandProperty Line | Select-Object -Unique
    if (-not $errors) { $errors = Get-Content $BuildLog -Tail 40 }
    $errors | Set-Clipboard
    Stop-Setup "The build stopped. The errors are on your clipboard: paste them to Claude (Ctrl+V). Full log: $BuildLog"
}

# 4. Materials and maps
$Baked = Join-Path $Root 'Content\Generated\Meshes\SM_Map2_Terrain.uasset'
$Stamp = Join-Path $Root 'Content\Generated\bake_version.txt'
$Wanted = [regex]::Match((Get-Content (Join-Path $Root 'Content\Python\apex_build_materials.py') -Raw), 'BAKE_VERSION = (\d+)').Groups[1].Value
function Test-Baked { (Test-Path $Baked) -and (Test-Path $Stamp) -and ((Get-Content $Stamp -Raw).Trim() -eq $Wanted) }
if ($Rebake -or -not (Test-Baked)) {
    Remove-Item $Stamp -ErrorAction SilentlyContinue
    Say 'Building materials and maps. Unreal opens, works for a while and closes itself.'
    $script = (Join-Path $Root 'Content\Python\apex_build_materials.py') -replace '\\', '/'
    Invoke-Editor "`"$Project`"", "-ExecutePythonScript=`"$script`"", "-abslog=`"$(Join-Path $Logs 'bake.txt')`""
    if (-not (Test-Baked)) {
        $lines = Select-String -Path (Join-Path $Logs 'bake.txt') -Pattern 'LogPython: Error|LogMaterial: Error|Fatal error|Traceback' -ErrorAction SilentlyContinue | Select-Object -First 60 -ExpandProperty Line
        if ($lines) { $lines | Set-Clipboard }
        Stop-Setup "The maps did not finish. Any errors found are on your clipboard: paste them to Claude. Full log: $(Join-Path $Logs 'bake.txt')"
    }
}

# 5. Frame rate: the game drives itself and keeps the best preset that holds 60 fps
$Report = Join-Path $Root 'Saved\Benchmark.txt'
$Screen = '-windowed', '-ResX=1920', '-ResY=1080'
if ($Benchmark -or -not (Test-Path $Report)) {
    Say 'Testing the frame rate. The car drives itself for a few minutes; the first run also prepares shaders.'
    Remove-Item $Report -ErrorAction SilentlyContinue
    Invoke-Editor (@("`"$Project`"", '-game', '-ApexBenchmark') + $Screen)
}
if (Test-Path $Report) { Get-Content $Report | Out-Host; Get-Content $Report | Set-Clipboard; Write-Host 'These results are on your clipboard, and screenshots are in the Saved folder.' }
else { Write-Host 'No frame-rate result was written. The game will still start.' -ForegroundColor Yellow }

# 6. Play
Say 'Starting Neon Redline'
Start-Process $Editor -ArgumentList (@("`"$Project`"", '-game') + $Screen)
