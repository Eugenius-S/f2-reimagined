# Return-session measurements

The product source is the lighting change merged in c93c83579235e6cdebc71f71d029c41b38bb496b.
The first live run used a private RP game, the normal scripts and NPCs, borderless
3440x1440, 2x, zoom 0.875 and requested VSync. It warmed NEWR1, KLADWTWN and
NEWR2 and completed the first five timed movement scenarios. After 15 map
changes its frame log stopped advancing. The final recorded frame was 35,899
at SDL tick 386,394 ms. The separate memory sampler remained active through
704,472 ms of process time. The process was stopped. Only the first measurement
window completed. This run cannot establish a frame-rate trend across returns.

The original input loop waits in SDL_Delay while the application is inactive.
Its existing background exception requires fixed-screen capture, which the
configured-display route does not use. Loss of focus is a possible explanation.
For the repeated measurements a private probe logs and ignores the SDL focus
loss event only in a background benchmark. It keeps the same display
configuration, does not request focus, and leaves production input handling intact.

[Raw interrupted run](interrupted-return.zip), [map sequence and last samples](interrupted-return.json),
[private probe diffs and launcher](age-probe.zip). The process sampler and game
use separate time origins. The full tour, duration-matched stay and restart
are pending. Launch all with F2R_IDLE_CROWD unset.

In the earlier profiled KLADWTWN/e0 follow route, every late interval
(47 of 785) included a ground-light bake. All 47 kept the same integer
camera center. The 412 intervals with neither a center change nor a bake
stayed within budget. The floor GPU median was 4.53 ms with a bake at the
same center and 2.43 ms without one. The camera matrix can move within a
tile. These counts do not identify which key invalidated the bake.
[Per-condition timings](late-causes.csv).

## Quota checkpoint, 2026-12-05 16:52 UTC

The owner reported 95 percent of the shared Codex limit used and requested a
stop. No test game remains running in the private checkout.

The CE keyboard table maps Ctrl+D to KEY_CTRL_D. In this revision the map
panel in devtools::handleKey opens with Alt+D or F7, and Return on a selected
entry calls requestMapChange. The panel labels itself DEV TOOLS (Alt+D close).
No Ctrl+D event or alternative panel key was sent in the installed RP game
before the stop. A separate RP handler has not been confirmed or ruled out.
The requested A to B to C to D to E sequence and independent E control have
zero samples. The earlier interrupted direct-transition fixture is separate.

Two completed diagnostic game processes identified individual invalidation
flags per presented frame. In KLADWTWN/e0 follow, 50 of 51 intervals above
12.5 ms had a local-light input change. Of these 50, 25 also had a camera
matrix change. None of the 230 camera-only intervals missed budget. A change
flag measures a dependency, not the duration of a texture upload.
[Grouped frame times](reasons.csv), [nested CPU timings](text-stages.csv),
[raw Klamath](reasons-kladwtwn.zip), [raw Reno](reasons-newr2.zip).
The frame-aligned GPU and CPU timestamps, executable identifiers and game
settings are in the raw archives.

The separate text A/B series and ground-reuse experiment stopped before full
acceptance. The [unfinished samples](unfinished-pairs.zip) include interrupted
attempts. BENCH_DONE indicates a completed run. The [replay archive](profile-replay.zip)
contains the private profiling source and the unaccepted local changes as
patches for recovery. No additional product change is in this branch.
