import csv
import json
import math
import re
import sys
from pathlib import Path


def summarize(folder):
    with (folder / 'frame_log.csv').open(newline='') as stream:
        rows = list(csv.DictReader(stream))
    indices = [index for index, row in enumerate(rows) if row['phase'] != '0' and row['load'] == '0']
    if not indices:
        raise ValueError('Movement phase is absent')
    first, last = indices[0], indices[-1]
    phase = rows[first]['phase']
    fixture_log = (folder / 'process.stdout.log').read_text(errors='replace')
    if phase == '2':
        start_log = re.search(r'^WALK_PROBE START map=(\S+) elevation=0 .*$', fixture_log, re.M)
        end_log = re.search(r'^WALK_PROBE RESULT map=(\S+) .*target=(\d+) hero=(\d+) .*$', fixture_log, re.M)
        if not start_log or not end_log:
            raise ValueError('Missing the start or completion of the walk')
        if start_log.group(1) != end_log.group(1):
            raise ValueError(f'The route changed maps to {end_log.group(1)}')
        if end_log.group(2) != end_log.group(3):
            raise ValueError(f'The hero stopped at {end_log.group(3)} before reaching {end_log.group(2)}')
    coordinate = 'center' if phase == '1' else 'hero'
    moving = [index for index in indices if index and rows[index][coordinate] != rows[index - 1][coordinate]]
    if not moving:
        raise ValueError(f'{coordinate} did not move')
    if phase == '2':
        # This one interval contains the dev fixture's scan of potential routes.
        # The animation plays from the next measured frame through walk completion.
        first += 1
    else:
        # The edge probe waits at the stop. Keep the 80-ms camera settle only.
        last = moving[-1]
        tail = 0.0
        while last < indices[-1] and tail < 80.0:
            last += 1
            tail += float(rows[last]['ms'])
    start = rows[first - 1] if first else rows[first]
    selected = rows[first:last + 1]
    samples = [float(row['ms']) for row in selected]
    worst = max(samples)
    one_percent = sorted(samples, reverse=True)[:math.ceil(len(samples) / 100)]
    steps = {}
    for field in ('center', 'hero'):
        trace = [start[field], *(row[field] for row in selected)]
        steps[field] = f'{trace[0]}→{trace[-1]}/{sum(a != b for a, b in zip(trace, trace[1:]))}'
    return {'run': folder.name, 'frames': len(samples), 'average': round(1000 * len(samples) / sum(samples), 2),
            'low_1%': round(1000 * len(one_percent) / sum(one_percent), 2), 'min': round(1000 / worst, 2),
            'over_12.5ms': sum(ms > 12.5 for ms in samples), 'worst_ms': worst, **steps}


for path in sys.argv[1:]:
    try:
        print(json.dumps(summarize(Path(path)), ensure_ascii=True))
    except (OSError, ValueError) as error:
        print(f'{path}: {error}', file=sys.stderr)
