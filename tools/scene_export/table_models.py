"""Tables in flight. Measurements are in the original static FRM, before offsets."""

import math
from typing import NamedTuple

import numpy as np

import seating


class Table(NamedTuple):
    size: tuple[int, int]
    # Back, left, front and right corners of the painted top, in winding order.
    rim: tuple[tuple[int, int], ...]
    height: float
    edge: int
    kind: str
    # Left, front and right leg ends, where the visible sides meet the floor.
    feet: tuple[tuple[int, int], ...] = ()


_LONG = ((104, 1), (2, 27), (24, 45), (126, 18))
_SHORT = ((39, 1), (1, 11), (61, 57), (99, 47))
_METAL = ((62, 1), (1, 16), (17, 29), (78, 14))
_END = ((28, 1), (1, 8), (36, 35), (62, 28))
_BALLS = Table((95, 63), ((68, 1), (2, 17), (27, 38), (92, 21)), 24, 6, "pool",
               ((12, 47), (29, 61), (81, 49)))
TABLES = {
    "tbl1000": Table((50, 48), (), 26, 3, "tripod"),
    "tbl2000": Table((38, 39), (), 22, 3, "spool"),
    "table1": Table((54, 51), ((35, 1), (2, 10), (19, 23), (51, 15)), 28, 3, "post"),
    "table2": Table((53, 51), ((34, 1), (2, 10), (18, 23), (50, 15)), 28, 3, "post"),
    "ltable1": Table((132, 76), _LONG, 29, 2, "brace", ((6, 59), (26, 74), (123, 49))),
    "ltable2": Table((131, 76), _LONG, 31, 3, "wood", ((6, 60), (23, 74), (121, 50))),
    "ltable3": Table((105, 87), _SHORT, 29, 2, "brace", ((5, 42), (61, 85), (96, 77))),
    "ltable5": Table((101, 89), _SHORT, 31, 3, "wood", ((6, 43), (61, 87), (91, 79))),
    "ss101": Table((95, 69), ((63, 2), (2, 17), (26, 37), (87, 22)), 30, 5, "wood",
                   ((1, 48), (26, 67), (88, 51))),
    "ss102": Table((95, 68), ((62, 2), (3, 17), (28, 37), (87, 22)), 28, 5, "wood",
                   ((4, 47), (28, 65), (87, 51))),
    "ss103": Table((82, 62), ((55, 1), (2, 14), (23, 31), (76, 18)), 30, 4, "wood",
                   ((2, 44), (23, 60), (76, 46))),
    "tbl4000": Table((102, 70), ((70, 2), (2, 19), (28, 38), (96, 21)), 30, 5, "bottle",
                     ((2, 49), (27, 68), (95, 51))),
    "tbl3000": Table((92, 75), ((47, 2), (2, 13), (42, 44), (87, 33)), 30, 5, "bottle",
                     ((2, 43), (42, 73), (86, 62))),
    "dskmilt1": Table((82, 55), _METAL, 26, 5, "desk"),
    "dskmilt2": Table((82, 55), _METAL, 26, 5, "desk"),
    "dskmilt3": Table((68, 63), _END, 26, 5, "desk"),
    "dskglow1": Table((67, 63), _END, 26, 5, "desk"),
    "dskglow2": Table((82, 55), _METAL, 26, 5, "desk"),
    "dskglow3": Table((67, 63), _END, 26, 5, "desk"),
    "dskglow4": Table((82, 55), _METAL, 26, 5, "desk"),
    "desk1": Table((84, 59), ((59, 1), (2, 15), (16, 27), (77, 12)), 32, 4, "double"),
    "desk2": Table((68, 63), ((28, 1), (2, 8), (36, 35), (62, 28)), 27, 4, "double"),
    "sttable": Table((69, 62), ((52, 1), (1, 14), (17, 25), (67, 12)), 36, 4, "cabinet"),
    "mdesk1": Table((88, 96), ((16, 11), (7, 16), (72, 64), (82, 61)), 31, 3, "counter"),
    "roltbl01": Table((112, 96), ((35, 1), (1, 10), (75, 68), (109, 60)), 28, 6, "casino"),
    "crptbl01": Table((111, 91), ((41, 2), (2, 13), (64, 63), (105, 52)), 29, 6, "casino"),
    "crptbl06": Table((140, 82), ((116, 1), (1, 32), (24, 52), (133, 21)), 30, 7, "casino"),
    "pooltbl4": _BALLS, "pooltbl5": _BALLS, "pooltbl6": _BALLS,
}
for metal in ("tblmetl", "tblrust"):
    TABLES[metal + "1"] = Table((110, 73), ((80, 1), (2, 21), (27, 41), (105, 21)), 31, 3, "trestle")
    TABLES[metal + "2"] = Table((106 if metal == "tblmetl" else 107, 67),
                                ((80, 1), (2, 21), (27, 40), (104, 21)), 26, 3, "plinth")
    TABLES[metal + "3"] = Table((97, 79), ((46, 1), (2, 13), (46, 47), (91, 35)), 31, 3, "trestle")
    TABLES[metal + "4"] = Table((94, 74) if metal == "tblmetl" else (95, 73),
                                ((46, 1), (2, 13), (46, 47), (91, 35)), 26, 3, "plinth")
for n in range(4):
    source = TABLES["tbl3000" if n % 2 else "tbl4000"]
    TABLES[f"bvs{25+n}"] = source._replace(size=((102, 68), (94, 75), (102, 70), (94, 75))[n], kind="wood",
                                           feet=((2, 47), (27, 66), (95, 49)) if n == 0 else source.feet)

# Consecutive numbered slices. Each tuple gives left, top, width and
# height in the whole painting. Only a complete matching seam qualifies.
CUTS = {
    "ltable3": ((0, 0, 43, 61), (43, 1, 62, 86)),
    "ltable5": ((0, 0, 42, 60), (42, 4, 59, 85)),
    "mdesk1": ((0, 0, 44, 77), (44, 30, 44, 66)),
    "roltbl01": ((0, 5, 16, 48), (16, 1, 16, 65), (32, 0, 16, 78), (48, 9, 16, 81), (64, 21, 48, 75)),
    "crptbl01": ((0, 7, 16, 47), (16, 3, 16, 64), (32, 0, 16, 79), (48, 4, 16, 87), (64, 17, 47, 74)),
    "crptbl06": ((0, 19, 48, 63), (48, 15, 16, 63), (64, 6, 32, 68), (96, 3, 16, 63), (112, 0, 28, 62)),
}
# Separate depth fragments already printed on the end of the complete desk.
ENDS = {"desk2": ("desk2_b", 39, 11, 29, 52), "dskmilt3": ("dskml3_b", 38, 8, 30, 54),
        "dskglow1": ("dskgl1_b", 38, 8, 29, 54), "dskglow3": ("dskgl3_b", 38, 8, 29, 54)}


def piece_names(name):
    if name not in CUTS:
        return (name,)
    digits = 2 if name[-2].isdigit() else 1
    start = int(name[-digits:])
    return tuple(f"{name[:-digits]}{start+i:0{digits}d}" for i in range(len(CUTS[name])))


NAMES = {part for name in TABLES for part in piece_names(name)} | {row[0] for row in ENDS.values()}


class Fit(NamedTuple):
    meshes: dict
    members: set
    props: set
    rests: set


def fit(builder):
    """Only replace complete, static paintings. Keep the donor's game view and lifts."""
    from f2lib import ids, map as mapfile
    from fp import proj, props

    parts = {}
    hidden = set(builder.hidden)
    lifted = {row[0] for row in builder.lifts}
    decals = {row[4]: i for i, row in enumerate(builder.decals)}
    combined = [set(group) for group in builder.prop_members if len(group) > 1]

    def add(obj, frm, order, board=None):
        if obj.obj_type not in (ids.OBJ_TYPE_ITEM, ids.OBJ_TYPE_SCENERY) or frm.frame_count != 1 or frm.direction_count != 1:
            return
        name = (builder.gf.art.name(obj.fid) or "").lower().removesuffix(".frm")
        if name in NAMES:
            piece = builder.piece(obj, frm, order, board)
            parts[name, piece.x, piece.y] = piece

    for board, (obj, frm, order) in enumerate(builder.card_info):
        if board not in lifted and board not in builder.set_boards:
            add(obj, frm, order, board)
    for face, frm, _ in builder.panels:
        wall = builder.sheet_rows.get(id(face))
        if wall is not None and builder.walls[wall][10] == 0 and wall not in builder.hidden_walls:
            add(face.obj, frm, face.order)
    for obj, frm, order, _ in builder.things + builder.decal_info:
        serial = builder.serial[id(obj)]
        if serial in decals and decals[serial] not in builder.fly_decals:
            add(obj, frm, order)

    meshes, members, images = {}, set(), {}
    first_new_sprite = len(builder.sprites)
    for (name, x, y), piece in parts.items():
        profile = TABLES.get(name)
        if not profile:
            continue
        cuts = CUTS.get(name, ((0, 0, *profile.size),))
        y -= cuts[0][1]
        pieces = [parts.get((part, x+dx, y+dy)) for part, (dx, dy, _, _) in zip(piece_names(name), cuts)]
        if any(p is None or p.index.shape != (h, w) for p, (_, _, w, h) in zip(pieces, cuts)):
            continue
        if name in ENDS:
            other, dx, dy, w, h = ENDS[name]
            part = parts.get((other, x+dx, y+dy))
            if part and part.index.shape == (h, w):
                pieces.append(part)
        serials = [builder.serial[id(p.obj)] for p in pieces]
        if any(not group.isdisjoint(serials) and not group.issubset(serials) for group in combined):
            continue
        # The game already lifts loose items. Fit to that support height,
        # never change the game's card position. Reject conflicting levels.
        heights = set().union(*(builder.occupied_tops.get(s, ()) for s in serials))
        if len(heights) > 1:
            continue
        if heights:
            height = heights.pop() * proj.HPX
            if abs(height - profile.height) > 4:
                continue
            profile = profile._replace(height=height)
        if name not in images:
            index, rgba, _, _ = props.compose(pieces[:len(cuts)])
            if index.shape[::-1] != profile.size or not index.any():
                continue
            images[name] = material(TABLES[name], index, rgba)
        ax, ay = proj.hex_px(piece.obj.tile)
        sprite = builder.sprite(images[name], x - round(ax), y - round(ay))
        if sprite >= first_new_sprite:
            builder.fly_sprites.add(sprite)
        meshes[serials[0]] = (profile, sprite, *builder.anchor(piece.obj))
        members.update(serials)
        for part, serial in zip(pieces, serials):
            if part.board is not None and part.board not in hidden:
                builder.forced_boards.add(part.board)
            if serial in decals and part.obj.flags & mapfile.OBJECT_FLAT:
                builder.fly_decals.add(decals[serial])

    return Fit(meshes, members,
               {i for i, group in enumerate(builder.prop_members) if members.issuperset(group)},
               {i for i, group in builder.rest_members.items() if members.issuperset(group)})


# Texture rectangles of objects painted above the top. Stand them on that
# surface once and sample neighbouring paint for the patch they uncover.
CLUTTER = {
    ("bottle", 102): ((46, 10, 51, 21),),
    ("bottle", 92): ((43, 13, 48, 23),),
    ("cabinet", 69): ((10, 8, 16, 19), (17, 6, 23, 16), (24, 5, 30, 16)),
    ("counter", 88): ((12, 1, 28, 17),),
}


def material(profile, index, rgba):
    """First panel for cutouts and accessories, second for solid surfaces."""
    from fp import light

    cut = rgba.copy()
    solid = rgba.copy()
    if profile.feet:
        cut[light.outer_dark(index)] = 0
        # The far legs and the floor shadow also appear between the front
        # legs in the painting. Keep only the paint belonging to each side.
        y, x = np.indices(index.shape)
        on_leg = np.zeros(index.shape, bool)
        radius = {"brace": 2, "bottle": 2, "wood": 3, "pool": 5}[profile.kind]
        for (fx, fy), (_, top) in zip(profile.feet, profile.rim[1:]):
            on_leg |= (abs(x - fx) <= radius) & (y <= fy) & (y >= top)
        if profile.kind == "pool":
            on_leg |= (abs(x - 55) <= 5) & (y <= 56)
        left, front, right = profile.rim[1:]
        edge = np.interp(x, [left[0], front[0], right[0]], [left[1], front[1], right[1]])
        cut[~on_leg & (y > edge + profile.edge + (8 if profile.kind == "brace" else 1))] = 0
        # A floor-shadow outline leaves isolated single-pixel dashes on
        # these strips. Retain the pixels connected to the apron above.
        opaque = cut[..., 3] > 0
        connected = opaque & (y <= edge + profile.edge)
        for _ in range(round(profile.height)):
            above = np.pad(connected[:-1], ((0, 0), (1, 1)))
            connected[1:] |= opaque[1:] & (above[:, :-2] | above[:, 1:-1] | above[:, 2:])
        cut[~connected] = 0
        solid = cut.copy()
    for a, b, c, d in CLUTTER.get((profile.kind, profile.size[0]), ()):
        # A one-pixel fringe of the bottle extends beyond its central strip.
        margin = int(profile.kind == "bottle")
        solid[b-margin:d, a-margin:c+margin] = 0
    filled = seating.material(solid, "solid") if solid[..., 3].any() else rgba.copy()
    for fx, fy in profile.feet:
        # Keep a continuous central strip, including the dark tips of legs.
        strip = np.s_[fy-round(profile.height)+profile.edge:fy+1, fx-1:fx+2]
        cut[strip] = filled[strip]
    return np.concatenate((cut, filled), axis=1)


def faces(proj, profile, sprite, u, v):
    """Dimension the ground footprint from the two visible top edges."""
    _, sx, sy, _, _, ox, oy = sprite
    w, h = profile.size
    height, kind = profile.height, profile.kind
    if profile.rim:
        back, left, front, right = profile.rim
        cx, cy = (back[0] + front[0]) / 2, (back[1] + front[1]) / 2
        length = (right[0] - front[0]) / abs(proj.squ[0])
        depth = (front[0] - left[0]) / proj.sqv[0]
    else:
        cx, cy = w / 2, (10 if kind == "tripod" else 8)
        length = depth = w / proj.bbpx
    du, dv = proj.delta_to_ground(ox + cx, oy + cy + height)
    u, v = u + du, v + dv

    def vertex(a, b, z, pixel, cut=False):
        x, y = pixel
        return (u + a, v + b, z / proj.hpx, sx + (0 if cut else w) + min(max(.5, x + .5), w - .5),
                sy + min(max(.5, y + .5), h - .5))

    def ring(bounds, z, pixels, cut=False):
        a, b, c, d = bounds
        return [vertex(x, y, z, pixel, cut)
                for (x, y), pixel in zip(((a, c), (b, c), (b, d), (a, d)), pixels)]

    def sides(base, rim):
        # Mirror the two exposed sides onto the far sides.
        for i, j, a, b in ((0, 1, 3, 2), (1, 2, 1, 2), (2, 3, 2, 3), (3, 0, 2, 1)):
            yield [base[i][:3] + base[a][3:], base[j][:3] + base[b][3:],
                   rim[j][:3] + rim[b][3:], rim[i][:3] + rim[a][3:]]

    def slab(bounds, z0, z1, pixels, thickness, cut=False):
        rim = ring(bounds, z1, pixels, cut)
        base = ring(bounds, z0, [(x, y + thickness) for x, y in pixels], cut)
        yield rim
        yield [b[:3] + r[3:] for b, r in zip(base, rim)][::-1]
        yield from sides(base, rim)

    def box(bounds, z0, z1, patch, cut=False):
        a, b, c, d = patch
        yield from slab(bounds, z0, z1, ((a, b), (a, b), (c, b), (a, b)), d - b, cut)

    def cylinder(radius, z0, z1, centre, extent, body, count):
        # The drum rim and the grain on the top have different projections.
        caps, walls = [], []
        for i in range(count):
            angle = i * math.tau / count
            x, y = math.cos(angle), math.sin(angle)
            dx = (proj.squ[0] * x + proj.sqv[0] * y) / proj.bbpx
            dy = (proj.squ[1] * x + proj.sqv[1] * y) / math.hypot(proj.squ[1], proj.sqv[1])
            pixel = centre[0] + dx * extent[0], centre[1] + dy * extent[1]
            caps.append(vertex(radius * x, radius * y, z1, pixel))
            a, b, c, d = body
            tx = a + (c - a) * (dx + 1) / 2
            walls.append([vertex(radius * x, radius * y, z, (tx, ty)) for z, ty in ((z0, d), (z1, b))])
        for i in range(0, count, 2):
            cap = [vertex(0, 0, z1, centre), caps[i], caps[i+1], caps[(i+2) % count]]
            yield cap
            yield [(a, b, z0 / proj.hpx, x, y) for a, b, _, x, y in cap[::-1]]
        for i, (foot, top) in enumerate(walls):
            next_foot, next_top = walls[(i+1) % count]
            yield [foot, next_foot, next_top, top]

    x, y = length / 2, depth / 2
    low = height - profile.edge
    if kind in ("tripod", "spool"):
        yield from cylinder(x, low, height, (cx, cy), (cx-1, cy-1),
                            (12, 19, 34, 21) if kind == "tripod" else (10, 14, 26, 16), 16)
        if kind == "spool":
            yield from cylinder(x, 0, 3, (19, 30), (18, 8), (10, 35, 26, 37), 16)
            yield from cylinder(x * .48, 3, low, (19, 21), (8, 2), (10, 17, 27, 24), 8)
        else:
            yield from box((-.034, .034, -.034, .034), 2, low, (24, 23, 27, 33))
            for i in range(3):
                angle = math.tau * i / 3
                dx, dy = math.cos(angle), math.sin(angle)
                for quad in box((-.03, .39, -.036, .036), 0, 2, (26, 34, 48, 37)):
                    yield [(u + (a-u)*dx - (b-v)*dy, v + (a-u)*dy + (b-v)*dx, *rest)
                           for a, b, *rest in quad]
        return

    yield from slab((-x, x, -y, y), low, height, profile.rim, profile.edge)
    if profile.feet:
        bounds = (-x+.03, x-.03, -y+.03, y-.03)
        feet = (back, *profile.feet)
        base = ring(bounds, 0, feet, True)
        rim = ring(bounds, low, [(a, b-low) for a, b in feet], True)
        yield from sides(base, rim)
    elif kind == "post":
        yield from box((-.022, .022, -.022, .022), 2, low, (26, 23, 28, 35))
        yield from cylinder(.19, 0, 2, (26, 41), (10, 4), (18, 42, 34, 44), 12)
    elif kind in ("cabinet", "counter"):
        yield from slab((-x+.025, x-.025, -y+.025, y-.025), 0, low,
                        [(a, b+profile.edge) for a, b in profile.rim], low)
    else:
        # Drawers, ends and trestles run along the longer axis.
        across = length >= depth
        a, b = (x, y) if across else (y, x)

        def bounds(l, r, t, s):
            return (l, r, t, s) if across else (t, s, l, r)

        if kind == "casino":
            # Recess the body below the lip and let the painted foot project.
            foot = ((33, 32), (15, 39), (72, 92), (91, 86)) if w == 112 else (
                ((41, 32), (16, 42), (64, 87), (89, 80)) if w == 111 else
                ((97, 32), (17, 54), (32, 78), (117, 54)))
            yield from slab(bounds(-a*.8, a*.8, -b*.69, b*.69), 0, 4, foot, 3)
            yield from slab(bounds(-a*.77, a*.77, -b*.63, b*.63), 4, low,
                            [(tx, ty-low+4) for tx, ty in foot], low-4)
        elif kind in ("desk", "double"):
            drawer = .32 if kind == "desk" else .26
            base = 4 if kind == "desk" else 0
            # Reuse the end panel inside the knee opening, never the drawers.
            end = (left, front) if across else (front, right)
            face = (front, right) if across else (left, front)

            def edge(f):
                return tuple(p + (q-p) * f for p, q in zip(*face))

            for start, stop in ((0, drawer), (1-drawer, 1)):
                if kind == "desk" and start:
                    continue
                l, r = 2*a*start-a, 2*a*stop-a
                if across:
                    l, r = -r, -l
                block = bounds(l+.025, r-.025, -b+.03, b-.03)
                patch = (4, 31, 13, 42) if across else (39, 39, 59, 54)
                for i, quad in enumerate(box(block, base, low, patch)):
                    if i >= 2:
                        corners = (edge(start), edge(stop)) if i == (4 if across else 3) else end
                        if i in (2, 5):
                            corners = corners[::-1]
                        quad = [point[:3] + (sx+w+tx+.5, sy+min(h-.5, ty+rise+.5))
                                for point, (tx, ty), rise in zip(quad, corners + corners[::-1],
                                                                (height-base,)*2 + (profile.edge,)*2)]
                    yield quad
            if kind == "desk":
                for start in (-a+.02, a-.06):
                    yield from box(bounds(start, start+.04, -b+.02, b-.02), 0, low,
                                   (4, 31, 13, 42) if across else (39, 39, 59, 54))
        elif kind == "plinth":
            # The painted shadow hides the upright. Borrow dark metal from
            # inside the tabletop and keep the bright strip on the foot.
            foot = (36, 56, 43, 58) if across else (61, 60, 65, 62)
            yield from box(bounds(-a*.78, a*.78, -b*.78, b*.78), 0, 3, foot)
            yield from box(bounds(-a*.6, a*.6, -b*.4, b*.4), 3, low, (38, 14, 63, 26))
        elif kind == "trestle":
            patch = (34, 61, 39, 64) if across else (77, 63, 81, 66)
            for foot in (-a*.65, a*.65):
                yield from box(bounds(foot-.035, foot+.035, -b*.85, b*.85), 0, 3, patch)
                yield from box(bounds(foot-.035, foot+.035, -.04, .04), 3, low, patch)
            yield from box(bounds(-a*.65, a*.65, -.03, .03), 1, 3, patch)

    for a, b, c, d in CLUTTER.get((kind, w), ()):
        du, dv = proj.delta_to_ground((a+c)/2-cx, d-cy)
        r = (c-a) / 140
        yield from box((du-r, du+r, dv-r, dv+r), height, height+d-b, (a, b, c-1, d-1), True)
