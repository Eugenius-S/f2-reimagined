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
