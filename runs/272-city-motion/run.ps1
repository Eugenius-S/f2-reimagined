param(
    [string]$Map = 'kladwtwn',
    [int]$Tile = 22298,
    [int]$Hero = 22705,
    [double]$Yaw = -123.69,
    [ValidateSet('pan','walk','recenter')][string]$Mode = 'pan',
    [int]$Repeat = 1,
    [ValidateSet('0','1')][string]$Vsync = '1',
    [switch]$Borderless,
    [int]$FpsLimit = 0,
    [ValidateSet('none','shadows','glow','lights')][string]$Disable = 'none',
    [switch]$Profile,
    [switch]$CapturePresents,
    [string]$Label = 'main',
    [string]$Executable = 'build/city-motion/baseline/fallout2-ce-measured.exe'
)
$ErrorActionPreference = 'Stop'
Set-Location (Resolve-Path "$PSScriptRoot/../..")
if (Test-Path 'build/city-motion/pause') { throw 'Pilot batch paused after the current run.' }
$game = (Resolve-Path 'build/city-motion/game').Path
$scratch = Join-Path $env:TEMP 'f2r-city-motion'
$test = Join-Path $scratch "$Label-v$Vsync-test"
New-Item -ItemType Directory -Force $test | Out-Null
$config = (Get-Content 'build/city-motion/baseline/fallout2.cfg' -Raw).Replace('vsync=0',"vsync=$Vsync")
if ($Vsync -eq '1' -or $Borderless) { $config = $config.Replace('windowed=1','windowed=2') }
if ($FpsLimit -gt 0) { $config += "`nfps_limit=$FpsLimit`n" }
if ($Disable -ne 'none') { $config = $config.Replace("`n$Disable=1", "`n$Disable=0") }
[IO.File]::WriteAllText((Join-Path $test 'fallout2.cfg'),$config)
$folder = Join-Path $scratch "$Label-v$Vsync-$Map-$Mode-r$Repeat"
if (Test-Path $folder) { throw "Run folder already exists: $folder" }
$env:F2CE_CITY_MOTION = $Mode
$env:F2CE_PERF = if ($Profile) { '1' } else { $null }
$env:F2CE_PERF_SLOW = '1.5'
$input = if ($Mode -eq 'pan') { @{ ScrollEdge='left' } } else { @{ WalkProbe=$true } }
$slot = New-Object Threading.Mutex($false,'Global\fallout2-ce-perf-check')
$held = $false
try {
    $held = $slot.WaitOne([TimeSpan]::FromSeconds(30))
    if (!$held) { throw 'The machine-wide perf slot is already in use.' }
    $samples = foreach ($sample in 1..4) {
        (Get-CimInstance Win32_PerfFormattedData_PerfOS_Processor -Filter "Name='_Total'").PercentProcessorTime
        Start-Sleep -Milliseconds 250
    }
    $busy = ($samples | Measure-Object -Average).Average
    if ($null -eq $busy) { throw 'CPU counter did not return a sample.' }
    if (Get-Process -Name fallout2-ce,fallout2-ce-test -ErrorAction SilentlyContinue) { throw 'A Fallout process is running.' }
    if ($busy -gt 30) { throw "CPU busy before the run: $busy%" }
    $presentMon = $null
    if ($CapturePresents) {
        New-Item -ItemType Directory -Force $folder | Out-Null
        $presentMon = Start-Process -FilePath 'C:/Program Files/NVIDIA Corporation/FrameViewSDK/bin/PresentMon_x64.exe' `
            -ArgumentList @('--process_name', 'fallout2-ce-test.exe', '--no_console_stats',
                '--session_name', "F2RCityMotion-$PID", '--timed', '29', '--terminate_after_timed',
                '--qpc_time', '--output_file', ('"' + (Join-Path $folder 'presents.csv') + '"')) `
            -WindowStyle Hidden -PassThru -RedirectStandardError (Join-Path $folder 'presentmon.err') `
            -RedirectStandardOutput (Join-Path $folder 'presentmon.out')
    }
    & tools/dev-snapshot.ps1 -Map $Map -Elevation 0 -BuildExecutable $Executable -TestDirectory $test `
        -GameRoot $game -ConfiguredDisplay -ReuseTestConfig -ViewTile $Tile -HeroTile $Hero `
        -TurnDegrees $Yaw -SharpText -CaptureConsole -KeepRunFolder -OutputDirectory $folder `
        -TimeoutSeconds 55 @input | Select-String '^RUN FOLDER:'
    $run = Get-ChildItem (Join-Path $test 'runs') -Directory | Sort-Object CreationTimeUtc | Select-Object -Last 1
    Copy-Item (Join-Path $run.FullName 'frame_log.csv') $folder
    Copy-Item (Join-Path $test 'fallout2.cfg') $folder
    if (Test-Path (Join-Path $run.FullName 'logs')) { Copy-Item (Join-Path $run.FullName 'logs') $folder -Recurse }
    Set-Content -LiteralPath (Join-Path $folder 'run.txt') -Value @(
        "host_cpu_before=$busy", "mode=$Mode", "map=$Map", "view=$Tile", "hero=$Hero", "yaw=$Yaw", "profile=$Profile", "fps_limit=$FpsLimit", "disabled_control=$Disable",
        "exe_sha256=$((Get-FileHash $Executable).Hash)", "game=$game", "run=$($run.FullName)")
    Write-Output "RAW: $folder"
    if ($null -ne $presentMon -and -not $presentMon.HasExited) { [void]$presentMon.WaitForExit(30000) }
} finally {
    if ($held) { $slot.ReleaseMutex() }
    $slot.Dispose()
}
