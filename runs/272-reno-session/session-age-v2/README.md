# Session-age diagnostic v2

This is a stand-alone test kit for task 272, not a game change. It is not
loaded by the game, launcher or CI. The ZIP contains only diagnostic source
and a patch for an isolated checkout of
`c93c83579235e6cdebc71f71d029c41b38bb496b`. Do not apply it to a play
installation, the main development checkout or a release build.

## Why this revision exists

An earlier Windows tour entered New Reno and kept rendering but the test
controller stopped the run when the next map transition was late. Ordinary
frame timing continued around its scheduled start, so the trace does not
show that the game froze or why the controller was waiting. V2 logs changes
to readiness, records the actual lateness instead of discarding the tour, and
requires the expected map, elevation and next map serial. A shifted scoring
window is non-comparable. An interrupted run preserves only closed windows
as partial evidence. The test still rejects wrong or missing arrivals.

## Verify without launching the game

Unzip the kit outside a clean, separate checkout of the pinned commit.
From that checkout (Linux, Python 3.9+ and a C++17 g++ compiler):

```sh
lab=/path/to/extracted/f2r-age-v2
python3 -B "$lab/run.py" --check
python3 -B "$lab/selftest.py"
```

The self-test applies the patch to temporary source and simulates readiness
and time. Its late transition is delayed by 6.7 seconds while frames continue.
All 90 transitions finish. A shifted visit, missing or wrong map, hidden
restart, and torn log never pass as a complete comparable run. It also checks
the timing-marker sequences observed in Windows.

## Run the short Windows preflight

Use a fresh disposable checkout at the pinned commit. Put an independent
copy of the existing RP 2.4.34 city-motion fixture, including `ddraw.ini`,
under `build/city-motion/game`. No symlinks, personal saves or live
installation. Add the empty `.isolated-f2r-age-copy` marker there only
after checking isolation. From the root of the disposable checkout:

```powershell
$lab = (Resolve-Path ..\f2r-age-v2).Path
py -3 -B "$lab/run.py" --check
git apply --check "$lab/age-probe.patch"
git apply "$lab/age-probe.patch"
py -3 -B "$lab/run.py" --check-applied
powershell -NoProfile -File tools/configure-build.ps1 Release
ctest --test-dir build --output-on-failure
foreach ($map in 'newr2','newr1','kladwtwn') {
    py -3 tools/scene_export/export.py --game-root build/city-motion/game --cache-root build/scene-cache --map $map --elevation 0
    if ($LASTEXITCODE) { throw "Cache export failed: $map" }
}
powershell -NoProfile -File "$lab/run.ps1" -Tag legs6 -Preflight
```

Stop at the first failing command. Use a unique tag, an idle PC and a
separately approved test window. The short probe attempts six timed
transitions, with a five-minute game-process cap. Check
`build/age/legs6/tour/probe.json` for `PROBE_ONLY`; exit code 2 is
intentional for a valid preflight and is **not** an FPS pass.
`partial.json` means the run did not complete. The unmodified runner
refuses a busy host. Do not retry on an occupied machine or disable the
guard for a performance result.

The regular command without `-Preflight` runs a timed tour, a no-transition
stay and a fresh restart. Budget over two hours and obtain a separate test
window. Keep the visual preset, route, build, driver and cache matched;
keep profiling runs separate from acceptance. Compare warm windows at
roughly 3 seconds, 10, 30 and 60 minutes and keep raw traces local. The
targets are 80 FPS 1% low and 2,000 ms warm map load. A resource counter
alone does not establish a leak.

## Verification to date

- Pinned source and patch validation plus the Linux self-test passed.
- A separate v2 Windows Release compiled and passed 39 of 39 CTest checks.
- Windows v2 game preflight did not start because of background CPU load.
  No new FPS, in-game, visual or long-session claim is made.
- The previous short early control reported a walking mean of 122.3 FPS
  and a 1% low of 67.0 FPS. No late comparable window was captured.
