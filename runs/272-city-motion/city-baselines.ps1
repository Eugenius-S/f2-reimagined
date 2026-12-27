param([int[]]$Repeat = @(1), [string[]]$City)
$ErrorActionPreference = 'Stop'
Set-Location (Resolve-Path "$PSScriptRoot/../..")
$dest = (Resolve-Path 'build/city-motion/game').Path
$routes = @(
    @{ Map='newr1'; Tile=24105; Hero=24105 },
    @{ Map='vctyctyd'; Tile=25506; Hero=27506 },
    @{ Map='ncr1'; Tile=13915; Hero=13915 },
    @{ Map='sfchina'; Tile=26504; Hero=26504 },
    @{ Map='denbus1'; Tile=17292; Hero=13292 },
    @{ Map='bhrnddst'; Tile=22897; Hero=22897 },
    @{ Map='reddown'; Tile=19059; Hero=19059 },
    @{ Map='gecksetl'; Tile=23709; Hero=23709 },
    @{ Map='modmain'; Tile=23333; Hero=23333 }
)
foreach ($route in $routes) {
    $map = $route.Map
    if ($City -and $map -notin $City) { continue }
    if (!(Test-Path "build/scene-cache/$map/0/provenance.json")) {
        py -3 tools/scene_export/export.py --game-root $dest --cache-root build/scene-cache --map $map --elevation 0
        if ($LASTEXITCODE -ne 0) { Write-Output "SKIPPED ${map}: RP cache export failed"; continue }
    }
    foreach ($n in $Repeat) {
        foreach ($mode in @('pan', 'recenter')) {
            try { & build/city-motion/run.ps1 @route -Mode $mode -Repeat $n -Label exact }
            catch { Write-Output "SKIPPED $map $mode r${n}: $_" }
        }
    }
}
