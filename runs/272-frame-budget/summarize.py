from pathlib import Path
import csv
import itertools
import math
import re
import statistics
import sys
import zipfile

def summarize(folder):
    log = (folder / "stdout.log").read_text(errors="replace")
    assert "BENCH_DONE" in log, folder
    for line in log.splitlines():
        if line.startswith(("WALK_END ", "NPC_END ")):
            ends = dict(re.findall(r"(actual|target)=(\d+)", line))
            assert ends["actual"] == ends["target"], (folder, line)
    with (folder / "frame_log.csv").open() as f:
        rows = list(csv.DictReader(f))
    observed_floors = {}
    for map_name, floor in re.findall(r"DEV_WATCHDOG state map=(\S+) elevation=(\d+).* view=3 ", log):
        observed_floors.setdefault(map_name.split(".")[0].lower(), set()).add(int(floor))
    for (visit, phase), group in itertools.groupby(rows, lambda r: (r["visit"], r["phase"])):
        if phase not in ("1", "2", "3", "4", "5"):
            continue
        window = list(group)
        assert all(r["load"] == "0" for r in window)
        if phase == "2":
            last = max(int(b["tick"]) for a,b in zip(window, window[1:]) if a["center"] != b["center"])
            window = [r for r in window if int(r["tick"]) <= last + 80]
        assert len({r["map"] for r in window}) == 1
        assert (len({r["hero"] for r in window}) > 1) == (phase in ("3","4"))
        assert (len({r["center"] for r in window}) > 1) == (phase in ("2","4"))
        times = [float(r["ms"]) for r in window[1:]]
        runs = [len(list(g)) for late,g in itertools.groupby(times, lambda t: t > 12.5) if late]
        times.sort()
        n = len(times)
        map_name = window[0]["map"]
        floors = observed_floors.get(map_name.split(".")[0].lower(), set())
        assert len(floors) == 1, (folder, map_name, floors)
        yield [folder.name, visit, map_name, next(iter(floors)), ("stand","pan","walk","follow","npc")[int(phase)-1],
               n, round(1000 / statistics.mean(times[-math.ceil(n*.01):]), 2),
               times[math.ceil(n*.99)-1], times[-1], sum(runs), len(runs), max(runs, default=0),
               window[0]["hero"], window[-1]["hero"], window[0]["center"], window[-1]["center"]]

if __name__ == "__main__":
    root = Path("build/measure")
    out = Path("runs/272-frame-budget")
    folders = [root / n for n in sys.argv[1:]]
    with (out / "routes.csv").open("w", newline="") as f:
        w = csv.writer(f, lineterminator="\n")
        w.writerow("run visit map elevation scenario frames low1_fps p99_ms max_ms late_frames late_runs longest_run hero_start hero_end center_start center_end".split())
        for folder in folders:
            w.writerows(summarize(folder))
    for folder in folders:
        with zipfile.ZipFile(out / (folder.name + ".zip"), "w", zipfile.ZIP_DEFLATED) as z:
            for name in ("frame_log.csv","stdout.log","stderr.log","memory.csv","setup.txt","fallout2.cfg","logs/scene-context.log"):
                z.write(folder / name, name)
