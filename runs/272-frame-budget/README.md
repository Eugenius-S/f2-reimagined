# Frame budget during movement

Base: c919ed029290f07f3663f0ef6e4c1c19083debac. Its ce tree equals the timing base
product aed38878944c84f41e3b92523a70f9421d123867 from [the HUD study](../272-reno-session/README.md).
The first fresh NEWR2/e0 background run uses that product's matched movement
probe (SHA-256 in setup.txt). This is a live Windows Release process with NPC
scripts running, 3440x1440, 2x, zoom 0.875, RP 2.4.34, RTX 5070 and NVIDIA 621.47.

[Frame statistics](routes.csv) include the number of late intervals, the number
of separate runs of late frames, and the longest such run. Loading and the
first interval across each input change are excluded. [Raw baseline](initial-reno.zip).
[Collector](summarize.py) reads the previous study's measurement format.
The recorded final hero tile is the last presented frame inside the walking
window. WALK_END in stdout records the subsequently completed target.

The old fine-direct CPU profile measured median 1.28 ms in updateLightsFromGame
during ordinary walking, 1.95 ms within the intervals above 12.5 ms. The
object walk occupied 3.12 and 4.09 ms respectively. These are overlapping or
partial CPU spans, not an additive decomposition of the present interval.
The new candidate reuses the 40,000-cell light field only while its native
spread inputs and resolved per-light RGB inputs still match. Dynamic point
lights and ambient lighting continue to update each frame. Release A/B,
visual parity, session age and all-map coverage are pending at this checkpoint.
