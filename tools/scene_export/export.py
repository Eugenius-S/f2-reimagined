#!/usr/bin/env python3
"""Export Fallout 2 CE scenes, one per map elevation, from read-only DAT archives."""

from __future__ import annotations

import argparse
import gzip
import hashlib
import json
import os
import re
import stat
import sys
from pathlib import Path

from PIL import Image

sys.dont_write_bytecode = True

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE / "vendor"))

from f2lib import Dat2, GameFiles, MapFile, ids  # noqa: E402
from f2lib.gamefiles import norm  # noqa: E402
from f2lib import map as mapfile  # noqa: E402
from fp import boxes, light, proj, tents, things, walls  # noqa: E402
from fp.scene import SceneBuilder as DonorSceneBuilder  # noqa: E402
from baked_sidecar import VERSION as BAKED_SIDECAR_VERSION  # noqa: E402
FIXED_CARD_FRMS = frozenset(
    name.lower() for name in json.loads(
        (Path(__file__).resolve().parent / "shapes" / "fixed_cards.json").read_text(encoding="utf-8"))["frms"])
from baked_sidecar import baked_objects, decode_baked_sidecar, encode_baked_sidecar  # noqa: E402
from floor_sidecar import VERSION as FLOOR_SIDECAR_VERSION  # noqa: E402
from floor_sidecar import decode_floor_sidecar, encode_floor_sidecar  # noqa: E402
from floor_receiver import FILENAME as FLOOR_RECEIVER_FILE, floor_receiver, write_floor_receiver  # noqa: E402
from roof_fringe import belt_art, narrow_cap_span, tent_roofs, wall_body, write_fringe_art  # noqa: E402
from projection_sidecar import VERSION as PROJECTION_SIDECAR_VERSION  # noqa: E402
from projection_sidecar import decode_projection_sidecar, encode_projection_sidecar  # noqa: E402
from wall_sidecar import VERSION as WALL_SIDECAR_VERSION  # noqa: E402
from wall_sidecar import decode_wall_sidecar, encode_wall_sidecar, wall_slabs  # noqa: E402
from wall_sidecar import BATCH as WALL_BATCH, HEADER as WALL_HEADER, MAGIC as WALL_MAGIC  # noqa: E402
from wall_sidecar import VERTEX as WALL_VERTEX  # noqa: E402
from shadow_sidecar import VERSION as SHADOW_SIDECAR_VERSION  # noqa: E402
from shadow_sidecar import decode_shadow_sidecar, encode_shadow_sidecar  # noqa: E402

import seating  # noqa: E402
import table_models  # noqa: E402

EXPORTER_VERSION = "1.24.0"
DONOR_REVISION = "0da1cd449f1dc7f2f6986ff7e8728a4b6ae20584"
DEFAULT_MAP = "kladwtwn"
# Map groups for --maps: every elevation each map has.
MAP_GROUPS = {
    "klamath": ("kladwtwn", "klatrap", "klacanyn", "klagraz", "klamall", "klaratcv", "klatoxcv"),
    # Arroyo, the game's opening area: temple, caves, both village maps,
    # bridge, wilderness, dead brahmin (the game's maps/ar*.map files).
    "arroyo": ("arcaves", "arvillag", "arvill2", "arbridge", "argarden", "ardead", "artemple"),
    # The starting vault: its screens (monitr, bvs, comp arts) carry live
    # cycling colours, unlike Klamath's dead ones (task 050).
    "vault15": ("vault15",),
    # Den: business and residential streets, the slave run's open ground
    # (the game's maps/den*.map files).
    "den": ("denbus1", "denbus2", "denres1", "dnslvrun"),
    # Modoc and the Ghost Town: the town, the farms, the well, the ghost
    # farm and its caves (the game's maps/mod*.map and gst*.map files).
    "modoc": ("modmain", "modinn", "modbrah", "modgard", "modshit", "modwell", "gstfarm", "gstcav1", "gstcav2"),
    # Vault City and the raiders: the concrete town and the vault's own
    # corridors, the raiders' cave camp (the game's maps/vcty*.map and
    # raiders*.map files).
    "vaultcity": ("vctyctyd", "vctydwtn", "vctycocl", "vctyvlt", "raiders1", "raiders2"),
    # Gecko: the settlement, the power plant, the junkyard and the access
    # tunnels (the game's maps/geck*.map files).
    "gecko": ("gecksetl", "geckpwpl", "geckjunk", "gecktunl"),
    # Broken Hills: the two town maps and the surrounding desert and
    # mountain (the game's maps/broken*.map and bhrnd*.map files).
    "brokenhills": ("broken1", "broken2", "bhrnddst", "bhrndmtn"),
    # New Reno: the four streets, the chop shop, Golgatha, the stables, the
    # boxing arena, the VIP basement (the game's maps/newr*.map files).
    "newreno": ("newr1", "newr2", "newr3", "newr4", "newr1a", "newr2a", "newrcs", "newrgo", "newrst", "newrba", "newrvb"),
    # Redding: downtown, the mine entrance and tunnels, the downtown
    # tunnels, the Wanamingo mine (the game's maps/red*.map files).
    "redding": ("reddown", "redment", "reddtun", "redmtun", "redwame", "redwan1"),
    # NCR and the ruined Vault 15 levels (the game's maps/ncr*.map and
    # v15*.map files). vault15 is also part of the Vault City group.
    "ncr": ("ncr1", "ncr2", "ncr3", "ncr4", "ncrent", "v15ent", "v15sent", "vault15"),
    # Vault 13 and the Sierra Army Depot: the vault's entrance and levels,
    # the depot's surface bunker and its underground levels (the game's
    # maps/v13*.map and depol*.map files).
    "vault13depot": ("v13ent", "vault13", "depolv1", "depolva", "depolvb"),
    # San Francisco and Navarro: Chinatown, the docks, the tanker, the
    # shuttle, the Elronologists' base and the Navarro base (the game's
    # maps/sf*.map files and navarro.map).
    "sanfran": ("sfdock", "sfchina", "sfchina2", "sftanker", "sfshutl1", "sfshutl2", "sfelronb", "navarro"),
    # The Mariposa military base: the surface entrance and the underground
    # levels (the game's maps/mb*.map files).
    "militarybase": ("mbclose", "mbase12", "mbase34"),
    # The desert and coast random encounters: open sand, rocks, coastline
    # and water edges (the game's maps/desert*.map, desrt*.map and
    # coast*.map files).
    "encdesertcoast": ("desert1", "desert2", "desert3", "desert4", "desert5", "desert6", "desert7", "desert8", "desert9", "desrt10", "desrt11", "desrt12", "desrt13", "coast1", "coast2", "coast3", "coast4", "coast5", "coast6", "coast7", "coast8", "coast9", "coast10", "coast11", "coast12"),
    # The city, cave and mountain random encounters: ruined streets, caves
    # and mountain paths (the game's maps/city*.map, cave*.map and
    # mountn*.map files).
    "enccitycave": ("city1", "city2", "city3", "city4", "city5", "city6", "city7", "city8", "cave0", "cave1", "cave2", "cave3", "cave4", "cave5", "cave6", "cave7", "mountn1", "mountn2", "mountn3", "mountn4", "mountn5", "mountn6"),
    # The special encounters, the fixed encounters and the car's map: the
    # whale, the cafe, the bridge, the shuttle and the rest (the game's
    # maps/rnd*.map, enc*.map, cowbomb.map and cardesrt.map files).
    "encspecial": ("rndwhale", "rndtinwd", "rndbhead", "rndshutl", "rnduvilg", "rndbridg", "rndcafe", "rndholy1", "rndholy2", "rndforvr", "rndtoxic", "rndparih", "rndexcow", "rndbess", "encdet", "encdock", "encfite", "encgd", "encpres", "encrctr", "enctrp", "cowbomb", "cardesrt"),
}
# --maps rp: the maps only the Restoration Project ships (its restored areas and the
# original maps it brings back). Not part of "all": a vanilla game has none of them.
RP_MAPS = ("abbasem", "abbey", "abundgr", "easter", "epamain1", "epamain2", "epasl", "epax", "gammovie", "gcenclen", "hubstash", "merchant", "safehs1", "safehs2", "safehs3", "sfsheng", "sfsub", "slvcamp", "tribe01", "tribe02", "v13_orig", "v15_orig", "vill", "vilmerch")
# What every export writes whatever the map holds (SceneBuilder.export and export_scene); the scene's own
# files name the rest (scene_references). A cache is complete only with all of them (task 293).
REQUIRED_OUTPUT_FILES = frozenset({"scene.json", "tiles.png", "light.png", "floor.bin", "walls.bin", "baked.bin",
                                   "projection.bin", "shadows.bin"})
EXPECTED_OUTPUT_FILES = {"scene.json", "provenance.json", "floor.bin", "walls.bin", "projection.bin", "baked.bin",
                         "shadows.bin", "tiles.png", "light.png", "rock.png", "roof_fringe.png", FLOOR_RECEIVER_FILE}


def choose_source(key, sources):
    """Return the first matching configured CE source, already high-to-low."""
    for kind, name, source in sources:
        if source.has(key):
            return (kind, name, source)
    return None


def sha256_file(path: Path) -> str:
    digest = hashlib.sha256()
    with path.open("rb") as stream:
        for block in iter(lambda: stream.read(1024 * 1024), b""):
            digest.update(block)
    return digest.hexdigest()


def canonical_resource(path: str) -> str:
    key = norm(path)
    if not key or any(part in (".", "..") for part in key.split("/")):
        raise ValueError(f"unsafe game resource path: {path!r}")
    return key


def is_link_or_reparse_point(path: Path) -> bool:
    try:
        st = path.lstat()
    except FileNotFoundError:
        return False
    return stat.S_ISLNK(st.st_mode) or bool(
        getattr(st, "st_file_attributes", 0) & stat.FILE_ATTRIBUTE_REPARSE_POINT)


def known_output_file(name: str) -> bool:
    return name in EXPECTED_OUTPUT_FILES or re.fullmatch(r"sprites\d+\.png", name) is not None


def validate_output_contents(out_dir: Path) -> None:
    """Reject files SceneBuilder might otherwise delete or follow unexpectedly."""
    if not out_dir.exists():
        return
    for entry in out_dir.iterdir():
        if is_link_or_reparse_point(entry):
            raise ValueError(f"symlink or reparse point is not allowed in export directory: {entry.name}")
        if not known_output_file(entry.name) or not entry.is_file():
            raise ValueError(f"unexpected export directory entry: {entry.name}")


def patch_paths(game_root: Path, template: str) -> list[Path]:
    """Match game.cc's PatchFile loop, stopping at the first absent source."""
    placeholders = list(re.finditer(r"%0?\d*d", template))
    if len(placeholders) > 1 or "%" in re.sub(r"%0?\d*d", "", template):
        raise ValueError(f"unsupported ddraw.ini [Misc] PatchFile template: {template!r}")
    paths = []
    for index in range(1000):
        filename = template % index if placeholders else template
        path = Path(filename)
        if not path.is_absolute():
            path = game_root / path
        if not path.is_file():
            break
        paths.append(path)
        if not placeholders:
            break
    return paths


def parse_ini(path: Path) -> dict[str, dict[str, str]]:
    sections: dict[str, dict[str, str]] = {}
    section = ""
    for raw in path.read_text(encoding="cp1252").splitlines():
        line = raw.strip()
        if not line or line.startswith((";", "#")):
            continue
        if line.startswith("[") and "]" in line:
            section = line[1:line.index("]")].strip().lower()
            sections.setdefault(section, {})
            continue
        if "=" in line and section:
            key, value = line.split("=", 1)
            sections[section][key.strip().lower()] = value.strip().strip('"')
    return sections


class ResourceSource:
    """Read-only directory or DAT source with engine-style member lookup."""

    def __init__(self, name: str, path: Path):
        self.name = name
        self.path = path
        self.archive = Dat2(path) if path.is_file() else None
        self.is_directory = path.is_dir()
        if self.archive is None and not self.is_directory:
            raise FileNotFoundError(f"configured resource source is not a file or directory: {path}")
        self._cache: dict[str, Path | None] = {}

    def _resolve(self, key: str) -> Path | None:
        if key in self._cache:
            return self._cache[key]
        current = self.path
        for part in key.split("/"):
            try:
                entries = {entry.name.lower(): entry for entry in current.iterdir()}
            except (FileNotFoundError, NotADirectoryError):
                current = None
                break
            current = entries.get(part)
            if current is None:
                break
        result = current if current is not None and current.is_file() else None
        self._cache[key] = result
        return result

    def has(self, key: str) -> bool:
        return self.archive.has(key) if self.archive is not None else self._resolve(key) is not None

    def read(self, key: str) -> bytes:
        if self.archive is not None:
            return self.archive.read(key)
        # The game writes some loose files gzipped (critter protos while it is
        # played) and reads them back as plain ones.
        data = self._resolve(key).read_bytes()
        return gzip.decompress(data) if data[:2] == b"\x1f\x8b" else data

    def find(self, key: str) -> str:
        return f"dat://{self.name}/{key}" if self.archive is not None else os.fspath(self._resolve(key))

    def listdir(self, key: str) -> list[str]:
        if self.archive is not None:
            prefix = key.rstrip("/") + "/" if key else ""
            names = set()
            for name in self.archive.entries:
                if name.startswith(prefix):
                    tail = name[len(prefix):]
                    if tail:
                        names.add(tail.split("/", 1)[0])
            return list(names)
        directory = self.path if not key else self._resolve_directory(key)
        if directory is None:
            return []
        try:
            return [entry.name.lower() for entry in directory.iterdir()]
        except (FileNotFoundError, NotADirectoryError):
            return []

    def _resolve_directory(self, key: str) -> Path | None:
        current = self.path
        for part in key.split("/"):
            try:
                entries = {entry.name.lower(): entry for entry in current.iterdir()}
            except (FileNotFoundError, NotADirectoryError):
                return None
            current = entries.get(part)
            if current is None or not current.is_dir():
                return None
        return current


def configured_sources(game_root: Path):
    config_path = game_root / "fallout2.cfg"
    if not config_path.is_file():
        raise FileNotFoundError(f"CE resource order requires {config_path}")
    cfg = parse_ini(config_path)
    system = cfg.get("system", {})

    def configured_path(key: str, default: str) -> Path | None:
        value = system.get(key, default).strip()
        if not value:
            return None
        path = Path(value)
        return path if path.is_absolute() else game_root / path

    patch_template = "patch%03d.dat"
    ddraw_path = game_root / "ddraw.ini"
    if ddraw_path.is_file():
        patch_template = parse_ini(ddraw_path).get("misc", {}).get("patchfile", patch_template) or patch_template

    patch_chain = patch_paths(game_root, patch_template)
    master_dat = configured_path("master_dat", "master.dat")
    critter_dat = configured_path("critter_dat", "critter.dat")
    for path in (master_dat, critter_dat):
        if path is None or not path.exists():
            raise FileNotFoundError(f"required CE DAT source missing: {path}")

    # CE opens low-priority sources first; dbOpen prepends each source.
    # Return the final chain head-to-tail (highest priority first).
    paths: list[tuple[str, Path]] = []
    for key in ("master_patches", "critter_patches"):
        path = configured_path(key, "")
        if path is not None and path.exists():
            paths.append((key, path))

    # sfall_ext.cc opens the listed mods in file order and skips missing
    # entries, so the last listed mod has the highest priority.
    mods_dir = game_root / "mods"
    mods_order = mods_dir / "mods_order.txt"
    mod_paths: list[Path] = []
    if mods_order.is_file():
        for raw in mods_order.read_text(encoding="cp1252").splitlines():
            if ";" in raw or "#" in raw:
                continue
            entry = raw.strip()
            if entry and (mods_dir / entry).exists():
                mod_paths.append(mods_dir / entry)
    elif mods_dir.is_dir() and any(mods_dir.glob("*.dat")):
        raise ValueError("mods/*.dat exists but mods/mods_order.txt is missing; refusing to guess CE mod order")

    paths.extend((f"mods/{path.name}", path) for path in reversed(mod_paths))
    paths.extend((path.name, path) for path in reversed(patch_chain))
    for key, default in (("ce.dat", "ce.dat"), ("f2_res_dat", "f2_res.dat")):
        path = game_root / default if key == "ce.dat" else configured_path(key, default)
        if path is not None and path.exists():
            paths.append((path.name, path))
    paths.extend((("critter_dat", critter_dat), ("master_dat", master_dat)))
    # xfileOpen falls back to the process working directory after exhausting
    # the registered xbase chain. CE runs with the game root as cwd.
    paths.append(("cwd_fallback", game_root))

    sources = []
    for name, path in paths:
        source = ResourceSource(name, path)
        kind = "directory" if source.is_directory else "archive"
        sources.append((kind, name, source))
    config_hashes = {config_path.name: sha256_file(config_path)}
    if ddraw_path.is_file():
        config_hashes[ddraw_path.name] = sha256_file(ddraw_path)
    if mods_order.is_file():
        config_hashes["mods/mods_order.txt"] = sha256_file(mods_order)
    return sources, config_hashes


class ReadOnlyGameFiles(GameFiles):
    """GameFiles-compatible reader following the active CE source configuration."""

    def __init__(self, game_root: Path):
        self.game_root = game_root
        self.sources, self.config_hashes = configured_sources(game_root)
        self.archives = [(name, source.archive) for kind, name, source in self.sources if source.archive is not None]
        self._reads: dict[str, dict[str, str]] = {}
        # A concrete base is passed so GameFiles never calls resolve_game().
        super().__init__(base=os.fspath(game_root))

    def close(self):
        for _, archive in self.archives:
            archive.close()

    def _winner(self, path: str):
        key = canonical_resource(path)
        winner = choose_source(key, self.sources)
        if winner is None:  # a probe that missed shapes the scene too: the file turning up later must rebuild it
            self._reads.setdefault(key, {"source": "missing"})
        return key, winner

    def find(self, path):
        key, winner = self._winner(path)
        if winner is None:
            return None
        _, _, source = winner
        return source.find(key)

    def exists(self, path):
        return self._winner(path)[1] is not None

    def read(self, path):
        key, winner = self._winner(path)
        if winner is None:
            raise FileNotFoundError(f"not in selected game data: {path}")
        kind, name, source = winner
        data = source.read(key)
        record = {"source": f"{kind}:{name}", "sha256": hashlib.sha256(data).hexdigest()}
        prior = self._reads.setdefault(key, record)
        if prior != record:
            raise RuntimeError(f"resource source changed during export: {key}")
        return data

    def listdir(self, path=""):
        key = canonical_resource(path) if path else ""
        names = set()
        for _, _, source in self.sources:
            names.update(source.listdir(key))
        return sorted(names)


class SceneBuilder(DonorSceneBuilder):
    def build_objects(self):
        super().build_objects()
        self.fly_walls = []
        self.restore_panels()
        self.build_seats()
        self.tables = table_models.fit(self)

    def build_seats(self):
        # A fitted box still supplies the regular camera, lighting and collision.
        # A card with no box gets the existing flight-only skip in baked.bin.
        self.seats = {}
        hidden = set(self.hidden)
        fitted = {row[3] for row in self.props}
        lifted = {row[0] for row in self.lifts}
        materials = {}
        first_new_sprite = len(self.sprites)

        def fit(obj, frm):
            if obj.obj_type != ids.OBJ_TYPE_SCENERY or frm.frame_count != 1 or frm.direction_count != 1:
                return False
            name = (self.gf.art.name(obj.fid) or "").lower()
            profile = seating.SEATS.get(name.removesuffix(".frm"))
            if not profile or frm.size() != profile.size:
                return False
            ox, oy = frm.placement(obj.rotation, 0, obj.x, obj.y)[:2]
            if name not in materials:
                rgba = frm.rgba(self.gf.palette.glow_sprite)
                shadow = light.painted_shadow(frm.frame().array(), frm.placement()[1])
                if shadow is not None:
                    rgba[shadow] = 0
                if not rgba[..., 3].any():
                    return False
                materials[name] = seating.material(rgba, profile.kind, profile.feet)
            sprite = self.sprite(materials[name], ox, oy)
            # A cutout can reuse a regular sprite. Never move it to the
            # flight page and repack all the ordinary camera's texels.
            if sprite >= first_new_sprite:
                self.fly_sprites.add(sprite)
            self.seats[self.serial[id(obj)]] = (profile, sprite, *self.anchor(obj))
            return True

        for board, (obj, frm, _) in enumerate(self.card_info):
            if board in lifted or board in self.set_boards or (board in hidden and board not in fitted):
                continue
            if fit(obj, frm) and board not in hidden:
                self.forced_boards.add(board)
        # Some pews are fitted from thin panels. Keep the exact link to their
        # old anonymous box, including copies cut back by keep_apart.
        for face, frm, _ in self.panels:
            wall = self.sheet_rows.get(id(face))
            if wall is not None and self.walls[wall][10] == 0 and wall not in self.hidden_walls:
                fit(face.obj, frm)
        self.seat_props = {i for i, wall in self.prop_sheets.items() if self.walls[wall][8] in self.seats}
        # A low seat can be laid flat by the paint-order fit, without a
        # map FLAT flag. Leave its baked mode alone for the regular camera.
        decals = {row[4] for row in self.decals}
        for obj, frm, _, _ in self.things:
            if self.serial[id(obj)] in decals:
                fit(obj, frm)
        for obj, frm, _, decal in self.decal_info:
            # CE's own FLAT flag still controls these in the regular camera.
            if decal not in self.fly_decals and fit(obj, frm):
                self.fly_decals.add(decal)

    def restore_panels(self):
        """FLAT also controls Classic's paint order. Stand full-height sections
        only where their own art continues a solid wall, in flight alone."""
        pending = []
        for obj, frm, order, decal in self.decal_info:
            if obj.obj_type != ids.OBJ_TYPE_WALL or obj.flags & mapfile.OBJECT_NO_BLOCK or frm.frame_count != 1:
                continue
            art, sprite = self.art_of(obj, frm)
            axis, source, faces = walls.classify(*sprite, self.gf.protos.get(obj.pid).flags_ext)
            if axis not in ("u", "v") or source != "fit":
                continue
            face, = self.faces_of(obj, art, sprite, faces, True, "wall", order)
            picture = self.panel_cut(face, frm)
            if picture.clean and proj.ROOF_PX <= picture.rows <= proj.ROOF_PX + boxes.MAX_BAND \
                    and (picture.image[..., 3] > 0).mean() >= boxes.PLAIN:
                pending.append((face, face.plane(), frm, decal))
        if not pending:
            return

        # Extend from existing ends, one panel at a time. An empty interval alone
        # (a doorway) and an isolated flat picture never create a wall.
        anchors = {(c.face.along_u, c.face.obj.tile): c for c in self.cuts
                   if c.face.kind == "wall" and c.thick >= boxes.MIN_SOLID and c.zc * proj.HPX >= proj.ROOF_PX - 4}
        occupied = [c.face for c in self.cuts if c.face.kind in ("door", "wall")]
        restored = {}
        while pending:
            deferred = []
            for face, plane, frm, decal in pending:
                adjacent = (anchors.get((face.along_u, t)) for t in walls.beside(face.obj.tile, face.along_u))
                near = [c for c in adjacent if c and abs(c.face.plane() - plane) <= walls.SAME_LINE]
                for other in sorted(near, key=lambda c: abs(c.face.plane() - plane)):
                    face.move_to(other.face.plane())
                    lo, hi = face.span()
                    a, b = other.face.span()
                    if min(abs(hi - a), abs(lo - b)) > boxes.JOIN:
                        continue
                    if any(d.along_u == face.along_u and abs(d.plane() - face.plane()) < walls.SAME_LINE
                           and min(hi, d.span()[1]) - max(lo, d.span()[0]) > boxes.JOIN for d in occupied):
                        continue
                    cut = self.panel_cut(face, frm)
                    if abs(cut.z0) > boxes.CRACK or cut.z1 < other.zc:
                        continue
                    cut.thick = other.thick
                    cut.cap = cut.top - other.zc * proj.HPX
                    anchors[face.along_u, face.obj.tile] = restored[face.obj.tile] = cut
                    occupied.append(face)
                    self.add_fly_panel(cut)
                    self.fly_decals.add(decal)
                    break
                else:
                    deferred.append((face, plane, frm, decal))
            if len(deferred) == len(pending):
                break
            pending = deferred

        # Grilles and the smaller fixtures on them share a repaired panel's
        # anchor and slope. Keep Classic's paint order in separate layers.
        for obj, frm, order, decal in self.decal_info:
            if obj.tile in restored and decal not in self.fly_decals \
                    and self.attach_panel(restored[obj.tile], obj, frm, order, walls.SKIN):
                self.fly_decals.add(decal)
        for board, (obj, frm, order) in enumerate(self.card_info):
            if obj.tile in restored and board not in self.hidden \
                    and self.attach_panel(restored[obj.tile], obj, frm, order, 2 * walls.SKIN):
                self.forced_boards.add(board)

    def attach_panel(self, wall, obj, frm, order, lift):
        if obj.obj_type != ids.OBJ_TYPE_SCENERY or frm.frame_count != 1 or not obj.flags & mapfile.OBJECT_NO_BLOCK \
                or self.gf.protos.get(obj.pid).subtype_name == "door":
            return False
        axis = "u" if wall.face.along_u else "v"
        art, sprite = self.art_of(obj, frm)
        if things.image_axis(*sprite) != axis:
            return False
        face, = self.faces_of(obj, art, sprite, [walls.floor_line(*sprite, axis)], True, "panel", order)
        face.move_to(wall.face.plane() + lift)
        cut = self.panel_cut(face, frm)
        if cut.z0 < -.3 or cut.z1 > wall.z1 + .15 or cut.width > abs((proj.SQ_U if face.along_u else proj.SQ_V)[0]):
            return False
        self.add_fly_panel(cut)
        return True

    def panel_cut(self, face, frm):
        rgba = frm.rgba(self.gf.palette.glow_tile, face.obj.rotation, 0)
        image, x0, x1, y = walls.unshear(rgba, face.left, face.top, face.slope, face.x_from, face.x_to)
        return boxes.Cut(face, -1, image, x0, x1, y)

    def add_fly_panel(self, cut):
        before = len(self.sprites)
        sprite = self.sprite(cut.image)
        if sprite == before:
            self.fly_sprites.add(sprite)
        obj = cut.face.obj
        self.fly_walls.append([sprite, *map(float, cut.a + cut.b), float(cut.z0), float(cut.z1),
                               -1, self.serial[id(obj)], float(cut.zc), float(cut.thick), -1])


def live_solids(builder, scene):
    """Solids whose object animates (a locker, a fridge opening) stay live
    cards in the engine: (their boards, their props rows, rests near them).

    A fly-only solid (row[15] 1) does not stay live: the game's camera keeps the
    live card and its animation either way, and first person gets the closed
    box the fit stood up (the open state shows in the game's own views only)."""
    objects = builder.map.objects[builder.elevation]
    boards = scene.get("boards") or []
    live = set()
    for board in scene.get("hidden") or []:
        frm = builder.load_art(objects[boards[board][5]])
        if frm is not None and frm.frame_count > 1:
            live.add(board)
    props = scene.get("props") or []
    skip_props = {index for index, row in enumerate(props)
                  if row[3] in live and not (len(row) > 15 and row[15] == 1)}
    # Rests near a live solid's centre stay dropped whoever bakes the solid: the
    # row the fly camera alone sees stands for it just as well (task 119).
    centres = [(row[5], row[6]) for row in props if row[3] in live]
    skip_rests = {index for index, row in enumerate(scene.get("rests") or [])
                  if any(abs(row[1] - cu) < 0.75 and abs(row[2] - cv) < 0.75 for cu, cv in centres)}
    return live, skip_props, skip_rests


def parse_args(argv=None):
    parser = argparse.ArgumentParser(description=__doc__)
    roots = parser.add_mutually_exclusive_group()
    roots.add_argument("--project-root", type=Path, default=Path(__file__).resolve().parents[2],
                       help="project root containing game/ (default: this repository)")
    roots.add_argument("--game-root", type=Path, help="game directory containing DAT files and data/")
    targets = parser.add_mutually_exclusive_group()
    targets.add_argument("--map", default=DEFAULT_MAP, help=f"one map, without .map (default: {DEFAULT_MAP})")
    targets.add_argument("--maps", help="every elevation of several maps: a comma-separated list of maps and "
                         "groups (all, " + ", ".join(MAP_GROUPS) + ", and rp: the Restoration Project's own maps)")
    parser.add_argument("--elevation", type=int, choices=(0, 1, 2), default=0,
                        help="the elevation of --map (default: 0)")
    parser.add_argument("--cache-root", type=Path,
                        help="where the scenes go instead of <game>/mod-cache/scene (a worktree's own cache, "
                             "read by the test game through F2CE_SCENE_CACHE, so a running game keeps its own)")
    parser.add_argument("--check", action="store_true",
                        help="report whether every elevation of every requested map has its complete, current "
                             "scene (the files its provenance hashed, from the same inputs) and exit: 0 all "
                             "present, 3 any missing, damaged, outdated or unreadable (the 091 launcher asks "
                             "before spending minutes on an export)")
    parser.add_argument("--force", action="store_true",
                        help="rebuild every requested scene even if it is current")
    args = parser.parse_args(argv)
    args.map_names = expand_maps(args.maps) if args.maps else [args.map.strip().lower()]
    for name in args.map_names:
        if not re.fullmatch(r"[a-z0-9_]+", name):
            parser.error(f"invalid map name: {name!r}")
    return args


def expand_maps(spec: str) -> list[str]:
    """Map names of a --maps value: each comma-separated item is a map, a group, or "all" (every group),
    in order, each map once."""
    names = []
    for item in (part.strip().lower() for part in spec.split(",")):
        if not item:
            continue
        if item == "all":
            group = [name for members in MAP_GROUPS.values() for name in members]
        elif item == "rp":
            group = RP_MAPS
        else:
            group = MAP_GROUPS.get(item, (item,))
        for name in group:
            if name not in names:
                names.append(name)
    return names


def scene_directory(game_root: Path, map_name: str, elevation: int, cache_root: Path = None) -> Path:
    """The cache directory of one map elevation, checked before anything is written."""
    scenes = cache_root if cache_root is not None else game_root / "mod-cache" / "scene"
    out_dir = scenes / map_name / str(elevation)
    if not out_dir.resolve().is_relative_to(scenes.resolve()):
        raise SystemExit("output path resolution escaped the fixed target")
    parents = (scenes, scenes / map_name, out_dir) if cache_root is not None else (game_root / "mod-cache", scenes,
                                                                                     scenes / map_name, out_dir)
    for parent in parents:
        if is_link_or_reparse_point(parent):
            raise SystemExit(f"refusing symlink or reparse point in output path: {parent}")
    try:
        validate_output_contents(out_dir)
    except ValueError as error:
        raise SystemExit(str(error)) from error
    return out_dir


def input_fingerprint(gf, game_root: Path, map_name: str, elevation: int):
    """What a scene depends on, hashed: (fingerprint hex, adapter_hashes, archives, source_priority).
    The resources are gf._reads, so it is meaningful once the scene was built or its reads replayed.
    The game data counts only through gf._reads (each file read or looked for: its winning source and
    hash, or its absence): whole archives, the source order and the config files stay out, so the game
    rewriting fallout2.cfg or a mod added that no scene reads rebuilds nothing (task 242)."""
    if getattr(gf, "_static_inputs", None) is None:  # scene-independent hashes, computed once per gf
        gf._static_inputs = static_inputs(gf, game_root)
    vendor_hashes, adapter_hashes, archives, source_priority = gf._static_inputs
    fingerprint_data = {
        "exporter_version": EXPORTER_VERSION,
        "donor_revision": DONOR_REVISION,
        "vendor_sha256": vendor_hashes,
        "adapter_sha256": adapter_hashes,
        "resources": gf._reads,
        "map": map_name,
        "elevation": elevation,
    }
    fingerprint = hashlib.sha256(json.dumps(fingerprint_data, sort_keys=True, separators=(",", ":")).encode()).hexdigest()
    return fingerprint, adapter_hashes, archives, source_priority


def static_inputs(gf, game_root: Path):
    vendor_files = sorted((HERE / "vendor").rglob("*.py"))
    vendor_hashes = {p.relative_to(HERE / "vendor").as_posix(): sha256_file(p) for p in vendor_files}
    adapter_hashes = {name: sha256_file(HERE / name) for name in
                      ("export.py", "floor_sidecar.py", "roof_fringe.py", "wall_sidecar.py", "projection_sidecar.py", "baked_sidecar.py",
                       "shadow_sidecar.py", "scene_check.py", "solids.py", "seating.py", "table_models.py", "floor_receiver.py", "floor_receivers.json")}
    archives = [{"name": name, "path": source.path.relative_to(game_root).as_posix()
                 if source.path.is_relative_to(game_root) else str(source.path),
                 "size": source.path.stat().st_size, "sha256": sha256_file(source.path)}
                for _, name, source in gf.sources if source.archive is not None]
    source_priority = [
        {"kind": kind, "name": name,
         "path": source.path.relative_to(game_root).as_posix()
         if source.path.is_relative_to(game_root) else str(source.path)}
        for kind, name, source in gf.sources
    ]
    return vendor_hashes, adapter_hashes, archives, source_priority


def reset_caches(gf):
    """Drop gf._cache (parsed lists, protos, the ArtDB and its decoded art) so every read hits gf.read and is recorded."""
    gf._cache = {}


def stale_reason(gf, game_root: Path, map_name: str, elevation: int, out_dir: Path) -> str | None:
    """None when out_dir holds a finished scene whose inputs (exporter code, every game file it read or
    looked for) still hash to the fingerprint its provenance recorded; otherwise why it must be built."""
    try:
        provenance = json.loads((out_dir / "provenance.json").read_text(encoding="utf-8"))
    except FileNotFoundError:
        return "no scene yet"
    except (OSError, ValueError) as error:
        return f"provenance unreadable ({error})"
    try:
        if provenance["map"] != map_name or provenance["elevation"] != elevation:
            return "the scene is another map's"
        # The files must be the ones export_scene hashed into the table: all of them, none changed.
        artifacts = provenance["artifacts_sha256"]
        if not isinstance(artifacts, dict):
            return "artifacts table is not an object"
        if any(name == "provenance.json" or not known_output_file(name) for name in artifacts):
            return "artifacts table contains unsupported names"
        extra = sorted(p.name for p in out_dir.iterdir() if p.name != "provenance.json" and p.name not in artifacts)
        if extra:
            return "files outside the artifacts table: " + ", ".join(extra)
        lacking = sorted(REQUIRED_OUTPUT_FILES - set(artifacts))
        if lacking:
            return "artifacts table lacks: " + ", ".join(lacking)
        missing = sorted(name for name in artifacts if not (out_dir / name).is_file())
        if missing:
            return "scene files missing: " + ", ".join(missing)
        for name, digest in sorted(artifacts.items()):
            try:
                if sha256_file(out_dir / name) != digest:
                    return f"{name} changed"
            except OSError as error:
                return f"{name} unreadable ({error})"
        try:
            referenced = scene_references(out_dir, provenance)
        except Exception as error:
            return f"scene malformed ({error})"
        missing = sorted(referenced - set(artifacts))
        if missing:
            return "scene files missing: " + ", ".join(missing)
        for name in sorted(name for name in artifacts if name.endswith(".png")):
            try:
                with Image.open(out_dir / name) as image:
                    if image.format != "PNG":
                        raise ValueError(f"a {image.format} image")
                    image.verify()  # every chunk and its CRC up to IEND; the pixels are not decoded
            except Exception as error:
                return f"{name} is not a valid PNG ({error})"
        recorded = provenance["resources_read"]
        reset_caches(gf)
        gf._reads = {}
        for key, record in recorded.items():
            try:
                gf.exists(key) if record.get("source") == "missing" else gf.read(key)
            except FileNotFoundError:
                pass  # now missing: _winner recorded it, the comparison below sees it
        if input_fingerprint(gf, game_root, map_name, elevation)[0] == provenance["inputs_sha256"]:
            return None
        changed = sorted(key for key in set(recorded) | set(gf._reads) if recorded.get(key) != gf._reads.get(key))
        if not changed:
            return "the exporter changed"
        more = f" and {len(changed) - 3} more" if len(changed) > 3 else ""
        return "game files changed: " + ", ".join(changed[:3]) + more
    except Exception as error:
        return f"provenance unreadable ({error})"


def scene_references(out_dir: Path, provenance: dict) -> set[str]:
    """The files the renderer opens for this scene, read from the scene itself, never from its provenance:
    the images scene.json names, the sprites page of every walls.bin batch, roof_fringe.png when floor.bin
    lists roof runs or patches. Raises on a scene.json that is malformed or another scene's."""
    scene = json.loads((out_dir / "scene.json").read_text(encoding="utf-8"))
    if not isinstance(scene, dict) or (scene.get("map"), scene.get("elevation")) != (provenance["map"],
                                                                                   provenance["elevation"]):
        raise ValueError("scene.json is not this scene's")
    names = {page["image"] for page in scene["pages"]}
    names |= {scene[key]["image"] for key in ("tiles", "light", "rock") if scene.get(key)}
    names |= wall_pages((out_dir / "walls.bin").read_bytes())
    floor = decode_floor_sidecar((out_dir / "floor.bin").read_bytes())
    if floor["fringe"] or floor["patches"]:
        names.add("roof_fringe.png")
    return names


def wall_pages(data: bytes) -> set[str]:
    """sprites<n>.png of every page a walls.bin batch draws from (walls.cc opens these names), read from the
    batch headers alone: decode_wall_sidecar checks every vertex, too slow over every cached scene."""
    magic, version, header_size, _, batch_count, _, _ = WALL_HEADER.unpack_from(data)
    if magic != WALL_MAGIC or version != WALL_SIDECAR_VERSION or header_size != WALL_HEADER.size:
        raise ValueError("walls.bin is not a wall sidecar of this version")
    pages, offset = set(), WALL_HEADER.size
    for _ in range(batch_count):
        page, _, _, count, _ = WALL_BATCH.unpack_from(data, offset)
        pages.add(f"sprites{page}.png")
        offset += WALL_BATCH.size + count * 3 * WALL_VERTEX.size
    return pages


def export_scene(gf, game_root: Path, map_name: str, elevation: int, out_dir: Path):
    """One map elevation into its cache directory (scene_directory)."""
    out_dir.mkdir(parents=True, exist_ok=True)
    # An interrupted export must not leave its old files marked as current.
    provenance_path = out_dir / "provenance.json"
    provenance_path.unlink(missing_ok=True)
    reset_caches(gf)
    gf._reads = {}  # provenance lists what this scene read
    builder = SceneBuilder(gf, map_name, elevation)
    builder.export(out_dir)
    scene_path = out_dir / "scene.json"
    scene = json.loads(scene_path.read_text(encoding="utf-8"))
    if scene.get("map") != map_name or scene.get("elevation") != elevation:
        raise RuntimeError("SceneBuilder returned an unexpected map/elevation")
    live_boards, skip_props, skip_rests = live_solids(builder, scene)
    roof_squares = {index: int(tile) for index, (cell, tile) in
                    enumerate(zip(builder.roof.ravel(), builder.roof_ids.ravel())) if cell}
    tile_names = {t: builder.water_names[builder.tile_index_of[t] - 1] for t in set(roof_squares.values())}

    def tile_art(tile):
        return gf.art.load(ids.make_fid(ids.OBJ_TYPE_TILE, tile)).rgba(gf.palette.glow_tile)

    tent_shapes = list(tent_roofs(roof_squares, tile_names, tile_art, builder.hidden_roof))
    tent_rows, tent_skins = set(), []
    if tent_shapes:
        fitted = set(builder.hidden_roof)
        origins = {frozenset(group): min(cells) for group, cells, *_ in tent_shapes}
        # build_forms appends three pictures per fitted tent in find order.
        forms = iter(scene["forms"][-3 * builder.shape_use["tent"]:])
        for squares, far, near, _ in tents.find(builder.cuts, builder.roof.reshape(100, 100) != 0, builder.is_hide):
            if not set(squares) <= fitted:
                continue
            _, outside, lining = next(forms), next(forms), next(forms)
            origin = origins.get(frozenset(squares))
            if origin is not None:
                tent_rows.update(builder.sheet_rows[id(cut.face)] for cut in far + near)
                tent_skins.append((origin % 100, origin // 100, outside, lining))
        if len(tent_skins) != len(tent_shapes):
            raise ValueError("tent roof and wall groups disagree")
    wall_back_pages = []
    wall_payload = encode_wall_sidecar(scene, skip_props, skip_rests, builder.map.objects[elevation],
                                       builder.atlas.pages, builder.tile_sheet[..., 3],
                                       wall_back_pages=wall_back_pages, water=builder.water,
                                       facade_art=builder.facade_art, art_name=gf.art.name, fly_walls=builder.fly_walls,
                                       tent_rows=tent_rows, tent_skins=tent_skins, seats=builder.seats,
                                       seat_props=builder.seat_props, tables_fit=builder.tables)
    for index, page in enumerate(wall_back_pages, start=len(builder.atlas.pages)):
        Image.fromarray(page, "RGBA").save(out_dir / f"sprites{index}.png", optimize=True)
    (out_dir / "walls.bin").write_bytes(wall_payload)
    wall_data = decode_wall_sidecar(wall_payload)
    locally_lit = builder.seats.keys() | builder.tables.meshes.keys()
    baked_payload = encode_baked_sidecar(baked_objects(scene, builder.map.objects[elevation], live_boards,
                                                     FIXED_CARD_FRMS, gf.art.name, local_light=locally_lit,
                                                     flight_parts=builder.tables.members))
    (out_dir / "baked.bin").write_bytes(baked_payload)
    baked_count = len(decode_baked_sidecar(baked_payload))
    projection_payload = encode_projection_sidecar(scene)
    (out_dir / "projection.bin").write_bytes(projection_payload)
    decode_projection_sidecar(projection_payload)
    shadow_payload = encode_shadow_sidecar(scene, builder.atlas.images, builder.map.objects[elevation])
    (out_dir / "shadows.bin").write_bytes(shadow_payload)
    shadow_count = len(decode_shadow_sidecar(shadow_payload))

    fingerprint, adapter_hashes, archives, source_priority = input_fingerprint(gf, game_root, map_name, elevation)
    # The roof's wall tops are unrolled into strips in an image of their own, to stand up as bands (roof_fringe.py).
    slabs = wall_slabs(scene)
    fringe, patches = write_fringe_art(
        out_dir / "roof_fringe.png", roof_squares,
        tile_art,
        lambda *run: wall_body(slabs, scene.get("walls") or [], *run),
        lambda run, wall, inset=0: belt_art(wall[5], scene.get("walls") or [], scene["sprites"], builder.atlas.pages,
                                            scene["proj"]["hpx"], run, inset),
        scene["proj"]["roofPx"] / scene["proj"]["hpx"],
        tent_shapes=tent_shapes,
        narrow_span=lambda wall: narrow_cap_span(wall, scene["walls"], scene["sprites"], builder.atlas.pages,
                                                   scene["proj"]["hpx"]),
        tile_names=tile_names)
    scene["_modCache"] = {
        "exporterVersion": EXPORTER_VERSION,
        "inputFingerprintSha256": fingerprint,
    }
    scene_path.write_text(json.dumps(scene, indent=2, ensure_ascii=False) + "\n", encoding="utf-8")
    (out_dir / "floor.bin").write_bytes(encode_floor_sidecar(scene, fringe, patches, builder.water,
                                                             builder.water_color,
                                                             [int(builder.water_names[i] in {f"edg500{n}.frm" for n in range(8)})
                                                              for i in range(len(builder.tile_cells))]))
    receiver_layout = json.loads((HERE / "floor_receivers.json").read_text(encoding="utf-8"))
    receiver = floor_receiver(receiver_layout, map_name, elevation, builder.map.objects[elevation], builder.floor_ids)
    write_floor_receiver(out_dir, receiver)
    artifact_hashes = {p.name: sha256_file(p) for p in sorted(out_dir.iterdir()) if p.name != "provenance.json"}
    provenance = {
        "exporter": "fallout2-sprite-lighting scene_export",
        "exporter_version": EXPORTER_VERSION,
        "donor_revision": DONOR_REVISION,
        "adapter_sha256": adapter_hashes,
        "map": map_name,
        "elevation": elevation,
        "resource_priority": source_priority,
        "configuration_sha256": gf.config_hashes,
        "fingerprint_sha256": fingerprint,
        "floor_sidecar": {"file": "floor.bin", "format_version": FLOOR_SIDECAR_VERSION,
                          "sha256": artifact_hashes["floor.bin"]},
        "wall_sidecar": {"file": "walls.bin", "format_version": WALL_SIDECAR_VERSION,
                         "sha256": artifact_hashes["walls.bin"],
                         "triangles": wall_data["triangles"],
                         "page_batches": [{"page": batch["page"], "size": batch["size"],
                                           "triangles": batch["triangles"]}
                                          for batch in wall_data["batches"]]},
        "baked_sidecar": {"file": "baked.bin", "format_version": BAKED_SIDECAR_VERSION,
                          "sha256": artifact_hashes["baked.bin"], "objects": baked_count},
        "projection_sidecar": {"file": "projection.bin", "format_version": PROJECTION_SIDECAR_VERSION,
                               "sha256": artifact_hashes["projection.bin"], "float64_values": 10},
        "shadow_sidecar": {"file": "shadows.bin", "format_version": SHADOW_SIDECAR_VERSION,
                           "sha256": artifact_hashes["shadows.bin"], "sprites": shadow_count},
        "archives": archives,
        "resources_read": gf._reads,
        "artifacts_sha256": artifact_hashes,
    }
    provenance["inputs_sha256"] = input_fingerprint(gf, game_root, map_name, elevation)[0]  # covers the final resources_read
    provenance_path.write_text(json.dumps(provenance, indent=2, sort_keys=True) + "\n", encoding="utf-8")
    print(json.dumps({"output": str(out_dir), "files": len(artifact_hashes) + 1,
                      "fingerprint_sha256": fingerprint, "resources_read": len(gf._reads)}, sort_keys=True), flush=True)


def main(argv=None):
    args = parse_args(argv)
    game_root = (args.game_root or args.project_root / "game").resolve()
    if not game_root.is_dir():
        raise SystemExit(f"game root not found: {game_root}")
    cache_root = args.cache_root.resolve() if args.cache_root else None
    if not args.maps:
        # One scene: its directory is checked before the game data is opened.
        targets = [(args.map_names[0], args.elevation, scene_directory(game_root, args.map_names[0], args.elevation,
                                                                            cache_root))]
    gf = ReadOnlyGameFiles(game_root)
    failed = []
    try:
        if args.maps:
            targets = []
            for name in args.map_names:
                try:
                    elevations = sorted(MapFile.load(name, gf).tiles)
                except (OSError, ValueError, SystemExit) as error:
                    failed.append(f"{name}: {error}")
                    print(f"FAILED {failed[-1]}", file=sys.stderr, flush=True)
                    continue
                for elevation in elevations:
                    try:
                        targets.append((name, elevation, scene_directory(game_root, name, elevation, cache_root)))
                    except (OSError, SystemExit) as error:
                        failed.append(f"{name} e{elevation}: {error}")
                        print(f"FAILED {failed[-1]}", file=sys.stderr, flush=True)
            # The launcher counts the scene lines against this one for its progress bar.
            if not args.check:
                print(json.dumps({"maps_total": len({name for name, _, _ in targets}), "scenes_total": len(targets)},
                                 sort_keys=True), flush=True)
        for name, elevation, out_dir in targets:
            if not args.maps and not args.check:
                export_scene(gf, game_root, name, elevation, out_dir)
                continue
            try:
                reason = "--force" if args.force and not args.check else stale_reason(gf, game_root, name, elevation, out_dir)
                if reason is None:
                    if not args.check:
                        print(json.dumps({"output": str(out_dir), "current": True}, sort_keys=True), flush=True)
                    continue
                if args.check:
                    failed.append(f"{name} e{elevation}")
                    print(f"not current: {name} e{elevation}: {reason}", flush=True)
                    continue
                print(f"rebuilding {name} e{elevation}: {reason}", flush=True)  # the launcher log shows it as is
                export_scene(gf, game_root, name, elevation, out_dir)
            except (Exception, SystemExit) as error:  # one bad map must not stop the others
                failed.append(f"{name} e{elevation}: {error}")
                print(f"FAILED {failed[-1]}", file=sys.stderr, flush=True)  # at once: the launcher counts it
    finally:
        gf.close()
    if args.check:
        if failed:
            return 3
        print("scenes present: " + ", ".join(args.map_names))
        return 0
    return 1 if failed else 0


if __name__ == "__main__":
    raise SystemExit(main())
