"""Measure support behind opaque Vault City facade texels in the exported flight triangles."""

import argparse
from collections import defaultdict
from pathlib import Path
import re

import numpy as np
from PIL import Image

from export import ReadOnlyGameFiles, SceneBuilder
from wall_sidecar import decode_wall_sidecar


def painted(tri, alpha, along, height):
    """Screen-independent coverage on one upright wall, using its atlas UVs."""
    a, b, c = tri
    ab, ac = b - a, c - a
    denominator = ab[0] * ac[1] - ab[1] * ac[0]
    if abs(denominator) < 1e-8:
        return np.zeros(along.shape, dtype=bool)
    x, y = along - a[0], height - a[1]
    s = (x * ac[1] - y * ac[0]) / denominator
    t = (y * ab[0] - x * ab[1]) / denominator
    inside = (s >= -1e-6) & (t >= -1e-6) & (s + t <= 1.000001)
    uv = a[2:] + s[inside, None] * ab[2:] + t[inside, None] * ac[2:]
    i, j = (uv * alpha.shape[::-1]).astype(int).T
    inside[inside] = alpha[j.clip(0, alpha.shape[0] - 1), i.clip(0, alpha.shape[1] - 1)]
    return inside


def measure(directory, objects, name, resolution=192):
    family = re.compile(r"vc(?:wind(?:0[1-9]|1[0-2])|corn0[1-6])\.frm")
    expected = {(o.tile, o.fid) for o in objects if family.fullmatch(name(o.fid))}
    if not expected:
        raise ValueError(f"No facade objects in {directory}")
    model = decode_wall_sidecar((directory / "walls.bin").read_bytes())
    faces, backing, pages = defaultdict(list), defaultdict(list), {}
    for batch in model["batches"]:
        if batch["game_only"]:
            continue
        page = batch["page"]
        if page not in pages:
            pages[page] = np.asarray(Image.open(directory / f"sprites{page}.png").convert("RGBA"))[:, :, 3] >= 128
        for tri in np.asarray(batch["vertices"]).reshape(-1, 3, 9):
            owner = int(tri[0, 8])
            if owner < 0:
                continue
            key = model["objects"][owner]
            if key not in expected and ((key[1] >> 24) & 15) != 3:
                continue
            axis = 0 if np.ptp(tri[:, 0]) < 1e-5 else 2
            if np.ptp(tri[:, axis]) > 1e-5:
                continue
            plane = round(tri[0, axis] + 50, 5)
            rect = tri[:, [2 - axis, 1, 3, 4]]
            rect[:, 0] += 50
            if key in expected:
                faces[key, axis, plane].append((rect, pages[page]))
            else:
                backing[axis].append((plane, rect, pages[page], rect[:, 0].min(), rect[:, 0].max()))
    planes = {(key, axis): plane for key, axis, plane in faces}
    found, failed, samples = defaultdict(set), set(), 0
    for (key, axis, plane), surface in faces.items():
        bounds = np.concatenate([t[:, :2] for t, _ in surface])
        lo, hi = bounds.min(axis=0), bounds.max(axis=0)
        x, y = np.meshgrid(*(np.arange(a + .5 / resolution, b, 1 / resolution) for a, b in zip(lo, hi)))
        x, y = x.ravel(), y.ravel()
        mask = np.logical_or.reduce([painted(t, alpha, x, y) for t, alpha in surface])
        if not mask.any():
            continue
        found[key].add(axis)
        x, y = x[mask], y[mask]
        samples += len(x)
        # Both lifted faces meet at an edge .004 outside the wall on each
        # axis. Project just this common lip back onto the physical corner.
        hinge = planes.get((key, 2 - axis))
        if hinge is not None:
            toward = np.sign((lo[0] + hi[0]) / 2 - hinge)
            x[abs(x - hinge) < .005] = hinge + toward * .005
        a, b, c = surface[0][0]
        out = (1 - axis) * np.sign((b[0] - a[0]) * (c[1] - a[1]) - (c[0] - a[0]) * (b[1] - a[1]))
        # The fold stands .004 above the wall. Inferred fill is recessed
        # another .002 and slab planes are rounded to .001 by the exporter.
        nearby = [(t, alpha) for distance, t, alpha, left, right in backing[axis]
                  if 0 < (plane - distance) * out <= .007 and left <= hi[0] and right >= lo[0]]

        def covered(along, height):
            result = np.zeros(along.shape, dtype=bool)
            for tri, alpha in nearby:
                result |= painted(tri, alpha, along, height)
            return result

        support = covered(x, y)
        # Rounded vertices can put a sample in a sub-texel seam between
        # two opaque patches. Require coverage on BOTH sides of that seam.
        if not support.all():
            xx, yy = x[~support], y[~support]
            support[~support] = covered(xx - .0001, yy) & covered(xx + .0001, yy)
        if not support.all():
            failed.add(key)
            bad = x[~support]
            print(key[0], name(key[1]), "uv"[axis // 2], round(plane, 4),
                  len(bad), "/", len(x), round(min(bad), 4), round(max(bad), 4))
    for key in expected:
        if len(found[key]) != (2 if name(key[1]).startswith("vccorn") else 1):
            print("missing plane", key[0], name(key[1]))
            failed.add(key)
    print(directory, len(expected), 'placements', samples, 'opaque samples', len(failed), 'failures')
    return len(failed)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--game-root", type=Path, required=True)
    parser.add_argument("--cache-root", type=Path, required=True)
    parser.add_argument("--maps", default="vctydwtn,vctycocl,vctyctyd")
    args = parser.parse_args()
    files = ReadOnlyGameFiles(args.game_root.resolve())
    try:
        failures = 0
        for m in args.maps.split(","):
            scene = SceneBuilder(files, m, 0)
            failures += measure(args.cache_root / m / "0", scene.map.objects[0],
                                lambda fid: (files.art.name(fid) or "").lower())
        return int(failures > 0)
    finally:
        files.close()


if __name__ == "__main__":
    raise SystemExit(main())
