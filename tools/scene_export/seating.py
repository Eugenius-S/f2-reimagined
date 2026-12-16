"""Flight furniture fitted to the original static FRM views, in every map."""

from itertools import combinations
from typing import NamedTuple

import numpy as np


class Seat(NamedTuple):
    size: tuple[int, int]  # Refuse differently sized replacement art.
    kind: str
    front: str
    floor: tuple[int, int]  # Pixel at the centre of the feet in this view.
    # Painted foot pixels from left to nearest to right. Both visible sides
    # end on the nearest leg. Reuse their art on the opposite sides.
    feet: tuple[tuple[int, int], ...] = ()


# A view is a separate FRM, not the map object's rotation. Directions are
# ground axes. The long sides of benches and backs run across the front.
SEATS = {
    "ss104": Seat((29, 50), "padded", "-u", (14, 44), ((1, 41), (11, 49), (27, 45))),
    "ss105": Seat((29, 48), "slats", "-u", (13, 42), ((1, 40), (10, 47), (24, 43))),
    "ss106": Seat((33, 45), "wood", "-u", (14, 39), ((2, 37), (12, 43), (27, 41))),
    "ss107": Seat((24, 47), "metal", "-u", (12, 41), ((1, 40), (9, 44), (22, 41))),
    "ss108": Seat((29, 51), "slats", "v", (13, 45), ((1, 44), (9, 50), (24, 47))),
    "ss109": Seat((30, 54), "padded", "v", (14, 48), ((1, 45), (10, 53), (27, 49))),
    "ss110": Seat((33, 49), "wood", "v", (14, 43), ((1, 41), (9, 47), (27, 42))),
    "ss111": Seat((26, 51), "metal", "v", (13, 45), ((1, 44), (10, 50), (24, 46))),
    "ss112": Seat((32, 51), "slats", "u", (14, 45), ((2, 42), (12, 50), (26, 45))),
    "ss113": Seat((30, 50), "metal", "u", (13, 44), ((1, 43), (10, 49), (23, 44))),
    "ss114": Seat((31, 54), "padded", "u", (14, 48), ((1, 45), (12, 53), (27, 49))),
    "ss115": Seat((33, 48), "wood", "u", (15, 42), ((2, 39), (13, 47), (27, 44))),
    "ss116": Seat((34, 42), "wood", "-v", (14, 36), ((2, 35), (10, 41), (28, 37))),
    "ss117": Seat((29, 45), "metal", "-v", (13, 39), ((1, 37), (9, 44), (23, 38))),
    "ss118": Seat((32, 45), "slats", "-v", (14, 39), ((2, 38), (10, 44), (26, 40))),
    "ss119": Seat((31, 48), "padded", "-v", (15, 42), ((1, 39), (9, 46), (27, 43))),
    "chr1000": Seat((51, 60), "lounger", "v", (26, 47)),
    "chr2000": Seat((51, 60), "lounger", "-u", (25, 46)),
    "chr3000": Seat((51, 60), "lounger", "-v", (26, 46)),
    "chr4000": Seat((51, 60), "lounger", "u", (26, 47)),
    "chr5000": Seat((28, 47), "swivel", "u", (13, 41)),
    "chr6000": Seat((28, 50), "swivel", "v", (14, 44)),
    "chr7000": Seat((28, 41), "swivel", "-v", (13, 35)),
    "chr8000": Seat((30, 43), "swivel", "-u", (16, 37)),
    "chr9000": Seat((25, 39), "pedestal", "-v", (13, 36)),
    "chra000": Seat((27, 44), "pedestal", "u", (16, 41)),
    "chrb000": Seat((28, 41), "pedestal", "-u", (10, 38)),
    "chrc000": Seat((25, 44), "pedestal", "v", (10, 41)),
    "bvs01": Seat((27, 49), "swivel", "v", (14, 43)),
    "bvs02": Seat((28, 47), "swivel", "u", (13, 41)),
    "bvs03": Seat((27, 40), "swivel", "-v", (13, 34)),
    "bvs04": Seat((30, 40), "swivel", "-u", (16, 34)),
    "bvs05": Seat((25, 39), "pedestal", "-v", (13, 36)),
    "bvs06": Seat((28, 40), "pedestal", "-u", (10, 37)),
    "bvs07": Seat((25, 43), "pedestal", "v", (10, 40)),
    "bvs08": Seat((24, 44), "pedestal", "u", (13, 41)),
    "bvs36": Seat((45, 53), "lounger", "v", (23, 44)),
    "bvs37": Seat((44, 45), "lounger", "-u", (21, 37)),
    "bvs38": Seat((45, 43), "lounger", "-v", (22, 35)),
    "bvs39": Seat((44, 52), "lounger", "u", (22, 44)),
    "chair1": Seat((38, 45), "armchair", "v", (18, 36)),
    "chair2": Seat((38, 45), "armchair", "v", (18, 36)),
    "chair3": Seat((36, 45), "armchair", "u", (17, 37)),
    "chair4": Seat((39, 47), "armchair", "u", (17, 37)),
    "chair5": Seat((40, 54), "armchair", "u", (20, 43)),
    "chair6": Seat((26, 40), "office", "u", (10, 35)),
    "chair7": Seat((19, 36), "office", "v", (9, 32)),
    "chair9": Seat((25, 39), "office", "-v", (11, 34)),
    "char01": Seat((36, 40), "booth", "u", (16, 29)),
    "char02": Seat((35, 39), "booth", "v", (18, 30)),
    "char03": Seat((32, 33), "booth", "-u", (18, 25)),
    "char04": Seat((35, 29), "booth", "-v", (17, 23)),
    "char05": Seat((42, 47), "couch", "u", (21, 34)),
    "char06": Seat((51, 43), "couch", "v", (25, 34)),
    "sub1st34": Seat((50, 69), "high", "-u", (24, 56)),
    "sub1st35": Seat((50, 70), "high", "u", (26, 57)),
    "tempsf04": Seat((74, 48), "stone", "v", (37, 36)),
    "tempsf05": Seat((57, 55), "stone", "u", (28, 35)),
    "bspew": Seat((57, 57), "pew", "-u", (28, 38)),
    "pue01": Seat((74, 46), "pew", "-v", (37, 32)),
    "necpew1": Seat((63, 62), "pew", "-u", (31, 42)),
    "necpew2": Seat((66, 58), "pew", "-u", (33, 39)),
    "necpew3": Seat((75, 55), "broken", "u", (37, 34)),
}


CHAIRS = {"slats", "wood", "metal", "padded"}
POST_CHAIRS = {"office", "pedestal", "swivel"}

# Rear and front pixels along the painted arm rest and the visible support
# height. Sample a single strip for both sides without repeating the back.
ARM_STRIPS = {
    ("wood", "-u"): (11, 15, 27, 12, 8), ("wood", "v"): (19, 11, 28, 17, 7),
    ("wood", "u"): (16, 9, 2, 12, 8), ("wood", "-v"): (10, 13, 1, 8, 6),
    ("metal", "-u"): (10, 18, 21, 15, 6), ("metal", "v"): (15, 12, 22, 17, 7),
    ("metal", "u"): (15, 12, 4, 15, 7), ("metal", "-v"): (9, 15, 2, 11, 7),
    ("swivel", "u"): (13, 13, 3, 15, 7), ("swivel", "v"): (21, 16, 26, 20, 7),
    ("swivel", "-u"): (16, 18, 25, 16, 7), ("swivel", "-v"): (6, 15, 0, 11, 7),
}


def material(rgba, kind, feet=()):
    """Leave the original cutouts and dark paint on the chair panels."""
    if kind in CHAIRS:
        # Detached pixels under the legs are flecks of the painted floor
        # shadow. Keep paint connected to the chair or to a foot, including
        # diagonal one-pixel rails. Never fill a gap in the original frame.
        mask = rgba[..., 3] > 0
        h, w = mask.shape
        keep = mask.copy()
        keep[h * 2 // 3:] = False
        for x, y in feet:
            keep[y, x] = mask[y, x]
        while True:
            pad = np.pad(keep, 1)
            grown = mask & np.logical_or.reduce([pad[y:y+h, x:x+w] for y in range(3) for x in range(3)])
            if np.array_equal(grown, keep):
                break
            keep = grown
        clean = rgba.copy()
        clean[mask & ~keep] = 0
        return clean
    # Closed cushions and pedestal bases also need colour on unseen faces.
    mask = rgba[..., 3] > 0
    # First the closest column in each row, then the row at least total distance.
    y, x = np.indices(mask.shape)
    far = sum(mask.shape)
    left = np.maximum.accumulate(np.where(mask, x, -far), axis=1)
    right = np.minimum.accumulate(np.where(mask, x, far * 2)[:, ::-1], axis=1)[:, ::-1]
    col = np.where(x - left <= right - x, left, right)
    row = ((y[:, None] - y) ** 2 + (col - x) ** 2).argmin(axis=1)
    filled = rgba[row, col[row, x]]
    # The same sprite supplies the cutout top and the solid base.
    return np.concatenate((rgba, filled), axis=1) if kind in POST_CHAIRS else filled


# Width, depth in 64ths of a floor square. Heights in vertical screen pixels.
# Heights are measured at the top of the cushion and the top of the back.
SIZES = {
    "padded": (21, 21, 19, 42), "slats": (21, 21, 19, 39),
    "wood": (22, 22, 19, 37), "metal": (19, 19, 19, 39),
    "swivel": (19, 18, 19, 39), "pedestal": (19, 18, 15, 37), "office": (17, 16, 17, 32),
    "lounger": (32, 34, 12, 38), "armchair": (30, 27, 15, 30),
    "booth": (26, 24, 15, 25), "couch": (54, 22, 15, 26), "high": (36, 39, 22, 51),
    "stone": (82, 24, 21, 0), "pew": (79, 22, 14, 29), "broken": (80, 29, 6, 20),
}


def parts(kind, width=None):
    """Closed components in seat-local axes, +y towards the sitter's feet."""
    normal, depth, seat, top = SIZES[kind]
    x, y = (normal if width is None else width) / 2, depth / 2
    if kind in CHAIRS:
        return
    if kind in POST_CHAIRS:
        yield -2, 2, -2, 2, 2, seat
        if kind == "pedestal":
            yield -6, 6, -6, 6, 0, 2
        else:
            yield -12, 12, -1.5, 1.5, 0, 2
            for a, b in ((-12, -1.5), (1.5, 12)):
                yield -1.5, 1.5, a, b, 0, 2
    elif kind == "stone":
        yield -x, x, -y, y, seat - 6, seat
        for a in (-x + 2, x - 7):
            for b in (-y + 2, y - 7):
                yield a, a + 5, b, b + 5, 0, seat - 6
    elif kind in ("pew", "broken"):
        yield -x, x, -y, y, seat - 4, seat
        yield -x, x, -y, -y + 4, seat, top
        for a in (-x, -2, x - 4):
            yield a, a + 4, -y, y, 0, seat - 4
    else:
        # Deep cushions. A recessed plinth leaves a lip under the front edge.
        low = seat - 6
        yield -x + 3, x - 3, -y + 2, y - 3, 0, low
        yield -x, x, -y, y, low, seat
        if kind == "lounger":
            yield -x + 5, x - 5, -y, -y + 6, seat, top - 6
            yield -7, 7, -y - 2, -y + 7, top - 6, top
        else:
            yield -x, x, -y, -y + 6, seat, top
        if kind in ("armchair", "lounger"):
            for a in (-x, x - 5):
                yield a, a + 5, -y + 6, y - 2, seat, seat + 9


def layout(proj, seats, sprites):
    """Fit adjacent sections in 64ths of a square, after the art offsets."""
    centres, spans, widths = {}, {}, {}
    for serial, (profile, sprite, u, v) in seats.items():
        ox, oy = sprites[sprite][5:7]
        du, dv = proj.delta_to_ground(ox + profile.floor[0], oy + profile.floor[1])
        centres[serial] = [64 * (u + du), 64 * (v + dv)]
        width, depth = SIZES[profile.kind][:2]
        widths[serial] = width
        if profile.kind in ("office", "swivel"):
            width = depth = 24  # the four feet reach beyond the cushion
        spans[serial] = (depth, width) if profile.front.endswith("u") else (width, depth)

    for i, j in combinations(sorted(seats), 2):
        delta = [b - a for a, b in zip(centres[i], centres[j])]
        overlap = [(a + b) / 2 - abs(d) for a, b, d in zip(spans[i], spans[j], delta)]
        if min(overlap) <= 0:
            continue
        profile = seats[i][0]
        across = 1 if profile.front.endswith("u") else 0
        spacing = abs(delta[across])
        if profile == seats[j][0] and profile.kind in ("couch", "stone", "pew", "broken") and spacing >= 16:
            # Each section keeps its centre. Fit to the nearer neighbour so a
            # middle section cannot grow back into the previous one.
            for k in (i, j):
                widths[k] = min(widths[k], spacing - .5)
        else:
            # Different chairs can even share one hex. Separate the models by
            # the shortest translation without changing either logical tile.
            axis = overlap.index(min(overlap))
            shift = (overlap[axis] + .5) / 2
            if delta[axis] > 0:
                shift = -shift
            centres[i][axis] += shift
            centres[j][axis] -= shift

    for serial, (profile, sprite, _, _) in seats.items():
        u, v = centres[serial]
        yield serial, profile, sprite, u / 64, v / 64, widths[serial]


def faces(proj, profile, sprite, u, v, width=None):
    """Outward quads. The far sides reuse the opposing visible face's art."""
    _, sx, sy, _, _, _, _ = sprite
    w, h = profile.size
    cx, cy = profile.floor
    fu, fv = {"u": (1, 0), "v": (0, 1), "-u": (-1, 0), "-v": (0, -1)}[profile.front]
    normal, depth, seat, top = SIZES[profile.kind]
    lean = {"lounger": 6, "pedestal": 3, "swivel": 4, "armchair": 2}.get(profile.kind, 0)
    near = (-fu - fv, fv - fu, fu + fv, fu - fv)

    def point(x, y, z):
        if lean and z > seat:
            y -= lean * (z - seat) / (top - seat)
        a, b = (fv * x + fu * y) / 64, (fv * y - fu * x) / 64
        tx = cx + proj.squ[0] * a + proj.sqv[0] * b
        ty = cy + proj.squ[1] * a + proj.sqv[1] * b - z
        return (u + a, v + b, z / proj.hpx,
                sx + min(max(tx, .5), w - .5), sy + min(max(ty, .5), h - .5))

    def sides(base, rim):
        for i in range(4):
            j = (i + 1) % 4
            a, b = (i, j) if near[i] > 0 else ((j + 2) % 4, (i + 2) % 4)
            yield [base[i][:3] + base[a][3:], base[j][:3] + base[b][3:],
                   rim[j][:3] + rim[b][3:], rim[i][:3] + rim[a][3:]]

    if profile.kind in CHAIRS or profile.kind in POST_CHAIRS:
        x, y = (normal if width is None else width) / 2, depth / 2
        corners = [(-x, -y), (x, -y), (x, y), (-x, y)]
        cushion = [point(a, b, seat) for a, b in corners]
        if profile.feet:
            # Four sides of a single open box. The corner shared by the two
            # visible sides is the low point of the original isometric view.
            dx, dy = x - 1, y - 1
            base = [point(a, b, 0) for a, b in ((-dx, -dy), (dx, -dy), (dx, dy), (-dx, dy))]
            first = next(i for i in range(4) if near[i] > 0 and near[i - 1] < 0)
            for k, (tx, ty) in enumerate(profile.feet):
                i = (first + k) % 4
                base[i] = base[i][:3] + (sx + tx + .5, sy + ty + .5)
            rim = [(a, b, seat / proj.hpx, tx, ty - seat + 1) for a, b, _, tx, ty in base]
            yield from sides(base, rim)
        # Rear views hide part of the cushion behind the back. Sample the
        # exposed patch so a turn never prints the back onto the sitting area.
        mx, my, scale = cx, cy - seat + 1, .78
        if profile.front == "-u":
            mx, my, scale = (17, 26, .28) if profile.kind == "metal" else (cx + 5, cy - seat, .37)
        elif profile.front == "-v":
            mx, my, scale = (6, 21.5, .25) if profile.kind == "metal" else (cx - 7, cy - seat, .32)
        yield [p[:3] + (sx + mx + scale * (p[3] - sx - cx),
                        sy + my + scale * (p[4] - sy - cy + seat)) for p in cushion]
        # A single back, with the same painted cutouts from either side.
        back = [cushion[0], cushion[1], point(x, -y, top), point(-x, -y, top)]
        if profile.kind == "pedestal" and profile.front == "-u":
            # The rounded back curves inside the projected seam in both FRMs.
            back[:2] = [p[:3] + (p[3] + 2, p[4] - 2) for p in back[:2]]
        yield back
        yield back[::-1]
        arm = ARM_STRIPS.get((profile.kind, profile.front))
        if arm:
            u0, v0, u1, v1, rise = arm
            reach, high = (6, seat + 8) if profile.kind == "swivel" else (y, seat + 10)
            for a in (-x, x):
                side = [point(a, b, z)[:3] + (sx + tx + .5, sy + ty + .5)
                        for b, z, tx, ty in ((-reach, seat, u0, v0 + rise), (reach, seat, u1, v1 + rise),
                                             (reach, high, u1, v1), (-reach, high, u0, v0))]
                yield side
                yield side[::-1]
        if profile.feet:
            return
        sx += w  # The opaque base uses the second half of the material.

    for x0, x1, y0, y1, z0, z1 in parts(profile.kind, width):
        corners = ((x0, y0), (x1, y0), (x1, y1), (x0, y1))
        base = [point(x, y, z0) for x, y in corners]
        rim = [point(x, y, z1) for x, y in corners]
        yield rim
        yield [base[i][:3] + rim[i][3:] for i in (3, 2, 1, 0)]
        yield from sides(base, rim)
