"""Focused source-priority regression for the read-only DAT adapter."""

import unittest
import base64
import gzip
import json
import shutil
import struct
import subprocess
import sys
from contextlib import redirect_stderr, redirect_stdout
from io import BytesIO, StringIO
from unittest import mock
from pathlib import Path
from tempfile import TemporaryDirectory
from types import SimpleNamespace

import numpy as np
from PIL import Image

from baked_sidecar import (ENTRY as BAKED_ENTRY, GL_MAP_OFFSET, HEADER as BAKED_HEADER, LIFT as BAKED_LIFT,
                           MAGIC as BAKED_MAGIC, LOCAL_LIGHT,
                           NOCAST as BAKED_NOCAST, SKIP as BAKED_SKIP, FLAT as BAKED_FLAT, FLY_FLAT as BAKED_FLY_FLAT,
                           FIXED_CARD as BAKED_FIXED_CARD, FLY_SKIP as BAKED_FLY_SKIP, PLANE as BAKED_PLANE,
                           FLY_PLANE as BAKED_FLY_PLANE,
                           baked_objects, decode_baked_sidecar, encode_baked_sidecar)
import export
import seating
import table_models
from export import MAP_GROUPS, RP_MAPS, MapFile, ReadOnlyGameFiles, choose_source, main, parse_args, patch_paths, scene_directory, stale_reason, validate_output_contents
from floor_sidecar import HEADER, MAGIC, VERSION, cell_content_rect, decode_floor_sidecar, encode_floor_sidecar
from roof_fringe import (tent_roofs, _upper_footprint, boundary_edges, components_of, donor_tiles, inner_edge, cut_to_walls, own_strip, donate, foot_cover, lay_donor, roof_sides, whole_sides, BELT_LAP, BELT_ROWS, EDGE_ROWS, STRIP_ROWS, belt_art, compose_band, is_fringe, outward, resolve_runs, runs_of,
                         split_tile, tidy_cell, unproject_cell, unroll, wall_under, write_fringe_art)
import roof_edge_check
from projection_sidecar import (HEADER as PROJECTION_HEADER, MAGIC as PROJECTION_MAGIC,
                                VERSION as PROJECTION_VERSION, decode_projection_sidecar,
                                encode_projection_sidecar, hero_anchor, standing_card)
from shadow_sidecar import (MAGIC as SHADOW_MAGIC, VERSION as SHADOW_VERSION,
                            decode_shadow_sidecar, encode_shadow_sidecar)
from solids import Projection, row_plane
import wall_sidecar as walls3d
from wall_sidecar import (BATCH, HEADER as WALL_HEADER, MAGIC as WALL_MAGIC, VERTEX,
                          VERSION as WALL_VERSION, decode_wall_sidecar, encode_wall_sidecar)
from vendor.fp import proj as donor_proj
from vendor.fp import light as donor_light
from vendor.fp.scene import renderable_map_objects
from f2lib.dat2 import write_dat2


class ArchiveFixture:
    def __init__(self, names):
        self.names = set(names)

    def has(self, key):
        return key in self.names


def write_scene_artifacts(out_dir, name, elevation, color=(10, 20, 30, 255)):
    """Every file an export writes, tiny and synthetic: scene.json naming its images, one wall batch on the
    back page sprites1.png, a floor with one roof run (so roof_fringe.png), the other sidecars as plain
    bytes (only hashed). Returns the artifacts table export_scene would record."""
    out_dir.mkdir(parents=True, exist_ok=True)
    scene = {"map": name, "elevation": elevation, "pages": [{"image": "sprites0.png"}],
             "tiles": {"image": "tiles.png"}, "light": {"image": "light.png"}, "rock": False}
    (out_dir / "scene.json").write_text(json.dumps(scene))
    for image in ("tiles.png", "light.png", "sprites0.png", "sprites1.png", "roof_fringe.png"):
        Image.new("RGBA", (4, 4), color).save(out_dir / image)
    vertex = VERTEX.pack(0, 0, 0, 0, 0, 0, 0, 0, -1.0)
    (out_dir / "walls.bin").write_bytes(WALL_HEADER.pack(WALL_MAGIC, WALL_VERSION, WALL_HEADER.size, 2, 1, 1, 0)
                                        + BATCH.pack(1, 4, 4, 1, 0) + vertex * 3)
    run = (1, 20, 10, 3, 1, 37, 144, 40, 20.125, 1.875, 10.0, 13.0)
    (out_dir / "floor.bin").write_bytes(encode_floor_sidecar(FloorSidecarTests.sample_scene(), [run]))
    for sidecar in ("baked.bin", "projection.bin", "shadows.bin"):
        (out_dir / sidecar).write_bytes(sidecar.encode())
    return {p.name: export.sha256_file(p) for p in sorted(out_dir.iterdir()) if p.name != "provenance.json"}


class SourcePriorityTests(unittest.TestCase):
    def test_conflicting_archive_member_uses_engine_priority(self):
        sources = [
            ("archive", "patch001", ArchiveFixture({"maps/kladwtwn.map"})),
            ("archive", "patch000", ArchiveFixture({"maps/kladwtwn.map"})),
            ("archive", "critter.dat", ArchiveFixture({"maps/kladwtwn.map"})),
            ("archive", "master.dat", ArchiveFixture({"maps/kladwtwn.map"})),
        ]
        winner = choose_source("maps/kladwtwn.map", sources)
        self.assertEqual((winner[0], winner[1]), ("archive", "patch001"))

    def test_later_listed_mod_wins_and_patch_chain_may_be_empty(self):
        with TemporaryDirectory() as temp:
            game = Path(temp)
            (game / "fallout2.cfg").write_text(
                "[system]\nmaster_dat=master.dat\ncritter_dat=critter.dat\n",
                encoding="cp1252",
            )
            (game / "mods").mkdir()
            (game / "mods" / "mods_order.txt").write_text(
                "rpu.dat\n; comment.dat\nmissing.dat\nrpu_russian.dat\n", encoding="cp1252"
            )
            write_dat2({"maps/kladwtwn.map": b"rpu", "maps/arcaves.map": b"rpu only"}, game / "mods" / "rpu.dat")
            write_dat2({"maps/kladwtwn.map": b"russian"}, game / "mods" / "rpu_russian.dat")
            write_dat2({"maps/kladwtwn.map": b"critter"}, game / "critter.dat")
            write_dat2({"maps/kladwtwn.map": b"master"}, game / "master.dat")

            files = ReadOnlyGameFiles(game)
            try:
                self.assertEqual(files.read("maps/kladwtwn.map"), b"russian")
                self.assertEqual(files.read("maps/arcaves.map"), b"rpu only")
                self.assertEqual(
                    [name for _, name, _ in files.sources],
                    ["mods/rpu_russian.dat", "mods/rpu.dat", "critter_dat", "master_dat", "cwd_fallback"],
                )
            finally:
                files.close()

    def test_a_loose_file_the_game_wrote_gzipped_reads_as_plain(self):
        with TemporaryDirectory() as temp:
            game = Path(temp)
            (game / "fallout2.cfg").write_text(
                "[system]\nmaster_dat=master.dat\nmaster_patches=data\ncritter_dat=critter.dat\n",
                encoding="cp1252",
            )
            write_dat2({"maps/kladwtwn.map": b"master"}, game / "master.dat")
            write_dat2({"maps/kladwtwn.map": b"critter"}, game / "critter.dat")
            (game / "data" / "proto" / "critters").mkdir(parents=True)
            (game / "data" / "proto" / "critters" / "00000097.pro").write_bytes(gzip.compress(b"proto"))

            files = ReadOnlyGameFiles(game)
            try:
                self.assertEqual(files.read("proto/critters/00000097.pro"), b"proto")
            finally:
                files.close()

    def test_configured_master_patches_directory_beats_conflicting_dat(self):
        with TemporaryDirectory() as temp:
            game = Path(temp)
            (game / "data" / "maps").mkdir(parents=True)
            (game / "data" / "maps" / "kladwtwn.map").write_bytes(b"configured loose winner")
            (game / "maps").mkdir()
            (game / "maps" / "kladwtwn.map").write_bytes(b"cwd fallback must lose")
            (game / "fallout2.cfg").write_text(
                "[system]\nmaster_dat=master.dat\ncritter_dat=critter.dat\n"
                "master_patches=data\ncritter_patches=data\nf2_res_dat=f2_res.dat\n",
                encoding="cp1252",
            )
            (game / "mods").mkdir()
            (game / "mods" / "mods_order.txt").write_text("", encoding="cp1252")
            write_dat2({"maps/kladwtwn.map": b"patch"}, game / "patch000.dat")
            write_dat2({"maps/kladwtwn.map": b"critter"}, game / "critter.dat")
            write_dat2({"maps/kladwtwn.map": b"master"}, game / "master.dat")

            files = ReadOnlyGameFiles(game)
            try:
                self.assertEqual(files.read("maps/kladwtwn.map"), b"configured loose winner")
                self.assertEqual(files._reads["maps/kladwtwn.map"]["source"], "directory:master_patches")
                self.assertEqual(files.listdir("maps"), ["kladwtwn.map"])
                self.assertEqual(
                    [name for _, name, _ in files.sources],
                    ["master_patches", "critter_patches", "patch000.dat",
                     "critter_dat", "master_dat", "cwd_fallback"],
                )
            finally:
                files.close()

    def test_critter_patches_precede_patch_and_base_archives(self):
        sources = [
            ("directory", "critter_patches", ArchiveFixture({"art/critters/test.frm"})),
            ("archive", "patch000", ArchiveFixture({"art/critters/test.frm"})),
            ("archive", "critter.dat", ArchiveFixture({"art/critters/test.frm"})),
            ("archive", "master.dat", ArchiveFixture({"art/critters/test.frm"})),
        ]
        winner = choose_source("art/critters/test.frm", sources)
        self.assertEqual((winner[0], winner[1]), ("directory", "critter_patches"))

    def test_patch_discovery_stops_at_first_gap(self):
        with TemporaryDirectory() as temp:
            root = Path(temp)
            for name in ("patch000.dat", "patch002.dat"):
                (root / name).touch()
            self.assertEqual([p.name for p in patch_paths(root, "patch%03d.dat")], ["patch000.dat"])

    def test_patch_discovery_keeps_contiguous_chain_only(self):
        with TemporaryDirectory() as temp:
            root = Path(temp)
            for name in ("patch000.dat", "patch001.dat", "patch003.dat"):
                (root / name).touch()
            self.assertEqual([p.name for p in patch_paths(root, "patch%03d.dat")], ["patch000.dat", "patch001.dat"])


class TargetTests(unittest.TestCase):
    def test_one_map_and_elevation(self):
        args = parse_args(["--map", "KLATRAP", "--elevation", "1"])
        self.assertEqual((args.map_names, args.elevation, args.maps), (["klatrap"], 1, None))

    def test_default_is_kladwtwn_elevation_0(self):
        args = parse_args([])
        self.assertEqual((args.map_names, args.elevation), (["kladwtwn"], 0))

    def test_group_and_list(self):
        self.assertEqual(len(parse_args(["--maps", "klamath"]).map_names), 7)
        self.assertEqual(parse_args(["--maps", "kladwtwn, klatrap"]).map_names, ["kladwtwn", "klatrap"])

    def test_groups_in_a_list_and_all(self):
        # Groups mix with maps in one list, and a map two groups share (vault15) comes once.
        names = parse_args(["--maps", "klamath,vault15,ncr,artemple"]).map_names
        self.assertEqual(names[:7], list(MAP_GROUPS["klamath"]))
        self.assertEqual(names.count("vault15"), 1)
        self.assertIn("ncrent", names)
        self.assertEqual(names[-1], "artemple")
        every = parse_args(["--maps", "all"]).map_names
        self.assertEqual(len(every), len(set(every)))
        self.assertEqual(set(every), {name for group in MAP_GROUPS.values() for name in group})
        self.assertGreaterEqual(len(every), 152)
        # RP's own maps come only with "rp", so a vanilla "all" export never asks for them.
        self.assertFalse(set(RP_MAPS) & set(every))
        both = parse_args(["--maps", "all,rp"]).map_names
        self.assertEqual(both, every + list(RP_MAPS))

    def test_rejects_unsafe_map_names(self):
        with self.assertRaises(SystemExit):
            parse_args(["--map", "../kladwtwn"])
        with self.assertRaises(SystemExit):
            parse_args(["--maps", "kladwtwn,a/b"])

    def test_maps_run_announces_its_scene_total_first(self):
        # The launcher's progress bar counts the scene lines against this line.
        class Fake:
            tiles = {0: None, 1: None}
        def load(name, _files):
            if name == "bad":
                raise ValueError("no such map")
            return Fake()
        def stale(_gf, _root, name, _elevation, _out):
            return None if name == "b" else "no scene yet"
        out, err = StringIO(), StringIO()
        with TemporaryDirectory() as tmp, mock.patch.object(export, "ReadOnlyGameFiles"),                 mock.patch.object(export.MapFile, "load", side_effect=load),                 mock.patch.object(export, "stale_reason", side_effect=stale),                 mock.patch.object(export, "export_scene"),                 redirect_stdout(out), redirect_stderr(err):
            code = main(["--game-root", tmp, "--maps", "a,bad,b"])
        lines = [json.loads(line) for line in out.getvalue().splitlines() if line.startswith("{")]
        self.assertEqual(lines[0], {"maps_total": 2, "scenes_total": 4})
        self.assertIn("rebuilding a e0: no scene yet", out.getvalue())
        self.assertEqual([line.get("current") for line in lines[1:]], [True, True])  # map b is up to date
        self.assertIn("FAILED bad: no such map", err.getvalue())
        self.assertEqual(code, 1)

    def test_force_flag(self):
        self.assertFalse(parse_args(["--maps", "all"]).force)
        self.assertTrue(parse_args(["--maps", "all", "--force"]).force)

    def test_stale_reason_needs_provenance_and_artifacts(self):
        class FakeGf:
            _reads = {}

            def read(self, key):
                return b""

        def scene_current(*args):
            return stale_reason(*args) is None

        original_fp = export.input_fingerprint
        with TemporaryDirectory() as tmp:
            out = Path(tmp)
            self.assertEqual(stale_reason(FakeGf(), out, "m", 0, out), "no scene yet")
            artifacts = write_scene_artifacts(out, "m", 0)
            scene_bytes = (out / "scene.json").read_bytes()
            (out / "scene.json").unlink()
            provenance = {"map": "m", "elevation": 0, "artifacts_sha256": artifacts,
                          "resources_read": {}, "fingerprint_sha256": "abc"}
            without_field = dict(provenance)
            provenance["inputs_sha256"] = "abc"
            (out / "provenance.json").write_text(json.dumps(provenance))
            self.assertFalse(scene_current(FakeGf(), out, "m", 0, out))  # scene.json is missing
            (out / "scene.json").write_bytes(scene_bytes)
            (out / "provenance.json").write_text(json.dumps(without_field))
            export.input_fingerprint = lambda *args: ("abc", None, None, None)
            try:
                self.assertFalse(scene_current(FakeGf(), out, "m", 0, out))  # no inputs_sha256 field
            finally:
                export.input_fingerprint = original_fp
            (out / "provenance.json").write_text(json.dumps(provenance))
            original = export.input_fingerprint
            try:
                export.input_fingerprint = lambda *args: ("abc", None, None, None)
                self.assertTrue(scene_current(FakeGf(), out, "m", 0, out))
                self.assertFalse(scene_current(FakeGf(), out, "m", 1, out))  # another elevation
                export.input_fingerprint = lambda *args: ("changed", None, None, None)
                self.assertEqual(stale_reason(FakeGf(), out, "m", 0, out), "the exporter changed")
            finally:
                export.input_fingerprint = original

    def test_a_repeat_export_rebuilds_only_the_maps_whose_inputs_changed(self):
        # Task 242: the real fingerprint and replay over a real game root; export_scene stands in by
        # reading its map (b also probes an optional file) and writing the provenance fields it would.
        built = []

        def fake_export(gf, game_root, name, elevation, out_dir):
            out_dir.mkdir(parents=True, exist_ok=True)
            export.reset_caches(gf)
            gf._reads = {}
            gf.read(f"maps/{name}.map")
            if name == "b":
                gf.exists("art/tiles/extra.frm")
            provenance = {"map": name, "elevation": elevation,
                          "artifacts_sha256": write_scene_artifacts(out_dir, name, elevation),
                          "resources_read": gf._reads,
                          "inputs_sha256": export.input_fingerprint(gf, game_root, name, elevation)[0]}
            (out_dir / "provenance.json").write_text(json.dumps(provenance))
            built.append(name)

        class OneElevation:
            tiles = {0: None}

        with TemporaryDirectory() as tmp:
            game, cache = Path(tmp) / "game", Path(tmp) / "cache"
            game.mkdir()
            (game / "fallout2.cfg").write_text("[system]\nmaster_dat=master.dat\ncritter_dat=critter.dat\n")
            write_dat2({"maps/a.map": b"a", "maps/b.map": b"b"}, game / "master.dat")
            write_dat2({}, game / "critter.dat")

            def run():
                built.clear()
                out = StringIO()
                with mock.patch.object(export.MapFile, "load", return_value=OneElevation()), \
                        mock.patch.object(export, "export_scene", side_effect=fake_export), redirect_stdout(out):
                    self.assertEqual(main(["--game-root", str(game), "--maps", "a,b", "--cache-root", str(cache)]), 0)
                return out.getvalue()

            self.assertIn("rebuilding a e0: no scene yet", run())
            self.assertEqual(built, ["a", "b"])
            run()
            self.assertEqual(built, [])                                # nothing changed: nothing rebuilt
            # The game rewrites its config on exit and the launcher adds a mod no scene reads.
            (game / "fallout2.cfg").write_text("[system]\nmaster_dat=master.dat\ncritter_dat=critter.dat\n"
                                               "[preferences]\nbrightness=1.2\n")
            (game / "mods").mkdir()
            (game / "mods" / "mods_order.txt").write_text("rpu_russian.dat\n")
            write_dat2({"text/russian/game/misc.msg": b"ru"}, game / "mods" / "rpu_russian.dat")
            run()
            self.assertEqual(built, [])
            write_dat2({"maps/a.map": b"a, patched"}, game / "patch000.dat")  # one map's input changes
            self.assertIn("rebuilding a e0: game files changed: maps/a.map", run())
            self.assertEqual(built, ["a"])
            write_dat2({"art/tiles/extra.frm": b"new"}, game / "patch001.dat")  # the file b looked for turns up
            self.assertIn("rebuilding b e0: game files changed: art/tiles/extra.frm", run())
            self.assertEqual(built, ["b"])

    def test_each_elevation_has_its_directory(self):
        with TemporaryDirectory() as tmp:
            game = Path(tmp)
            self.assertEqual(scene_directory(game, "klatrap", 2), game / "mod-cache" / "scene" / "klatrap" / "2")


class CacheCheckTests(unittest.TestCase):
    """Task 293: --check passes only a complete, current, undamaged cache of every real elevation.
    Synthetic game: map "two" has elevations 0 and 1, map "upper" 1 and 2 and no 0 (the map loader
    reads them from the map header). The cache is made by main with a stand-in export_scene that
    writes what the check reads: scene.json, a PNG, a binary sidecar and the provenance."""

    def setUp(self):
        tmp = TemporaryDirectory()
        self.addCleanup(tmp.cleanup)
        self.game, self.cache = Path(tmp.name) / "game", Path(tmp.name) / "cache"
        self.game.mkdir()
        (self.game / "fallout2.cfg").write_text("[system]\nmaster_dat=master.dat\ncritter_dat=critter.dat\n")
        self.write_maps()
        write_dat2({}, self.game / "critter.dat")
        with mock.patch.object(export, "export_scene", side_effect=self.fake_export), redirect_stdout(StringIO()):
            self.assertEqual(main(["--game-root", str(self.game), "--maps", "two,upper",
                                   "--cache-root", str(self.cache)]), 0)

    def write_maps(self, darkness=1):
        maps = {}
        for name, elevations in (("two", (0, 1)), ("upper", (1, 2))):
            game_map = MapFile.new(name, None)
            del game_map.tiles[0]
            for elevation in elevations:
                game_map.add_elevation(elevation)
            game_map.darkness = darkness if name == "two" else 1
            maps[f"maps/{name}.map"] = game_map.to_bytes()
        write_dat2(maps, self.game / "master.dat")

    @staticmethod
    def fake_export(gf, game_root, name, elevation, out_dir):
        out_dir.mkdir(parents=True, exist_ok=True)
        export.reset_caches(gf)
        gf._reads = {}
        gf.read(f"maps/{name}.map")
        artifacts = write_scene_artifacts(out_dir, name, elevation)
        provenance = {"map": name, "elevation": elevation, "artifacts_sha256": artifacts,
                      "wall_sidecar": {"file": "walls.bin", "sha256": artifacts["walls.bin"]},
                      "resources_read": gf._reads,
                      "inputs_sha256": export.input_fingerprint(gf, game_root, name, elevation)[0]}
        (out_dir / "provenance.json").write_text(json.dumps(provenance))

    def check(self):
        out = StringIO()
        with redirect_stdout(out), redirect_stderr(out):
            try:
                code = main(["--game-root", str(self.game), "--maps", "two,upper",
                             "--cache-root", str(self.cache), "--check"])
            except SystemExit as error:
                code = error.code
        return code, out.getvalue()

    def assert_rejected(self, scene, reason):
        code, out = self.check()
        self.assertEqual(code, 3, out)
        self.assertIn(f"not current: {scene}: {reason}", out)

    def edit_provenance(self, scene, change):
        path = self.cache / scene / "provenance.json"
        provenance = json.loads(path.read_text())
        change(provenance)
        path.write_text(json.dumps(provenance))

    def test_a_complete_unchanged_cache_passes_and_needs_no_elevation_0(self):
        self.assertEqual(sorted(p.relative_to(self.cache).as_posix() for p in self.cache.glob("*/*")),
                         ["two/0", "two/1", "upper/1", "upper/2"])
        code, out = self.check()
        self.assertEqual(code, 0, out)
        self.assertIn("scenes present: two, upper", out)

    def test_a_missing_elevation(self):
        shutil.rmtree(self.cache / "upper" / "2")
        self.assert_rejected("upper e2", "no scene yet")

    def test_broken_scene_json(self):
        (self.cache / "two" / "1" / "scene.json").write_text("{")
        self.assert_rejected("two e1", "scene.json changed")

    def test_broken_provenance_json(self):
        (self.cache / "two" / "0" / "provenance.json").write_text('{"map": ')
        self.assert_rejected("two e0", "provenance unreadable (")

    def test_a_missing_png(self):
        (self.cache / "upper" / "1" / "tiles.png").unlink()
        self.assert_rejected("upper e1", "scene files missing: tiles.png")

    def test_a_truncated_png(self):
        path = self.cache / "two" / "0" / "tiles.png"
        path.write_bytes(path.read_bytes()[:20])
        self.assert_rejected("two e0", "tiles.png changed")

    def test_an_unreadable_file_is_not_current(self):
        real = export.sha256_file

        def unreadable(path):
            if path.name == "tiles.png":
                raise PermissionError("locked")
            return real(path)
        with mock.patch.object(export, "sha256_file", side_effect=unreadable):
            self.assert_rejected("two e0", "tiles.png unreadable (locked)")

    def test_a_changed_binary_sidecar(self):
        path = self.cache / "upper" / "2" / "walls.bin"
        data = bytearray(path.read_bytes())
        data[-1] ^= 1
        path.write_bytes(bytes(data))
        self.assert_rejected("upper e2", "walls.bin changed")

    def test_unsupported_manifest_path_is_rejected_before_access(self):
        self.edit_provenance("two/0", lambda p: p["artifacts_sha256"].update({"../unrelated": "0" * 64}))
        self.assert_rejected("two e0", "artifacts table contains unsupported names")

    def test_a_bad_elevation_does_not_hide_a_second_bad_elevation(self):
        (self.cache / "two" / "0" / "unrelated.txt").write_text("keep")
        (self.cache / "upper" / "2" / "light.png").unlink()
        code, out = self.check()
        self.assertEqual(code, 3, out)
        self.assertIn("FAILED two e0: unexpected export directory entry", out)
        self.assertIn("not current: upper e2: scene files missing: light.png", out)

    def test_an_empty_artifacts_table(self):
        self.edit_provenance("two/1", lambda p: p.update(artifacts_sha256={}))
        self.assert_rejected("two e1", "files outside the artifacts table: baked.bin, floor.bin, light.png, projection.bin, "
                             "roof_fringe.png, scene.json, shadows.bin, sprites0.png, sprites1.png, tiles.png, walls.bin")

    def test_an_incomplete_artifacts_table(self):
        self.edit_provenance("two/1", lambda p: p["artifacts_sha256"].pop("tiles.png"))
        self.assert_rejected("two e1", "files outside the artifacts table: tiles.png")

    def test_a_table_without_its_scene_or_sidecar_with_the_files_gone(self):
        (self.cache / "two" / "0" / "walls.bin").unlink()
        self.edit_provenance("two/0", lambda p: p["artifacts_sha256"].pop("walls.bin"))
        self.assert_rejected("two e0", "artifacts table lacks: walls.bin")
        (self.cache / "upper" / "1" / "scene.json").unlink()
        self.edit_provenance("upper/1", lambda p: p["artifacts_sha256"].pop("scene.json"))
        code, out = self.check()
        self.assertIn("not current: upper e1: artifacts table lacks: scene.json", out)

    def forget(self, scene, name, declaration=None):
        """The file gone together with its artifacts entry (and its sidecar declaration): the provenance
        alone no longer says it was there (Sol's review of #523)."""
        (self.cache / scene / name).unlink()

        def change(provenance):
            provenance["artifacts_sha256"].pop(name)
            provenance.pop(declaration, None)
        self.edit_provenance(scene, change)

    def test_a_file_every_export_writes_cannot_be_forgotten(self):
        self.forget("two/0", "tiles.png")
        self.forget("two/1", "walls.bin", "wall_sidecar")
        self.forget("upper/1", "light.png")
        self.forget("upper/2", "shadows.bin")
        code, out = self.check()
        self.assertEqual(code, 3, out)
        for line in ("two e0: artifacts table lacks: tiles.png", "two e1: artifacts table lacks: walls.bin",
                     "upper e1: artifacts table lacks: light.png", "upper e2: artifacts table lacks: shadows.bin"):
            self.assertIn("not current: " + line, out)

    def test_a_file_the_scene_names_cannot_be_forgotten(self):
        self.forget("two/0", "sprites0.png")      # a page scene.json lists
        self.forget("two/1", "sprites1.png")      # the back page a walls.bin batch draws from
        self.forget("upper/1", "roof_fringe.png")  # floor.bin lists a roof run
        code, out = self.check()
        self.assertEqual(code, 3, out)
        for line in ("two e0: scene files missing: sprites0.png", "two e1: scene files missing: sprites1.png",
                     "upper e1: scene files missing: roof_fringe.png"):
            self.assertIn("not current: " + line, out)

    def rewrite(self, scene, name, data):
        """A changed file with its recorded hash changed to match: only a format check can tell."""
        (self.cache / scene / name).write_bytes(data)
        self.edit_provenance(scene, lambda p: p["artifacts_sha256"].update(
            {name: export.sha256_file(self.cache / scene / name)}))

    def test_malformed_files_with_matching_hashes(self):
        self.rewrite("two/0", "scene.json", b"{")
        self.rewrite("two/1", "scene.json", json.dumps({"map": "upper", "elevation": 1, "pages": []}).encode())
        self.rewrite("upper/1", "tiles.png", b"not a png")
        good = (self.cache / "upper" / "2" / "light.png").read_bytes()
        self.rewrite("upper/2", "light.png", good[:-12])  # IEND cut off
        code, out = self.check()
        self.assertEqual(code, 3, out)
        self.assertIn("not current: two e0: scene malformed (", out)
        self.assertIn("not current: two e1: scene malformed (scene.json is not this scene's)", out)
        self.assertIn("not current: upper e1: tiles.png is not a valid PNG (", out)
        self.assertIn("not current: upper e2: light.png is not a valid PNG (", out)

    def test_another_image_format_under_a_png_name(self):
        gif = BytesIO()
        Image.new("RGB", (4, 4)).save(gif, "GIF")
        self.rewrite("two/0", "sprites1.png", gif.getvalue())
        self.assert_rejected("two e0", "sprites1.png is not a valid PNG (a GIF image)")

    def test_a_malformed_wall_or_floor_sidecar_with_a_matching_hash(self):
        self.rewrite("two/0", "walls.bin", b"F2WL")
        self.rewrite("two/1", "floor.bin", b"F2FL")
        code, out = self.check()
        self.assertIn("not current: two e0: scene malformed (", out)
        self.assertIn("not current: two e1: scene malformed (truncated floor sidecar)", out)

    def test_outdated_inputs(self):
        self.write_maps(darkness=2)
        self.assert_rejected("two e0", "game files changed: maps/two.map")
        code, out = self.check()
        self.assertIn("not current: two e1: game files changed: maps/two.map", out)
        self.assertNotIn("upper", out.replace("scenes", ""))

    def test_the_cli_exit_codes(self):
        # The launcher runs the exporter as a program and exports on any non-zero exit.
        command = [sys.executable, str(Path(export.__file__)), "--game-root", str(self.game),
                   "--maps", "two,upper", "--cache-root", str(self.cache), "--check"]
        run = subprocess.run(command, capture_output=True, text=True, timeout=120)
        self.assertEqual((run.returncode, run.stdout.strip()), (0, "scenes present: two, upper"), run.stderr)
        (self.cache / "upper" / "2" / "tiles.png").write_bytes(b"\x89PNG")
        run = subprocess.run(command, capture_output=True, text=True, timeout=120)
        self.assertEqual(run.returncode, 3, run.stderr)
        self.assertIn("not current: upper e2: tiles.png changed", run.stdout)


class OutputSafetyTests(unittest.TestCase):
    def test_interrupted_export_invalidates_previous_provenance(self):
        with TemporaryDirectory() as temp:
            out = Path(temp)
            (out / "provenance.json").write_text("old export", encoding="utf-8")
            game = SimpleNamespace()
            with (mock.patch.object(export, "reset_caches"),
                  mock.patch.object(export, "SceneBuilder", side_effect=OSError("interrupted"))):
                with self.assertRaisesRegex(OSError, "interrupted"):
                    export.export_scene(game, out, "kladwtwn", 0, out)
            self.assertFalse((out / "provenance.json").exists())

    def test_accepts_only_known_export_artifact_names(self):
        with TemporaryDirectory() as temp:
            out = Path(temp)
            for name in ("scene.json", "provenance.json", "floor.bin", "walls.bin", "projection.bin",
                         "baked.bin", "tiles.png", "light.png", "rock.png", "roof_fringe.png", "sprites10.png"):
                (out / name).touch()
            validate_output_contents(out)

    def test_rejects_unknown_png_without_removing_it(self):
        with TemporaryDirectory() as temp:
            out = Path(temp)
            user_file = out / "keep-me.png"
            user_file.write_bytes(b"user data")
            with self.assertRaisesRegex(ValueError, "keep-me.png"):
                validate_output_contents(out)
            self.assertEqual(user_file.read_bytes(), b"user data")

    def test_main_aborts_before_export_and_preserves_unknown_png(self):
        with TemporaryDirectory() as temp:
            game = Path(temp) / "game"
            out = game / "mod-cache" / "scene" / "kladwtwn" / "0"
            out.mkdir(parents=True)
            user_file = out / "keep-me.png"
            user_file.write_bytes(b"user data")
            with self.assertRaisesRegex(SystemExit, "keep-me.png"):
                main(["--game-root", str(game)])
            self.assertEqual(user_file.read_bytes(), b"user data")

    def test_rejects_unknown_non_png_file(self):
        with TemporaryDirectory() as temp:
            out = Path(temp)
            (out / "notes.txt").touch()
            with self.assertRaisesRegex(ValueError, "notes.txt"):
                validate_output_contents(out)

    def test_rejects_directories(self):
        with TemporaryDirectory() as temp:
            out = Path(temp)
            (out / "sprites0.png").mkdir()
            with self.assertRaisesRegex(ValueError, "sprites0.png"):
                validate_output_contents(out)

    def test_rejects_symlinks(self):
        with TemporaryDirectory() as temp:
            # The target lies outside the export directory, so the link is
            # the only entry there, whatever order the directory lists in.
            out = Path(temp) / "out"
            out.mkdir()
            target = Path(temp) / "target.txt"
            target.write_text("safe", encoding="utf-8")
            link = out / "scene.json"
            try:
                link.symlink_to(target)
            except (OSError, NotImplementedError):
                self.skipTest("symlink creation is unavailable")
            with self.assertRaisesRegex(ValueError, "scene.json"):
                validate_output_contents(out)


class FloorSidecarTests(unittest.TestCase):
    @staticmethod
    def sample_scene():
        floor = bytearray(100 * 100 * 2)
        struct.pack_into("<H", floor, 0, 1)
        struct.pack_into("<H", floor, 2, 2)
        roof = bytearray(100 * 100 * 2)
        struct.pack_into("<H", roof, 4, 2)
        return {
            "format": 6,
            "map": "kladwtwn",
            "elevation": 0,
            "floor": base64.b64encode(floor).decode("ascii"),
            "roof": base64.b64encode(roof).decode("ascii"),
            "tiles": {"size": [512, 512], "cells": [[0, 0], [89, 0]]},
        }

    def test_versioned_binary_round_trip(self):
        payload = encode_floor_sidecar(self.sample_scene())
        decoded = decode_floor_sidecar(payload)
        self.assertEqual(payload[:4], MAGIC)
        self.assertEqual(decoded["version"], 6)  # no water flags given: stays version 6
        self.assertEqual(decoded["grid_size"], (100, 100))
        self.assertEqual(decoded["image_size"], (512, 512))
        self.assertEqual(decoded["cells"], [(0, 0), (89, 0)])
        self.assertEqual(decoded["floor"][:2], (1, 2))
        self.assertEqual(decoded["roof"][:3], (0, 0, 2))
        self.assertEqual(decoded["fringe"], [])
        self.assertEqual(decoded["patches"], [])
        self.assertEqual(len(payload), HEADER.size + 2 * 10000 * 2 + 2 * 4 + 2 + 2)

    def test_roof_fringe_list_round_trips_and_is_validated(self):
        run = (1, 20, 10, 3, 1, 37, 144, 40, 20.125, 1.875, 10.0, 13.0)
        payload = encode_floor_sidecar(self.sample_scene(), [run])
        self.assertEqual(decode_floor_sidecar(payload)["fringe"], [run])
        with self.assertRaisesRegex(ValueError, "roof fringe"):
            encode_floor_sidecar(self.sample_scene(), [(1, 20, 99, 3, 1, 37, 144, 40, 20.125, 1.875, 99.0, 102.0)])
        with self.assertRaisesRegex(ValueError, "truncated"):
            decode_floor_sidecar(payload[:-1])

    def test_roof_patch_list_round_trips_and_is_validated(self):
        patches = [(2, 1, 40)]
        payload = encode_floor_sidecar(self.sample_scene(), (), patches)
        self.assertEqual(decode_floor_sidecar(payload)["patches"], patches)
        with self.assertRaisesRegex(ValueError, "patch"):
            encode_floor_sidecar(self.sample_scene(), (), [(0, 1, 40)])
        with self.assertRaisesRegex(ValueError, "truncated"):
            decode_floor_sidecar(payload[:-1])

    def test_raised_roofs_use_the_patch_profile_without_growing_the_record(self):
        flat = encode_floor_sidecar(self.sample_scene(), patches=[(2, 1, 40)])
        for profile in range(1, 18):
            patches = [(2, 1, 40, profile)]
            raised = encode_floor_sidecar(self.sample_scene(), patches=patches)
            self.assertEqual(flat[:-2], raised[:-2])
            self.assertEqual(decode_floor_sidecar(raised)["patches"], patches)
        with self.assertRaisesRegex(ValueError, "profile"):
            decode_floor_sidecar(flat[:-2] + b"\x12\x00")

    def test_water_flags_round_trip_and_stay_version_6_without_them(self):
        scene = self.sample_scene()
        plain = encode_floor_sidecar(scene)
        self.assertEqual(decode_floor_sidecar(plain)["version"], 6)
        self.assertIsNone(decode_floor_sidecar(plain)["water"])
        water = bytearray(100 * 100)
        water[0] = 1
        water[1] = 2
        water[9999] = 1
        payload = encode_floor_sidecar(scene, water=water, water_color=[0.04, 0.047, 0.045])
        decoded = decode_floor_sidecar(payload)
        self.assertEqual(decoded["version"], 7)
        self.assertEqual(decoded["water"][0], 1)
        self.assertEqual(decoded["water"][1], 2)
        self.assertEqual(decoded["water"][2], 0)
        self.assertEqual(decoded["water"][9999], 1)
        for got, want in zip(decoded["waterColor"], (10, 12, 11)):
            self.assertEqual(got, want / 255)
        self.assertEqual(len(payload), len(plain) + 3 + 100 * 100)
        with self.assertRaisesRegex(ValueError, "water flags"):
            encode_floor_sidecar(scene, water=bytearray(99 * 99), water_color=[0.1, 0.1, 0.1])
        with self.assertRaisesRegex(ValueError, "water flags"):
            encode_floor_sidecar(scene, water=b"\x03" + bytearray(100 * 100 - 1), water_color=[0.1, 0.1, 0.1])
        with self.assertRaisesRegex(ValueError, "water colour"):
            encode_floor_sidecar(scene, water=water, water_color=[0.1, 0.1])
        with self.assertRaisesRegex(ValueError, "truncated"):
            decode_floor_sidecar(payload[:-1])

    def test_desert_atlas_flags_round_trip_and_validate(self):
        scene = self.sample_scene()
        water = bytearray(10000)
        payload = encode_floor_sidecar(scene, water=water, water_color=[0, 0, 0], desert_cells=[1, 0])
        decoded = decode_floor_sidecar(payload)
        self.assertEqual(decoded["version"], VERSION)
        self.assertEqual(decoded["desertCells"], [1, 0])
        with self.assertRaisesRegex(ValueError, "desert cell"):
            encode_floor_sidecar(scene, water=water, water_color=[0, 0, 0], desert_cells=[1])
        with self.assertRaisesRegex(ValueError, "truncated"):
            decode_floor_sidecar(payload[:-1])
        corrupt = bytearray(payload)
        corrupt[-1] = 2
        with self.assertRaisesRegex(ValueError, "desert cell"):
            decode_floor_sidecar(corrupt)

    def test_version_5_floor_lists_still_decode_without_patches(self):
        payload = bytearray(encode_floor_sidecar(self.sample_scene())[:-2])  # no patch count: version 5 had none
        struct.pack_into("<H", payload, 4, 5)
        decoded = decode_floor_sidecar(bytes(payload))
        self.assertEqual((decoded["version"], decoded["fringe"], decoded["patches"]), (5, [], []))

    def test_tileless_elevation_round_trips_with_an_empty_atlas(self):
        # encfite's void boxes: every square is the nothing tile (the lookup's
        # 0), the atlas holds no cell, the sidecar stays valid (171).
        scene = self.sample_scene()
        scene["floor"] = base64.b64encode(bytes(100 * 100 * 2)).decode("ascii")
        scene["roof"] = base64.b64encode(bytes(100 * 100 * 2)).decode("ascii")
        scene["tiles"]["cells"] = []
        payload = encode_floor_sidecar(scene, water=bytearray(100 * 100), water_color=[0.05, 0.05, 0.05])
        decoded = decode_floor_sidecar(payload)
        self.assertEqual(decoded["version"], 7)
        self.assertEqual(decoded["cells"], [])
        self.assertEqual(decoded["water"], [0] * 100 * 100)
        # one drawn square over the empty atlas is still a broken scene
        drawn = self.sample_scene()
        drawn["tiles"]["cells"] = []
        with self.assertRaisesRegex(ValueError, "missing tiles.cells entry"):
            encode_floor_sidecar(drawn, water=bytearray(100 * 100), water_color=[0.05, 0.05, 0.05])
        # the plain form without water stays version 6 and round-trips too
        plain = encode_floor_sidecar(scene)
        self.assertEqual(decode_floor_sidecar(plain)["version"], 6)

    def test_cell_coordinates_select_inner_square_and_validate_outer_cell(self):
        self.assertEqual(cell_content_rect((0, 0), (100, 100)), (6, 6, 94, 94))
        scene = self.sample_scene()
        scene["tiles"]["cells"] = [[420, 0], [89, 0]]
        with self.assertRaisesRegex(ValueError, "tile cell 0 is outside"):
            encode_floor_sidecar(scene)

    def test_rejects_scene_for_wrong_map_or_elevation(self):
        scene = self.sample_scene()
        scene["elevation"] = 3
        with self.assertRaisesRegex(ValueError, "one map elevation"):
            encode_floor_sidecar(scene)

    def test_rejects_floor_reference_outside_cell_table(self):
        scene = self.sample_scene()
        floor = bytearray(base64.b64decode(scene["floor"]))
        struct.pack_into("<H", floor, 0, 3)
        scene["floor"] = base64.b64encode(floor).decode("ascii")
        with self.assertRaisesRegex(ValueError, "missing tiles.cells"):
            encode_floor_sidecar(scene)

    def test_rejects_unsupported_version_and_truncation(self):
        payload = encode_floor_sidecar(self.sample_scene())
        bad_version = bytearray(payload)
        struct.pack_into("<H", bad_version, 4, VERSION + 1)
        with self.assertRaisesRegex(ValueError, "magic/version"):
            decode_floor_sidecar(bad_version)
        with self.assertRaisesRegex(ValueError, "truncated"):
            decode_floor_sidecar(payload[:-1])


class RoofFringeTests(unittest.TestCase):
    @staticmethod
    def art(painted, colour=(10, 12, 8)):
        rgba = np.zeros((36, 80, 4), np.uint8)
        for y, x in painted:
            rgba[y, x] = (*colour, 255)
        return rgba

    def test_sparse_dark_ragged_growth_is_a_fringe(self):
        # blades: a few thin strokes of a dark colour on a mostly empty tile
        blades = [(y, x) for x in range(30, 60, 5) for y in range(8, 20 + x % 7)]
        self.assertTrue(is_fringe(self.art(blades)))

    def test_adobe_roof_closes_outer_and_reentrant_corners_and_keeps_mixed_roofs(self):
        # A 4x4 field with a 2x2 corner missing, then a separate mixed roof.
        roof = {100 * z + x: 1 for z in range(1, 5) for x in range(1, 5) if x < 3 or z < 3}
        roof[202] = 2
        mixed = {108: 1, 109: 1, 208: 2, 209: 3}
        art = np.full((36, 80, 4), 180, np.uint8)
        art[..., 3] = 255
        with TemporaryDirectory() as temp:
            path = Path(temp) / "roof_fringe.png"
            runs, patches = write_fringe_art(
                path, {**roof, **mixed}, lambda t: art, lambda *run: None,
                tile_names={1: "adb006.frm", 2: "adb028.frm", 3: "other.frm"})
            self.assertEqual({p[0] for p in patches if len(p) == 4 and p[3] == 1}, set(roof))
            expected = {(i, e) for i, edges in boundary_edges(roof).items() for e in edges}
            covered = []
            for edge, plane, start, count, x, y, w, h, face, bottom, lo, hi in runs:
                self.assertEqual((lo, hi), (start, start + count))
                fixed = plane - edge % 2
                covered.extend((fixed * 100 + a if edge < 2 else a * 100 + fixed, edge)
                               for a in range(start, start + count))
            self.assertCountEqual(covered, expected)
            with Image.open(path) as image:
                cells = {i: (x, y) for i, x, y, *_ in patches if i in roof}
                stats = roof_edge_check.bevel_stats(runs, cells, np.asarray(image))
                self.assertEqual(stats, {"bevel_squares": len(roof), "bevel_bad_edges": 0,
                                         "bevel_bad_corners": 0, "bevel_clear_texels": 0})
                broken = roof_edge_check.bevel_stats(runs[1:], cells, np.asarray(image))
                self.assertGreater(broken["bevel_bad_edges"], 0)
                self.assertEqual(broken["bevel_bad_corners"], 2)

    def test_stepped_parapet_keeps_star_strip_and_needs_four_supports(self):
        roof = {100 * z + x: 1 for z in range(10, 19) for x in range(10, 19)}
        roof.update({1010: 2, 1011: 3, 1811: 4, 1816: 5})
        names = {1: "grof039.frm", 2: "grof066.frm", 3: "grof000.frm", 4: "grof101.frm", 5: "grof057.frm"}
        art = {t: np.full((36, 80, 4), (20 * t, 70, 40, 255), np.uint8) for t in names}

        def wall(edge, plane, start, count):
            return plane - 0.1, plane + 0.1, 1.87, start, start + count, []

        with TemporaryDirectory() as temp:
            path = Path(temp) / "roof_fringe.png"
            runs, patches = write_fringe_art(path, roof, art.get, wall, tile_names=names)
            cells = {i: (x, y) for i, x, y, *p in patches if p == [10]}
            self.assertEqual(set(cells), {100 * z + x for z in range(13, 19) for x in range(12, 18)})
            self.assertEqual([run[6:8] for run in runs], [(288, 136)] * 2 + [(192, 136)] * 2)
            with Image.open(path) as image:
                sheet = np.asarray(image)
                stats = roof_edge_check.bevel_stats(runs, cells, sheet)
                self.assertEqual((stats["bevel_bad_edges"], stats["bevel_bad_corners"], stats["bevel_clear_texels"]),
                                 (0, 0, 0))
                x, y = runs[1][4:6]
                self.assertIn(100, sheet[y:y + 64, x:x + 288, 0])
                self.assertNotIn(100, sheet[y + 72:y + 136, x:x + 288, 0])
            for labels, support in ((names, lambda e, *args: wall(e, *args) if e else None),
                                    ({**names, 3: "grof039.frm"}, wall)):
                _, patches = write_fringe_art(path, roof, art.get, support, tile_names=labels)
                self.assertFalse(any(len(p) == 4 for p in patches))

    def test_wall_cap_follows_the_solid_end_not_a_projecting_foot_or_thin_trim(self):
        from roof_fringe import narrow_cap_span
        page = np.full((30, 48, 4), 255, np.uint8)
        page[:20, 40:, 3] = 0
        body = [0, 7, 2, 6, 2, 0, 2, 0, 0, 2, 0.4]
        trim = [0, 4, 2, 5, 2, 0, 2, 0, 0, 2, 0.06]
        span = narrow_cap_span((1.6, 2, 2, 4, 7, [0, 1]), [body, trim], [[0, 0, 0, 48, 30]], [page], 50)
        np.testing.assert_allclose(span, [6 + 8 / 48, 7])

    def test_adobe_wall_cap_has_two_faces_and_both_ends_on_the_body(self):
        roof = {1010: 1, 1011: 2, 1012: 2}
        art = np.full((36, 80, 4), 255, np.uint8)
        with TemporaryDirectory() as temp:
            path = Path(temp) / "roof_fringe.png"
            runs, patches = write_fringe_art(
                path, roof, lambda t: art, lambda *args: (10.82, 11.22, 1.9, 10.04, 13.5, []),
                tile_names={1: "adb024.frm", 2: "adb022.frm"})
            self.assertEqual([p[3] for p in patches], [11] * 3)
            self.assertEqual([r[3] for r in runs], [3, 3, 1, 1])
            np.testing.assert_allclose([r[8] for r in runs], [10.775, 11.265, 9.995, 13.545])

    def test_mixed_adobe_keeps_neighbour_material_and_diagonal_corner(self):
        roof = {z * 100 + x: 1 if x < 14 and z < 14 else 3 for z in range(10, 15) for x in range(10, 15)}
        roof[1111] = 2
        names = {1: "adb006.frm", 2: "adb028.frm", 3: "woodfl01.frm"}
        art = {t: np.full((36, 80, 4), (t * 40, 30, 10, 255), np.uint8) for t in names}
        with TemporaryDirectory() as temp:
            path = Path(temp) / "roof_fringe.png"
            runs, patches = write_fringe_art(
                path, roof, art.get, lambda e, p, a, n: (p - .2, p + .2, 1.87, a, a + n, []), tile_names=names)
            self.assertEqual(len(runs), 4)
            self.assertEqual({p[0] for p in patches if p[3] == 12}, {i for i, t in roof.items() if t == 3})
            with Image.open(path) as image:
                sheet = np.asarray(image)
                for i, x, y, profile in patches:
                    self.assertTrue(np.all(sheet[y:y + 100, x:x + 100, 0] == (120 if profile == 12 else 80)))

    def test_gable_uses_one_projected_picture_and_keeps_source_openings(self):
        group = {z * 100 + x: 1 for z in range(10, 22) for x in range(10, 20)}
        group[1014], group[2119], group[1515] = 2, 3, 4
        names = {1: "chur012.frm", 2: "chur000.frm", 3: "chur091.frm", 4: "epagh178.frm"}
        art = {t: np.full((36, 80, 4), (30, 20, 15, 255), np.uint8) for t in names}
        art[4][12:20, 32:44] = 0

        def wall(edge, plane, start, count):
            return plane - 0.1, plane + 0.1, 1.87, start, start + count, []

        with TemporaryDirectory() as temp:
            path = Path(temp) / "roof_fringe.png"
            runs, patches = write_fringe_art(path, group, art.get, wall, tile_names=names)
            cells = {i: (x, y) for i, x, y, *p in patches if p}
            self.assertEqual({i: p[0] for i, _, _, *p in patches if p},
                             {100 * z + x: x - 9 for x in range(13, 19) for z in range(13, 21)})
            with Image.open(path) as image:
                sheet = np.asarray(image)
                stats = roof_edge_check.bevel_stats(runs, cells, sheet)
                self.assertEqual((stats["bevel_bad_edges"], stats["bevel_bad_corners"]), (0, 0))
                self.assertGreater(stats["bevel_clear_texels"], 0)
                for i, (x, y) in cells.items():
                    if i % 100 in (15, 16):
                        col = x if i % 100 == 16 else x + 99
                        self.assertTrue(sheet[y:y + 100, col, 3].all())
            self.assertEqual(runs[1][7], 72)
            names.update({5: "chur071.frm", 6: "chur073.frm", 7: "chur080.frm"})
            group.update({1810: 5, 1811: 6, 1812: 7})
            tower, _ = write_fringe_art(path, group, lambda t: art[1], wall, tile_names=names)
            self.assertEqual([r[7] for r in tower], [72, 264, 8, 8])
            with Image.open(path) as image:
                x, y = tower[1][4:6]
                self.assertTrue(np.asarray(image)[y + 72:y + 264, x + 96:x + 192, 3].all())
            _, flat = write_fringe_art(path, group, lambda t: art[1], lambda *args: None, tile_names=names)
            self.assertFalse(any(len(p) == 4 for p in flat))

    def test_recessed_entrance_keeps_the_unsupported_canopy_clear(self):
        # The art leaves a 2x2 notch. The walls stop a bay earlier on both sides.
        field = {z * 100 + x: 1 for z in range(10, 19) for x in range(10, 19) if z < 17 or x < 17}
        group = dict.fromkeys({i + 302 for i in field} | set(field))

        def wall(edge, plane, start, count):
            if (edge, plane) in ((1, 22), (3, 21)):
                return plane - 0.1, plane + 0.1, 1.87, start, start + count - 1.2, []

        roof, levels = _upper_footprint(field, group, wall)
        self.assertEqual(levels, 1)
        self.assertEqual(set(roof), {i + 302 for i in field if i % 100 < 16 or i // 100 < 16})

    def test_support_selects_upper_storeys_and_closes_the_original_facade(self):
        # The same painted field, one or two storeys above different ground walls.
        field = {100 * z + x: 1 for z in range(10, 16) for x in range(10, 16)}
        roof = {100 * z + x: 2 for z in range(10, 22) for x in range(10, 20)}
        roof.update(field)
        names = {1: "tp153.frm", 2: "levl031.frm"}
        art = {t: np.full((36, 80, 4), (10, 20, t * 50, 255), np.uint8) for t in names}
        with TemporaryDirectory() as temp:
            path = Path(temp) / "roof_fringe.png"
            for levels in (1, 2):
                front = (10 + 3 * levels, 16 + 3 * levels, 10 + 2 * levels, 16 + 2 * levels)

                def wall(edge, plane, start, count):
                    if plane == front[edge]:
                        return plane - 0.1, plane + 0.1, 1.87, start, start + count, []

                runs, patches = write_fringe_art(path, roof, art.get, wall, tile_names=names)
                cells = {p[0]: p[1:3] for p in patches if len(p) == 4 and p[3] == levels + 1}
                self.assertEqual(set(cells), {i + 302 * levels for i in field})
                self.assertEqual(len(runs), 4)
                with Image.open(path) as image:
                    sheet = np.asarray(image)
                    stats = roof_edge_check.bevel_stats(runs, cells, sheet, "upper")
                    self.assertEqual(stats, {"upper_squares": 36, "upper_bad_edges": 0,
                                             "upper_bad_corners": 0, "upper_clear_texels": 0})
                    for edge, plane, _, _, x, y, w, h, face, *_ in runs:
                        self.assertEqual(plane, front[edge])
                        self.assertAlmostEqual(face, plane + (0.105 if edge % 2 else -0.105))
                        self.assertEqual(h, 96 * levels)
                        self.assertEqual(sheet[y + h // 2, x + w // 2, 2], 100)
            for labels, support in ((names, lambda *args: None), ({**names, 2: "levl056.frm"}, wall),
                                    ({**names, 1: "chur001.frm"}, wall)):
                _, patches = write_fringe_art(path, roof, art.get, support, tile_names=labels)
                self.assertFalse(any(len(p) == 4 for p in patches))

    def test_whole_roofs_solid_strips_metal_and_light_growth_are_not(self):
        ys, xs = np.mgrid[0:36, 0:80]
        u, v = donor_proj.delta_to_ground(xs + 0.5 - 48, ys + 0.5)
        diamond = [(y, x) for y, x in zip(*np.nonzero((u >= 0) & (u < 1) & (v >= 0) & (v < 1)))]
        self.assertFalse(is_fringe(self.art(diamond)))                      # a whole roof tile
        strip = [(y, x) for y in range(14, 20) for x in range(10, 70)]
        self.assertFalse(is_fringe(self.art(strip)))                        # a solid trim strip
        blades = [(y, x) for x in range(30, 60, 5) for y in range(8, 20 + x % 7)]
        self.assertFalse(is_fringe(self.art(blades, (120, 130, 110))))      # bright: a metal roof with holes
        self.assertFalse(is_fringe(self.art([])))

    def test_art_image_and_entries(self):
        blades = [(y, x) for x in range(30, 60, 5) for y in range(8, 20 + x % 7)]
        with TemporaryDirectory() as temp:
            png = Path(temp) / "roof_fringe.png"
            # squares 101, 102 (a run of two) and 105 (another): the same tile art on one wall line
            entries, patches = write_fringe_art(
                png, {101: 7, 102: 7, 103: 8, 105: 7}, lambda tile: self.art(blades if tile == 7 else []),
                lambda edge, plane, start, count: (plane - 0.2, plane + 0.1, 1.88, float(start), float(start + count), []))
            self.assertTrue(entries)
            self.assertEqual(patches, [])
            for edge, plane, start, count, x, y, width, height, face, top, lo, hi in entries:
                self.assertIn((start, count), [(1, 2), (5, 1), (1, 1)])  # 103 is no fringe: the runs break there
                self.assertIn(round(face - plane, 3), (-0.2, 0.1))        # the wall's outer face, one of its two sides
                self.assertEqual((top, lo, hi), (1.88, start, start + count))
                self.assertEqual((width, height), (count * (-donor_proj.SQ_U[0] if edge < 2 else donor_proj.SQ_V[0]), BELT_ROWS + EDGE_ROWS))
            self.assertEqual(Image.open(png).height, sum(entry[7] + 1 for entry in entries) + 1)
            self.assertEqual(write_fringe_art(png, {101: 8}, lambda tile: self.art([]), lambda *run: None), ([], []))
            self.assertFalse(png.exists())

    def test_the_belt_continues_the_walls_art_and_the_edge_stands_on_it(self):
        # one wall row along u at v = 3 (edge 0 of squares 3, 4 of row 3), its picture 96 x 60 on a page,
        # a striped picture: column c is grey 10 + c, the top band (6 rows) above the cap is red
        page = np.zeros((60, 96, 4), np.uint8)
        page[..., :3] = (10 + np.arange(96))[None, :, None]
        page[..., 3] = 255
        page[:6, :, :3] = (250, 0, 0)
        walls = [[0, 3.0, 3.0, 5.0, 3.0, 0.0, 2.0, 0, 0, 2.0 - 6 / 96.0, 0.2, -1]]
        sprites = [[0, 0, 0, 96, 60]]
        run = (0, 3, 3, [(303, None), (304, None)])
        belt = belt_art([0], walls, sprites, [page], 96.0, run)
        self.assertEqual(belt.shape, (BELT_ROWS + BELT_LAP, 96, 4))
        self.assertTrue((belt[..., 3] == 255).all())
        # u grows to the left on the screen, so the strip's column 0 is the wall's end (u = 5): the picture's b end
        self.assertEqual(int(belt[-1, 0, 0]), 10 + 95)
        self.assertEqual(int(belt[-1, 95, 0]), 10)
        self.assertEqual(belt_art([], walls, sprites, [page], 96.0, run), None)
        strip = np.zeros((STRIP_ROWS, 96, 4), np.uint8)
        strip[-3:, ::2] = (1, 2, 3, 255)
        band = compose_band(strip, belt)
        self.assertEqual(band.shape, (BELT_ROWS + EDGE_ROWS, 96, 4))
        self.assertTrue((band[EDGE_ROWS:, :, 3] == 255).all())      # the belt is solid
        self.assertEqual(tuple(band[EDGE_ROWS - 1, 0, :3]), (1, 2, 3))  # the strip's outline over the belt's lap rows
        self.assertEqual(band[0, :, 3].max(), 0)                    # nothing above the ragged edge

    def test_a_run_stands_on_the_outer_face_of_the_wall_under_its_roof_edge(self):
        class Slab:
            def __init__(self, axis, plane, side, thick, rows, lo, hi):
                self.axis, self.plane, self.side, self.thick, self.rows, self.lo, self.hi = axis, plane, side, thick, rows, lo, hi

            def band(self):
                return min(self.plane, self.plane + self.side * self.thick), max(self.plane, self.plane + self.side * self.thick)

        # rows: [sprite, ua, va, ub, vb, z0, z1, _, _, zc]; a wall along u on v = 9.875, its body up to 10.09
        walls = [[0, 2.0, 9.875, 6.0, 9.875, 0, 2.0, 0, 0, 1.88]]
        slabs = [Slab(0, 9.875, 1.0, 0.215, [0], 2.0, 6.0), Slab(0, 14.0, 1.0, 0.215, [], 2.0, 6.0)]
        # edge 1 (roof below v = 10): the outer face is the high side
        self.assertEqual(wall_under(slabs, walls, 1, 10, 3, 2), (10.09, 1.88, 3.0, 5.0))
        # edge 0 (roof above v = 10): the outer face is the low side
        self.assertEqual(wall_under(slabs, walls, 0, 10, 3, 2), (9.875, 1.88, 3.0, 5.0))
        # a wall a tile away, one along the other axis, or none under the run: no band
        self.assertIsNone(wall_under(slabs, walls, 1, 11, 3, 2))
        self.assertIsNone(wall_under(slabs, walls, 3, 10, 3, 2))
        self.assertIsNone(wall_under(slabs, walls, 1, 10, 7, 2))

    def test_a_band_that_is_not_genuine_takes_its_roofs_donor_edge(self):
        # a genuine strip: concrete along the bottom rows, a ragged top over it
        def strip_of(count, per_tile, upside_down=False):
            strip = np.zeros((STRIP_ROWS, count * per_tile, 4), np.uint8)
            strip[-3:] = (30, 30, 30, 255)
            strip[-EDGE_ROWS:-3, ::3] = (200, 0, 0, 255)  # rebar
            return strip[::-1].copy() if upside_down else strip

        u_tile, v_tile = int(-donor_proj.SQ_U[0]), int(donor_proj.SQ_V[0])
        self.assertGreaterEqual(foot_cover(strip_of(2, u_tile)), 0.99)
        self.assertLess(foot_cover(strip_of(2, u_tile, upside_down=True)), 0.5)  # the straight edge on top: not genuine
        art = np.zeros((2, 2, 4), np.uint8)
        mk = lambda edge, plane, start, squares: (edge, plane, start, [(i, art) for i in squares])
        runs = [mk(1, 11, 3, [103, 104]),                 # genuine, roof A (squares 103-104 and 203 are one footprint)
                mk(3, 4, 3, [203, 303, 403]),             # slab-cut, roof A: takes A's donor
                mk(0, 51, 7, [5107, 5108])]               # not genuine, roof B: A is far, B has none: the map's donor
        strips = [strip_of(2, u_tile), strip_of(3, v_tile, upside_down=True), strip_of(2, u_tile, upside_down=True)]
        roof = {103: 1, 104: 1, 203: 1, 303: 1, 403: 1, 5107: 1, 5108: 1}
        comp = components_of(roof)
        self.assertEqual(comp[103], comp[403])
        self.assertNotEqual(comp[103], comp[5107])
        pool = [(runs[0], strips[0], comp[103])]
        out = donate(runs, strips, [True, False, False], pool, comp)
        self.assertTrue(np.array_equal(out[0], strips[0]))
        for n, (run, per_tile) in enumerate(((runs[1], v_tile), (runs[2], u_tile)), start=1):
            width = len(run[3]) * per_tile
            self.assertEqual(out[n].shape, (STRIP_ROWS, width, 4))
            self.assertEqual(out[n][:-EDGE_ROWS, :, 3].max(), 0)             # nothing above the donor's height
            self.assertGreaterEqual(foot_cover(out[n]), 0.99)                # ragged on top, concrete along the bottom
            self.assertTrue((out[n][-3:, :, :3] == 30).all())
            self.assertTrue((out[n][-EDGE_ROWS:-3, 0:width:3, 0] == 200).sum() > 0)  # the donor's rebar, repeated along the run
        # a run's strip made of the donor repeats it: shifted by the donor's length it is the same
        repeat = lay_donor((strips[0], 2, 1), 1, 6)
        self.assertTrue((repeat[:, :2 * u_tile] == repeat[:, 2 * u_tile:4 * u_tile]).all())

    def test_genuine_bands_on_one_roof_share_donor_height(self):
        u_tile, v_tile = int(-donor_proj.SQ_U[0]), int(donor_proj.SQ_V[0])

        def strip(count, per_tile, step):
            value = np.zeros((STRIP_ROWS, count * per_tile, 4), np.uint8)
            value[-3:] = (30, 30, 30, 255)
            value[-EDGE_ROWS:-3:step] = (200, 0, 0, 255)
            return value

        art = np.zeros((2, 2, 4), np.uint8)
        long_run = (1, 11, 3, [(103, art), (104, art), (105, art)])
        short_run = (3, 14, 3, [(305, art), (405, art)])
        donor = strip(3, u_tile, 2)
        other = strip(2, v_tile, 5)
        donor_profile = (donor[..., 3] > 0).mean(axis=1)
        other_profile = (other[..., 3] > 0).mean(axis=1)
        self.assertFalse(np.array_equal(donor_profile, other_profile))

        out = donate([long_run, short_run], [donor, other], [True, True],
            [(long_run, donor, 1), (short_run, other, 1)], {103: 1, 305: 1})
        first_profile = (out[0][..., 3] > 0).mean(axis=1)
        second_profile = (out[1][..., 3] > 0).mean(axis=1)
        self.assertTrue(np.array_equal(first_profile, second_profile))
        self.assertGreaterEqual(foot_cover(out[0]), 0.99)
        self.assertGreaterEqual(foot_cover(out[1]), 0.99)
        # A supported, transparent return has its own sparse strokes. Keep
        # them in the original columns instead of stretching the other side.
        native = donate([long_run, short_run], [donor, other], [True, True],
                        [(long_run, donor, 1), (short_run, other, 1)], {103: 1, 305: 1},
                        overhangs={103, 305})
        self.assertTrue(np.array_equal(native[1], other))

    def test_shared_edge_profile_uses_the_component_median(self):
        u_tile = int(-donor_proj.SQ_U[0])
        art = np.zeros((2, 2, 4), np.uint8)
        runs = [(edge, 10 + edge, 3, [(103 + edge * 100, art), (104 + edge * 100, art)])
                for edge in (0, 1, 2)]

        def strip(dense):
            value = np.zeros((STRIP_ROWS, 2 * u_tile, 4), np.uint8)
            value[-3:] = (30, 30, 30, 255)
            if dense:
                value[-EDGE_ROWS:-3] = (200, 0, 0, 255)
            else:
                value[-EDGE_ROWS:-3:3] = (200, 0, 0, 255)
            return value

        strips = [strip(False), strip(False), strip(True)]
        comp = {index: 1 for run in runs for index, _ in run[3]}
        pool = [(run, value, 1) for run, value in zip(runs, strips)]
        out = donate(runs, strips, [True] * 3, pool, comp)
        sparse_profile = (strips[0][-EDGE_ROWS:, :, 3] > 0).mean(axis=1)
        out_profile = (out[0][-EDGE_ROWS:, :, 3] > 0).mean(axis=1)
        self.assertTrue(np.array_equal(out_profile, sparse_profile))

    def test_a_band_stands_only_over_squares_with_a_wall_under_it(self):
        art = np.zeros((2, 2, 4), np.uint8)
        runs = [(0, 5, 3, [(503 + i, art) for i in range(6)])]
        wall_of = lambda edge, plane, start, count: None if start in (5, 6) else (0.0, 1.0, 1.88, 0.0, 99.0, [])
        out, strips, good = cut_to_walls(runs, [object()], [True], wall_of)
        self.assertEqual([(run[2], len(run[3])) for run in out], [(3, 2), (7, 2)])   # broken where the wall is broken
        self.assertEqual((strips, good), ([None, None], [False, False]))
        # a wall under all of it leaves the run as it is
        out, strips, good = cut_to_walls(runs, ['s'], [True], lambda *run: (0.0, 1.0, 1.88, 0.0, 99.0, []))
        self.assertEqual((out, strips, good), (runs, ['s'], [True]))
        # none under it: no band
        self.assertEqual(cut_to_walls(runs, ['s'], [True], lambda *run: None)[0], [])

    def test_opposite_sides_of_a_one_square_deep_roof_stay_two_runs(self):
        art = np.zeros((2, 2, 4), np.uint8)
        roof = {500 + x: 1 for x in range(3, 7)}
        open_of = {index: [0, 1] for index in roof}
        sides = roof_sides(roof, open_of)
        runs = [(0, 5, 3, [(i, art) for i in (503, 504, 505, 506)]), (1, 6, 3, [(i, art) for i in (503, 504, 505, 506)])]
        out, _, _ = whole_sides(runs, [None, None], [False, False], sides)
        self.assertEqual(sorted((run[0], run[1], run[2], len(run[3])) for run in out), [(0, 5, 3, 4), (1, 6, 3, 4)])

    def test_a_merged_run_keeps_its_art_and_falls_back_on_it_without_a_donor(self):
        art = np.zeros((36, 96, 4), np.uint8)
        art[20:30, 40:60] = 255
        roof = {500 + x: 1 for x in range(3, 6)}
        sides = roof_sides(roof, {index: [0] for index in roof})
        out, strips, _ = whole_sides([(0, 5, 3, [(503, art)])], [None], [False], sides)
        self.assertIs(out[0][3][0][1], art)
        self.assertIsNone(out[0][3][1][1])
        self.assertTrue(own_strip(out[0])[..., 3].any())
        self.assertTrue(donate(out, strips, [False], [], components_of(roof))[0][..., 3].any())

    def test_a_plain_square_a_band_crosses_keeps_its_roof_as_a_patch(self):
        blades = [(y, x) for x in range(30, 60, 5) for y in range(8, 20 + x % 7)]
        with TemporaryDirectory() as temp:
            plain = self.art([(y, x) for y in range(36) for x in range(80)], (120, 130, 110))
            roof = {101: 7, 102: 8, 103: 8, 201: 8, 202: 8, 203: 8, 301: 8, 302: 8, 303: 8}
            entries, patches = write_fringe_art(
                Path(temp) / "roof_fringe.png", roof, lambda tile: self.art(blades) if tile == 7 else plain,
                lambda edge, plane, start, count: (plane - 0.2, plane + 0.1, 1.88, float(start), float(start + count), []))
            crossed = {index for entry in entries for index in roof_edge_check.run_squares(entry)}
            self.assertTrue({201, 301} <= crossed)                              # the plain squares are in a band ...
            self.assertTrue({201, 301} <= {index for index, _, _ in patches})   # ... and keep their flat roof

    def test_a_band_faces_the_roof_across_the_edge_away_from_the_outside(self):
        # the outside past v = face (side 1): the roof is across edge 0 (dz - 1); a ring square open there is no roof
        self.assertEqual([inner_edge(clip) for clip in ((0, 0.9, 1), (0, 0.1, -1), (1, 0.9, 1), (1, 0.1, -1))], [0, 1, 2, 3])

    def test_a_roof_with_no_plain_tile_has_no_donor(self):
        plain = self.art([(y, x) for y in range(36) for x in range(80)], (120, 130, 110))
        blades = self.art([(y, x) for x in range(30, 60, 5) for y in range(8, 20 + x % 7)])
        roof = {101: 8, 102: 8, 201: 8, 202: 8, 105: 7, 106: 7}
        art_of = lambda tile: blades if tile == 7 else plain
        comp = components_of(roof)
        open_of = boundary_edges(roof)
        donors = donor_tiles(roof, open_of, set(), comp, art_of)
        self.assertNotIn(comp[105], donors)   # a ruin borrows no roof from its neighbour
        self.assertEqual(donors[comp[101]], 8)
        self.assertEqual(donor_tiles({105: 7, 106: 7}, boundary_edges({105: 7, 106: 7}), set(), components_of({105: 7, 106: 7}), art_of), {})

    def test_a_roof_whose_runs_are_all_cut_away_keeps_its_tidied_patches(self):
        blades = [(y, x) for x in range(30, 60, 5) for y in range(8, 20 + x % 7)]
        with TemporaryDirectory() as temp:
            png = Path(temp) / "roof_fringe.png"
            plain = self.art([(y, x) for y in range(36) for x in range(80)], (120, 130, 110))
            roof = {101: 7, 102: 8, 103: 8, 201: 8, 202: 8, 203: 8, 301: 8, 302: 8, 303: 8}
            art_of = lambda tile: self.art(blades) if tile == 7 else plain
            with_wall = write_fringe_art(
                png, roof, art_of,
                lambda edge, plane, start, count: (plane - 0.2, plane + 0.1, 1.88, float(start), float(start + count), []))
            self.assertTrue(with_wall[0])
            entries, patches = write_fringe_art(png, roof, art_of, lambda *run: None)   # no wall stands under any run
            self.assertEqual(entries, [])                                               # so no band ...
            self.assertTrue(patches)                                                    # ... but the split roof is still a patch
            self.assertTrue(png.exists())
            sheet = np.asarray(Image.open(png).convert("RGBA"))
            for index, x, y in patches:
                self.assertTrue(x + 100 <= sheet.shape[1] and y + 100 <= sheet.shape[0])
            self.assertEqual(write_fringe_art(png, {}, art_of, lambda *run: None), ([], []))
            self.assertFalse(png.exists())                                              # nothing at all: no image

    def test_a_footprint_side_that_is_not_one_genuine_run_becomes_one_run(self):
        art = np.zeros((2, 2, 4), np.uint8)
        # a roof of squares x 3..6 on row 5: its north side (edge 0, line v = 5) is 4 squares along u
        roof = {5 * 100 + x: 1 for x in range(3, 7)}
        open_of = {index: [0] for index in roof}
        sides = roof_sides(roof, open_of)
        self.assertIn((0, 5, 3, [503, 504, 505, 506]), sides)
        fragments = [(1, 6, 3, [(503, art)]), (0, 5, 5, [(505, art), (506, art)])]
        strips = [np.zeros((STRIP_ROWS, 48, 4), np.uint8)] * 2
        runs, out, good = whole_sides(fragments, strips, [False, False], sides)
        self.assertEqual([(run[0], run[1], run[2], len(run[3])) for run in runs if run[0] == 0], [(0, 5, 3, 4)])
        self.assertEqual(len(runs), 1)
        self.assertEqual((out, good), ([None], [False]))
        # one genuine run over the whole side stays as it is
        whole = [(1, 6, 3, [(i, art) for i in (503, 504, 505, 506)])]
        runs, out, good = whole_sides(whole, [strips[0]], [True], sides)
        self.assertEqual((runs, good), (whole, [True]))

    def test_bands_that_meet_at_a_corner_end_on_each_others_faces_and_share_a_top(self):
        art = np.zeros((2, 2, 4), np.uint8)
        # a band along u on the face v = 10.1 over x 3..6, one along v on the face u = 2.9 over z 10..13: the art
        # names the other edges (1 and 3), the corner is where the faces cross, both ends are short of it
        runs = [(1, 11, 3, [(i, art) for i in range(3)]), (3, 3, 10, [(i, art) for i in range(3)])]
        bodies = [None, None]
        places = resolve_runs(runs, bodies, [None, None], 1.88)
        places = [list(place) for place in places]
        # no wall: the faces are the tile lines 11 and 3: the u band's low end meets the v band's face
        self.assertAlmostEqual(places[0][2], 3.0)
        self.assertEqual(places[0][1], places[1][1])

    def test_pieces_of_one_wall_line_that_follow_each_other_are_one_run(self):
        art = np.zeros((36, 80, 4), np.uint8)
        # edge 1 of squares (3, 4), (4, 4), (6, 4): the line v = 5; edge 0 of (4, 5) lies on it too
        runs = runs_of({403: [(1, art)], 404: [(1, art)], 406: [(1, art)], 504: [(0, art)]})
        self.assertEqual([(edge, plane, start, len(members)) for edge, plane, start, members in runs],
                         [(0, 5, 4, 1), (1, 5, 3, 2), (1, 5, 6, 1)])

    def test_unrolled_strip_lays_the_wall_line_flat(self):
        # a slab of ground (u, v) = (0..1, 0..0.2) on square 0, a wall along u at v = 0 (edge 0)
        ys, xs = np.mgrid[0:36, 0:80]
        u, v = donor_proj.delta_to_ground(xs + 0.5 - 48, ys + 0.5)
        art = np.zeros((36, 80, 4), np.uint8)
        art[(u >= 0) & (u < 1) & (v >= 0) & (v < 0.2)] = (10, 12, 8, 255)
        strip = unroll(0, 0, 0, [(0, art)])
        self.assertEqual(strip.shape, (STRIP_ROWS, 48, 4))
        rows = np.nonzero(strip[..., 3].any(axis=1))[0]
        # the slab is one band along the bottom of the strip, as thick as its depth on the screen
        self.assertEqual(rows[-1], STRIP_ROWS - 1)
        self.assertLessEqual(len(rows), int(0.2 * 32) + 2)
        self.assertEqual(len(rows), rows[-1] - rows[0] + 1)


class RoofEdgeTests(unittest.TestCase):
    @staticmethod
    def tile(parts):
        """An 80 x 36 iso tile: parts is [(u0, u1, v0, v1, rgb)] of the ground square, painted in order."""
        ys, xs = np.mgrid[0:36, 0:80]
        u, v = donor_proj.delta_to_ground(xs + 0.5 - 48, ys + 0.5)
        rgba = np.zeros((36, 80, 4), np.uint8)
        for u0, u1, v0, v1, rgb in parts:
            rgba[(u >= u0) & (u < u1) & (v >= v0) & (v < v1)] = (*rgb, 255)
        return rgba

    def test_only_fitted_tents_get_a_ridge_and_four_edges(self):
        tiles = {z * 100 + x: 1 for z in range(10, 16) for x in range(10, 15)}
        tiles[1113] = 2
        art = np.full((36, 80, 4), (91, 70, 54, 255), np.uint8)
        with TemporaryDirectory() as temp:
            path = Path(temp) / "rim.png"
            for names in ({1: "arrf005.frm", 2: "arrf002.frm"}, {1: "yrf1006.frm", 2: "yrf1003.frm"}):
                runs, patches = write_fringe_art(path, tiles, lambda _: art, lambda *a: None,
                                                  tile_names=names, tent_shapes=tent_roofs(tiles, names, lambda _: art, set(tiles)))
                cells = {i: (x, y) for i, x, y, *p in patches if p}
                self.assertEqual({i: p[0] for i, _, _, *p in patches if p},
                                 {z * 100 + x: x + 4 for z in range(11, 15) for x in range(10, 14)})
                self.assertEqual(len(patches), len(tiles))
                self.assertEqual([run[0] for run in runs], list(range(4)))
                self.assertTrue(all(runs[e][9] > 1.4 for e in (1, 3)))
                with Image.open(path) as image:
                    stats = roof_edge_check.bevel_stats(runs, cells, np.asarray(image))
                    self.assertEqual(stats["bevel_bad_edges"] + stats["bevel_bad_corners"] + stats["bevel_clear_texels"], 0)
            for missing in (1113, 1212):
                _, patches = write_fringe_art(path, tiles, lambda _: art, lambda *a: None,
                                               tile_names=names, tent_shapes=tent_roofs(tiles, names, lambda _: art, set(tiles) - {missing}))
                self.assertFalse(any(len(p) == 4 for p in patches))

    def test_low_parapets_require_a_complete_rim_and_support(self):
        def wall(edge, plane, start, count):
            return plane - .1, plane + .1, 1.88, start, start + count, []

        with TemporaryDirectory() as temp:
            path = Path(temp) / "rim.png"
            for family, labels in [
                    ("wroof", ("15 02 02 01", "05 06 06 04", "05 06 06 04", "12 11 11 10")),
                    ("redbrk", ("04 03 02 01", "05 tp153 tp153 12", "07 tp153 tp153 13", "08 09 10 11"))]:
                roof, names = {}, {}
                for v, row in enumerate(labels):
                    for u, label in enumerate(row.split()):
                        i = 100 * (10 + v) + 10 + u
                        roof[i] = i
                        names[i] = (family + label if label.isdigit() else label) + ".frm"
                art = self.tile([(0, 1, 0, 1, (100, 75, 50))])
                runs, patches = write_fringe_art(path, roof, lambda _: art, wall, tile_names=names)
                self.assertEqual([run[7] for run in runs], [40] * 4)
                for run in runs:
                    edge, plane = run[:2]
                    lip = (run[8] - plane) * (1 if edge % 2 else -1) - 0.1
                    if family == "wroof":
                        # At 111 px, the bevel must clear the attached window.
                        self.assertGreater(lip - 0.05 * 3 / 4, 0.03)
                        self.assertLess(lip, 0.08)
                    else:
                        self.assertAlmostEqual(lip, 0.02)
                    self.assertLess(run[9], min(1.88, 96 / 51.06858))
                self.assertEqual({i for i, _, _, *p in patches if p == [13]},
                                 {100 * z + x for z in range(11, 14) for x in range(11, 14)})
                for support, tiles in ((lambda *a: None, roof), (wall, {i: t for i, t in roof.items() if i != 1313})):
                    _, patches = write_fringe_art(path, tiles, lambda _: art, support, tile_names=names)
                    self.assertFalse(any(len(p) == 4 for p in patches))

    def test_flat_eaves_and_grates_keep_their_original_cutouts(self):
        grey = self.tile([(0, 1, 0.65, 1, (15, 15, 15))])
        names = dict(enumerate(("ruf3001.frm", "plk5000.frm", "jrt2002.frm", "wroof11.frm",
                                "rofbk035.frm", "vrof001.frm", "epagh100.frm", "extra002.frm")))
        tiles = {101 + k: k for k in names}

        def wall(edge, plane, start, count):
            return plane - .1, plane + .1, 1.88, start, start + count, []

        with TemporaryDirectory() as temp:
            path = Path(temp) / "rim.png"
            # No patch means the renderer uses the unmodified tile atlas.
            self.assertEqual(write_fringe_art(path, tiles, lambda t: grey, wall, tile_names=names), ([], []))
            names[1] = "plk5999.frm"
            entries, patches = write_fringe_art(path, tiles, lambda t: grey, wall, tile_names=names)
            self.assertEqual([(start, count) for _, _, start, count, *_ in entries], [(2, 1)])
            self.assertTrue(all(index == 102 for index, *_ in patches))

    def test_shingles_leave_the_rebar_on_the_four_supports_including_overhangs(self):
        grey = (20, 20, 20)
        field = (100, 75, 50)
        brown = (0, 1, 0, 1, field)
        u, v = (0, 1, 0.68, 1, grey), (0.68, 1, 0, 1, grey)
        names = {1: "tp069.frm", 2: "tp084.frm", 3: "tp086.frm", 4: "tp110.frm",
                 5: "tp085.frm", 6: "tp182.frm", 7: "fom1000.frm"}
        art = {k: self.tile(parts) for k, parts in enumerate(
            ([u], [v], [brown], [brown, u], [brown, v], [brown, u, v], []), 1)}
        squares = {100 * z + x: 3 for x in range(20, 25) for z in range(20, 25)}
        for s in range(20, 25):
            squares[2000 + s] = 1
            squares[100 * s + 20] = 2
            if s > 20:
                squares[2400 + s] = 4
                squares[100 * s + 24] = 5
        squares[2424] = 6
        squares[2225] = 7

        def support(edge, plane, start, count):
            if plane in (21, 25) and start + count > 21 and start < 25:
                return plane - 0.12, plane + 0.1, 1.88, 21.0, 25.0, []

        with TemporaryDirectory() as temp:
            path = Path(temp) / "rim.png"
            runs, patches = write_fringe_art(path, squares, art.get, support, tile_names=names)
            self.assertEqual(sorted((e, p) for e, p, *_ in runs), [(1, 21), (1, 25), (3, 21), (3, 25)])
            for _, plane, *_, face, bottom, lo, hi in runs:
                self.assertEqual(face, 20.88 if plane == 21 else 25.1)
                self.assertEqual((lo, hi), (20.88, 25.1))
            cells = {i: (x, y) for i, x, y in patches}
            sheet = np.asarray(Image.open(path))
            for index in (2020, 2224, 2424):
                x, y = cells[index]
                cell = sheet[y + 6:y + 94, x + 6:x + 94]
                self.assertTrue((cell[..., 3] > 0).any())
                self.assertFalse((cell[..., 0] == grey[0]).any())

    def test_a_whole_shingle_tile_is_a_roof_and_a_grey_top_is_a_wall_top(self):
        pieces, roof = split_tile(self.tile([(0, 1, 0, 1, (120, 80, 50))]))
        self.assertEqual(pieces, [])
        pieces, roof = split_tile(self.tile([(0, 1, 0.6, 1, (120, 80, 50)), (0, 1, 0, 0.3, (14, 14, 14))]))
        self.assertTrue(pieces)                                        # the grey strip stands up
        self.assertTrue(roof is not None and (roof[..., 3] > 0).any())  # the shingle part stays a roof
        grey = (np.abs(roof[..., 0].astype(int) - roof[..., 2]) < 6) & (roof[..., 3] > 0)
        self.assertFalse(grey.any())                                   # none of the dark part is left on the roof
        self.assertEqual(unproject_cell(roof).shape[:2], (100, 100))

    def test_an_unsupported_partial_grey_roof_tile_stays_flat(self):
        partial = self.tile([(0, 1, 0, 0.3, (14, 14, 14))])
        pieces, roof = split_tile(partial, (0, 1, 2, 3), wall_supported=False)
        self.assertEqual(pieces, [])
        self.assertIs(roof, partial)

        with TemporaryDirectory() as temp:
            png = Path(temp) / "roof_fringe.png"
            entries, patches = write_fringe_art(png, {101: 7}, lambda _: partial,
                                                lambda *run: None)
            self.assertEqual(entries, [])
            self.assertEqual(patches, [])
            self.assertFalse(png.exists())

    def test_a_whole_painted_tile_with_a_grey_slab_on_an_open_edge_stands_up_there(self):
        whole = self.tile([(0, 1, 0, 1, (120, 80, 50)), (0, 1, 0, 0.36, (14, 14, 14))])
        self.assertEqual(split_tile(whole)[0], [])                       # no open edge known: a roof square
        self.assertEqual(split_tile(whole, (1, 2))[0], [])               # the slab is not on those edges
        pieces, roof = split_tile(whole, (0, 2))
        self.assertEqual([edge for edge, _ in pieces], [0])              # the slab stands up on its edge
        self.assertTrue(roof is not None and (roof[..., 3] > 0).any())   # the shingle stays a roof
        grey = (np.abs(roof[..., 0].astype(int) - roof[..., 2]) < 6) & (roof[..., 3] > 0)
        self.assertFalse(grey.any())
        plain = self.tile([(0, 1, 0, 1, (120, 80, 50))])
        self.assertEqual(split_tile(plain, (0, 1, 2, 3))[0], [])         # shingle on every open edge: nothing stands

    def test_a_whole_painted_dark_tile_with_a_slab_on_one_open_edge_stays_a_roof_but_for_the_strip(self):
        from roof_fringe import LEFT_ROOF, RIM, SLAB_STRIP
        # painted whole and nearly all dark grey (concrete), a little brown at the far edge: it is a roof square
        dark = self.tile([(0, 1, 0, 1, (14, 14, 14)), (0, 1, 0.9, 1, (120, 80, 50))])
        pieces, roof = split_tile(dark, (0,))
        self.assertEqual([edge for edge, _ in pieces], [0])              # the strip along the open edge stands up
        self.assertIsNotNone(roof)
        from roof_fringe import _grid
        painted, u, v, diamond = _grid(dark)
        kept = ((roof[..., 3] > 0) & diamond).sum() / diamond.sum()
        self.assertGreater(kept, 1 - (SLAB_STRIP + RIM) - 0.15)         # only the strip is gone, the rest is flat roof
        self.assertGreater(kept, 10 * LEFT_ROOF)
        self.assertFalse(((roof[..., 3] > 0) & diamond & (v < SLAB_STRIP)).any())

    def test_the_edge_check_sees_a_flat_slab_without_the_exporters_classifier(self):
        from roof_edge_check import flat_slab
        from floor_sidecar import CELL_OUTER_SIZE
        from roof_fringe import unproject_cell
        whole = self.tile([(0, 1, 0, 1, (120, 80, 50)), (0, 1, 0, 0.4, (14, 14, 14))])
        self.assertEqual(CELL_OUTER_SIZE, unproject_cell(whole).shape[0])
        self.assertEqual(flat_slab(unproject_cell(whole), (0, 1)), [0])
        self.assertEqual(flat_slab(unproject_cell(self.tile([(0, 1, 0, 1, (120, 80, 50))])), (0, 1, 2, 3)), [])

    def test_a_flat_cell_keeps_no_dark_ragged_wall_top_whether_or_not_a_band_stands(self):
        from floor_sidecar import CELL_MARGIN
        shingle = (120, 80, 50)
        cell = np.zeros((100, 100, 4), np.uint8)
        cell[CELL_MARGIN:94, CELL_MARGIN:94] = (*shingle, 255)
        self.assertTrue((tidy_cell(cell, (0, 1)) == cell).all())          # plain shingle keeps its whole art
        ragged = cell.copy()
        ragged[6:40, 6:94] = 0                                            # the cut: clear space along the top
        for x in range(10, 90, 8):                                        # dark fingers stick up from the roof's body
            ragged[20:40, x:x + 3] = (12, 12, 12, 255)
        tidy = tidy_cell(ragged, (0,))
        dark = (tidy[..., 3] > 0) & (tidy[..., :3].astype(float).mean(axis=2) < 40)
        self.assertFalse(dark.any())                                      # no finger is left
        self.assertTrue((tidy[60:90, 20:80, 3] > 0).all())                # the roof's body stays
        grey = cell.copy()
        grey[6:40, 6:94] = (14, 14, 14, 255)                              # a grey slab along the open edge, no hole at all
        self.assertFalse((tidy_cell(grey, (0,))[10:30, 10:90, 3] > 0).any())
        self.assertTrue((tidy_cell(grey, (1,))[10:30, 10:90, 3] > 0).all())  # not on an edge that is not open

    def test_the_edge_check_counts_dark_ragged_texels_of_any_hue_by_shape_alone(self):
        shingle = (120, 80, 50)
        cell = np.zeros((100, 100, 4), np.uint8)
        cell[6:94, 6:94] = (*shingle, 255)
        self.assertEqual(int(roof_edge_check.ragged_thin(cell, [0, 1, 2, 3]).sum()), 0)
        for colour in ((12, 12, 12), (40, 40, 40), (45, 30, 22)):          # black, grey and dark brown fingers
            cell = np.zeros((100, 100, 4), np.uint8)
            cell[50:94, 6:94] = (*shingle, 255)
            for x in range(10, 90, 10):
                cell[20:50, x:x + 3] = (*colour, 255)
            self.assertGreater(int(roof_edge_check.ragged_thin(cell, [0]).sum()), 100, colour)
            self.assertEqual(int(roof_edge_check.ragged_thin(tidy_cell(cell, (0,)), [0]).sum()), 0, colour)
        dither = np.zeros((100, 100, 4), np.uint8)                          # a checkerboard shading is no wall top
        dither[50:94, 6:94] = (*shingle, 255)
        for y in range(20, 50):
            for x in range(10, 90):
                if (x + y) % 2:
                    dither[y, x] = (12, 12, 12, 255)
        self.assertEqual(int(roof_edge_check.ragged_thin(dither, [0]).sum()), 0)
        tidied = tidy_cell(dither, (0,))                                    # tidying keeps the dither: its clear texels are no hole
        shading = np.zeros(dither.shape[:2], bool)
        shading[30:50, 20:80] = dither[30:50, 20:80, 3] > 0
        self.assertGreater(int(shading.sum()), 500)
        self.assertTrue((tidied[..., 3][shading] > 0).all())

    def test_an_all_wall_top_square_is_roofed_up_to_its_band_and_clear_beyond_it(self):
        shingle, grey = (120, 80, 50), (14, 14, 14)
        # a tile that is all grey wall top: a thin strip along its v = 0 edge, rebar above it
        top = self.tile([(0, 1, 0, 0.12, grey), (0.2, 0.25, 0, 0.3, grey), (0.6, 0.65, 0, 0.3, grey)])
        plain = self.tile([(0, 1, 0, 1, shingle)])
        # row 1 is all wall top (tile 7, open edge 0); rows 2 and 3 are plain roof, the donor's
        roof = {101: 7, 102: 7, 103: 7, 201: 8, 202: 8, 203: 8, 301: 8, 302: 8, 303: 8}
        with TemporaryDirectory() as temp:
            png = Path(temp) / "roof_fringe.png"
            # the wall's outer face stands 0.3 into the squares of row 1 (outside is the low side of v)
            entries, patches = write_fringe_art(
                png, roof, lambda tile: top if tile == 7 else plain,
                lambda edge, plane, start, count: (plane + 0.3, plane + 0.4, 1.88, float(start), float(start + count), []))
            sheet = np.asarray(Image.open(png).convert("RGBA"))
            cells = {index: sheet[y:y + 100, x:x + 100] for index, x, y in patches}
            t = (np.arange(100) + 0.5 - 6) / 88
            v, u = np.meshgrid(t, t, indexing="ij")
            for index in (101, 102, 103):
                self.assertIn(index, cells)
                face = [entry[8] for entry in entries if index in roof_edge_check.run_squares(entry) and entry[0] < 2][0]
                self.assertAlmostEqual(face - 1, 0.3, places=2)
                alpha = cells[index][..., 3] > 0
                core = (u > 0.1) & (u < 0.9)
                self.assertTrue(alpha[core & (v > 0.33) & (v < 0.9)].all())       # roof right up to the band's plane
                self.assertFalse(alpha[(v < 0.27) & core].any())                  # nothing beyond it
            lanes, spills, *_ = roof_edge_check.lane_stats(entries, [], set(roof), {i: (x, y) for i, x, y in patches}, sheet)
            self.assertEqual((lanes, spills), (0, 0))

    def test_a_square_a_band_crosses_restores_no_dark_wall_top_flat(self):
        shingle, black = (120, 80, 50), (12, 12, 12)
        # a square whose art is a body with black fingers on its open edge, whole enough for the classifier to call it a roof
        art = self.tile([(0, 1, 0.3, 1, shingle)])
        ys, xs = np.mgrid[0:36, 0:80]
        u, v = donor_proj.delta_to_ground(xs + 0.5 - 48, ys + 0.5)
        for k in range(8):
            art[(u >= 0.1 * k + 0.03) & (u < 0.1 * k + 0.07) & (v >= 0.02) & (v < 0.3)] = (*black, 255)
        plain = self.tile([(0, 1, 0, 1, shingle)])
        with TemporaryDirectory() as temp:
            roof = {101: 7, 102: 8, 103: 8, 201: 8, 202: 8, 203: 8}
            entries, patches = write_fringe_art(
                Path(temp) / "roof_fringe.png", roof, lambda tile: art if tile == 7 else plain,
                lambda edge, plane, start, count: (plane - 0.2, plane + 0.1, 1.88, float(start), float(start + count), []))
            sheet = np.asarray(Image.open(Path(temp) / "roof_fringe.png").convert("RGBA"))
            for index, x, y in patches:
                if index == 101:
                    flat = sheet[y:y + 100, x:x + 100]
                    self.assertEqual(int(roof_edge_check.ragged_thin(flat, [0, 1, 2, 3]).sum()), 0)
                if index in (201, 202):
                    self.assertTrue((sheet[y + 20:y + 80, x + 20:x + 80, 3] > 0).all())  # plain squares keep full art

    def test_outward_is_the_side_with_fewer_roof_squares_beyond_the_wall(self):
        roof = {r * 100 + c: 1 for r in range(10, 20) for c in range(10, 14)}  # a roof of rows 10..19
        self.assertEqual(outward(roof, 0, 9.9, 10.1, 10, 4), -1.0)    # roof beyond the high side only: outside is low
        self.assertEqual(outward(roof, 0, 19.9, 20.1, 10, 4), 1.0)
        self.assertEqual(outward({}, 0, 9.9, 10.1, 10, 4), -1.0)      # a tie goes to the edge's own side
        self.assertEqual(outward({}, 1, 9.9, 10.1, 10, 4), 1.0)

    def test_corner_ends_meet_on_each_others_faces(self):
        art = np.zeros((36, 80, 4), np.uint8)
        runs = [(0, 10, 10, [(1010, art)] * 2), (2, 10, 10, [(1010, art)] * 2)]
        bodies = [(9.8, 10.1, 1.88, 9.0, 13.0, []), (9.8, 10.1, 1.88, 9.0, 13.0, [])]
        placed = resolve_runs(runs, bodies, [-1.0, -1.0], 1.88)
        self.assertEqual([place[0] for place in placed], [9.8, 9.8])  # the outer (low) faces
        self.assertEqual([place[2] for place in placed], [9.8, 9.8])  # each starts on the other's face
        self.assertEqual([place[3] for place in placed], [12.0, 12.0])
        # a wall that ends before the run starts is no wall under it: the band stands on its tile line
        placed = resolve_runs(runs[:1], [(9.8, 10.1, 1.88, 5.0, 8.0, [])], [-1.0], 1.88)
        self.assertEqual(placed[0], [10.0, 1.88, 10.0, 12.0])

    def test_a_corner_snap_never_empties_or_reverses_a_span(self):
        art = np.zeros((36, 80, 4), np.uint8)
        # a one-square run at 10 whose wall covers [10, 10.25], and a band across it with its face at 10.4
        runs = [(0, 5, 10, [(510, art)]), (2, 10, 5, [(510, art)] * 2)]
        bodies = [(4.8, 5.1, 1.88, 10.0, 10.25, []), (10.4, 10.7, 1.88, 4.0, 8.0, [])]
        placed = resolve_runs(runs, bodies, [-1.0, 1.0], 1.88)
        for place in placed:
            self.assertGreater(place[3], place[2])
        self.assertEqual(placed[0][2:], [10.0, 10.7])  # it runs on to the band across it: the corner closes

    def test_check_measures_band_distance_and_ignores_small_blobs(self):
        slab = type("Slab", (), {"axis": 0, "plane": 9.8, "side": 1.0, "thick": 0.3, "lo": 0.0, "hi": 20.0,
                                 "band": lambda self: (9.8, 10.1)})()
        flush = (0, 10, 10, 2, 0, 0, 1, 1, 9.8, 1.88, 10.0, 12.0)
        inset = (0, 10, 12, 2, 0, 0, 1, 1, 10.1, 1.88, 12.0, 14.0)
        footprint = {r * 100 + c for r in range(10, 20) for c in range(10, 16)}
        stats = roof_edge_check.band_stats([flush, inset], [slab], footprint)
        self.assertAlmostEqual(stats["off_face_max"], 0.3, places=3)
        self.assertEqual((stats["gap_max"], stats["overshoot_max"]), (0.0, 0.0))
        cell = np.zeros((100, 100, 4), np.uint8)
        cell[6:94, 6:94] = (120, 80, 50, 255)
        cell[40:50, 40:50] = (10, 10, 10, 255)  # a grey blob in the middle of a whole roof, no hole beside it
        self.assertEqual(int(roof_edge_check.ragged_dark(cell, [0]).sum()), 0)


class WallSidecarTests(unittest.TestCase):
    @staticmethod
    def sample_scene():
        projection = json.loads(json.dumps(donor_proj.as_json()))
        hpx = projection["hpx"]
        return {
            "format": 6,
            "map": "kladwtwn",
            "elevation": 0,
            "pages": [{"image": "sprites0.png", "size": [100, 100]}],
            "proj": projection,
            "sprites": [[0, 10, 20, 10, 20, 0, 0], [0, 30, 40, 10, 20, 0, 0]],
            "walls": [[0, 1.0, 2.0, 3.0, 2.0, 0.0, 2.0, 0, 1,
                       2.0 - 10.0 / hpx, 0.25, 1]],
            "trims": [],
            "doors": [[0, 5.0, 6.0, 7.0, 6.0, 0.0, 1.0, 46, 400]],
        }

    def test_tent_skins_only_replace_fitted_sheets_in_flight(self):
        scene = self.sample_scene()
        scene.update(doors=[], hiddenWalls=[0])
        # A genuine opening separates the two front strips. The back
        # supplies the second extent needed to fit the eaves.
        def side(x, end, y):
            return [0, [0, 1, 0], [x, y, 0.0, end, y, 0.0, end, y, 1.0, x, y, 1.0], 0]

        near = [0, 0, 0, [side(1, 2, 5), side(3, 4, 5), side(1, 4, 1)]]
        far = [0, 0, 0, []]
        objects = [None, SimpleNamespace(tile=1, fid=3 << 24)]
        raw = decode_wall_sidecar(encode_wall_sidecar(scene, map_objects=objects))["batches"]
        fitted = decode_wall_sidecar(encode_wall_sidecar(
            scene, map_objects=objects, tent_rows={0}, tent_skins=[(10, 10, near, far)]))["batches"]
        self.assertEqual([v for b in raw if not b["fly_only"] for v in b["vertices"]],
                         [v for b in fitted if not b["fly_only"] for v in b["vertices"]])
        skin = [v for b in fitted if b["fly_only"] for v in b["vertices"]]
        self.assertEqual(len(skin), 18)
        self.assertAlmostEqual(max(v[1] for v in skin), 76 / scene["proj"]["hpx"], places=5)
        top = {(round(v[0] + 50, 2), round(v[2] + 50, 2)) for v in skin if v[1] > 0}
        self.assertIn((10.24, 9.86), top)
        self.assertIn((13.7, 13.84), top)

    def test_tent_far_wall_has_lining_behind_the_inside_picture(self):
        scene = self.sample_scene()
        proj = walls3d.Projection(scene["proj"])

        def panel(z, direction, dim=0):
            return [dim, [0, direction, 0], [1, z, 0.0, 4, z, 0, 4, z, 1, 1, z, 1], 0]

        # fp.tents puts a second picture just inside the far wall.
        # Its transparent areas must reveal the reversed hide underneath.
        near = [0, 0, 0, [panel(1, -1), panel(1, 1, 0.55), panel(5, 1)]]
        far = [1, 0, 0, [panel(1.01, 1)]]
        fly = walls3d._Batches()
        walls3d._tent_skins(fly, proj, scene["sprites"], [(100, 100)], [(1, 1, near, far)])

        # At the top of the wall, sample through the two sprites. Only
        # sprite zero (the opaque hide) has atlas u below 0.2.
        hits = []
        for tri in np.reshape(fly[0], (-1, 3, walls3d.FLOATS)):
            xyz = tri[:, :3] + [50, 0, 50]
            if xyz[0, 2] > 2:
                continue
            weights = np.linalg.solve(np.vstack((xyz[:, :2].T, np.ones(3))), [2.5, 74.5 / proj.hpx, 1])
            if min(weights) >= 0:
                inward = np.cross(xyz[1] - xyz[0], xyz[2] - xyz[0])[2] < 0
                hits.append((inward, weights @ tri[:, 3] < 0.2, weights @ xyz[:, 2]))
        self.assertCountEqual([(inside, hide) for inside, hide, _ in hits],
                              [(False, True), (True, True), (True, False)])
        self.assertGreater(next(z for _, hide, z in hits if not hide), max(z for _, hide, z in hits if hide))

    def test_flat_wall_needs_a_matching_end_and_must_leave_doors_open(self):
        builder = export.SceneBuilder.__new__(export.SceneBuilder)
        builder.gf = SimpleNamespace(protos={1: SimpleNamespace(flags_ext=0x08000000)},
                                     palette=SimpleNamespace(glow_tile=None))
        obj = SimpleNamespace(obj_type=3, flags=8, tile=20001, pid=1, x=0, y=0, rotation=0)
        y, x = np.indices((106, 16))
        mask = (y + x // 4 >= 4) & (y + x // 4 < 104)
        rgba = np.full((106, 16, 4), 255, np.uint8)
        rgba[..., 3] *= mask
        frm = SimpleNamespace(frame_count=1, rgba=lambda *_: rgba)
        sprite = mask, 0, -100
        builder.art_of = lambda *_: ((0, 0, 0), sprite)
        builder.decal_info, builder.card_info = [(obj, frm, 0, 0)], []
        builder.fly_decals, builder.forced_boards, builder.hidden = set(), set(), []
        builder.fly_walls, builder.fly_sprites, builder.sprites = [], set(), []
        builder.serial, builder.sprite = {id(obj): 0}, lambda image: 0
        builder.cuts = []
        builder.restore_panels()
        self.assertFalse(builder.fly_walls)
        edge, = builder.faces_of(obj, (), sprite, export.walls.classify(*sprite, 0x08000000)[2], True, "wall", 0)
        neighbour = edge.part(-16, 0)
        neighbour.obj = SimpleNamespace(tile=obj.tile + 1)
        edge.kind = "door"
        builder.cuts = [SimpleNamespace(face=neighbour, thick=.27, zc=1.88), SimpleNamespace(face=edge)]
        builder.restore_panels()
        self.assertFalse(builder.fly_decals)
        builder.cuts.pop()
        builder.restore_panels()
        self.assertEqual(builder.fly_decals, {0})
        panel, = builder.fly_walls
        self.assertEqual(panel[9:11], [1.88, .27])
        scene = self.sample_scene()
        scene.update(walls=[], doors=[], decals=[[0, 0, 0, 0, 0]], flyDecals=[0])
        obj.fid = 0x3000000
        payload = encode_wall_sidecar(scene, map_objects=[obj], fly_walls=[panel])
        batches = decode_wall_sidecar(payload)["batches"]
        self.assertTrue(batches and all(b["fly_only"] for b in batches))
        self.assertEqual(baked_objects(scene, [obj])[0][2], BAKED_FLY_SKIP)

    def test_glass_sheet_stays_live_on_its_plane_without_an_opaque_duplicate(self):
        scene = self.sample_scene()
        scene["doors"] = []
        scene["walls"].append([1, 3, 2.03, 1, 2.03, .7, 1.6, 0, 0, 1.6, 0, -1])
        objects = [SimpleNamespace(tile=1200, fid=fid, flags=0x20020010) for fid in (0x2000001, 0x3000001)]

        def static_objects():
            return decode_wall_sidecar(encode_wall_sidecar(scene, map_objects=objects))["objects"]

        self.assertEqual(static_objects(), [(1200, objects[1].fid)])
        pane, frame = baked_objects(scene, objects)
        self.assertEqual(pane[2:5], (BAKED_FLY_PLANE | BAKED_NOCAST, -47, -47.97))
        self.assertAlmostEqual(pane[5], np.pi)
        self.assertEqual(frame[2], BAKED_SKIP)
        objects[0].flags = 0x20000010
        self.assertEqual(len(static_objects()), 2)
        self.assertEqual(baked_objects(scene, objects)[0][2], BAKED_SKIP)

    def test_facade_window_replaces_a_card_only_on_its_own_wall_in_flight(self):
        scene = self.sample_scene()
        scene["doors"] = []
        tile = 18867
        u, v = donor_proj.px_to_ground(*donor_proj.hex_px(tile))
        scene["walls"] = [[0, u + 1, v, u - 1, v, 0, 1.88, 0, 0, 1.88, .4, -1]]
        scene["boards"] = [[1, u, v, 0, 0, 1]]
        scene["sprites"][1][5:] = [-5, -60]
        objects = [SimpleNamespace(tile=tile, fid=i) for i in range(2)]
        names = ["adb1008.frm", "vcwind03.frm"]
        art = {1: (names[1], 1)}

        def render():
            data = encode_wall_sidecar(scene, map_objects=objects, facade_art=art, art_name=names.__getitem__)
            return [vtx for batch in decode_wall_sidecar(data)["batches"] if batch["fly_only"]
                    for vtx in batch["vertices"] if vtx[8] == 1]

        objects[0].tile += 1
        self.assertEqual(render(), [])
        self.assertEqual(len(baked_objects(scene, objects)), 1)
        objects[0].tile = tile
        names[0] = "sign.frm"
        self.assertEqual(render(), [])
        self.assertNotIn("flyBoards", scene)
        names[0] = "adb1008.frm"
        vertices = render()
        self.assertEqual(len(vertices), 6)
        self.assertTrue(all(0 < q[2] + 50 - v < .01 and 0 < q[1] < 1.88 for q in vertices))
        self.assertEqual(baked_objects(scene, objects)[1][2], BAKED_FLY_SKIP)

    def test_facade_window_moves_past_the_cut_edge_to_a_supported_plane(self):
        # A raised strip overlaps the start of a longer, recessed wall.
        rows = [[0, 2., 3., 0., 3., 0., 2., 0, 0, 2., .4],
                [0, 2., 2.7, .2, 2.7, 0., 2., 0, 1, 2., .4]]
        corners = walls3d._Corners()
        corners.keep[0] = (.8, 1.)
        slabs = walls3d._slabs(rows, set(), (1, 1))
        fronts = walls3d._facade_fronts(slabs, rows, corners)
        window = (0, [(x, 3.004, z, 0, 0) for x, z in ((.25, 0), (1., 0), (1., 1), (.25, 1))], False)
        self.assertIsNone(walls3d._fit_porthole(window, 0, {(0, 3.): fronts[0, 3.]}))
        _, vertices, _ = walls3d._fit_porthole(window, 0, fronts)
        self.assertAlmostEqual(min(v[0] for v in vertices), .4)
        self.assertAlmostEqual(max(v[0] for v in vertices), 1.15)
        self.assertTrue(all(abs(v[1] - 2.704) < 1e-6 for v in vertices))

    def test_facade_corner_requires_a_positive_run_on_each_side_of_its_fold(self):
        rows = [[0, 2., 3., 0., 3., 0., 2., 0, 0, 2., .4],
                [0, 2., 1., 2., 3., 0., 2., 0, 1, 2., .4]]
        slabs = walls3d._slabs(rows, set(), (1, 1))
        corners = walls3d._Corners()
        corners.keep[1] = (.8, 1.)
        fronts = walls3d._facade_fronts(slabs, rows, corners)

        def fold():
            return walls3d._facade_corner((0, 0, 0, 68, 90), (2., 3.), 5, slabs, rows, fronts, {0, 1})

        faces, _, _ = fold()
        self.assertAlmostEqual(min(v[1] for v in faces[1][1]), 2.6)
        self.assertAlmostEqual(max(v[1] for v in faces[1][1]), 3.004)
        for spans in ([], [[3., 4.]], [[3.005, 4.]], [[1., 2.8]]):
            fronts[1, 2.] = spans
            self.assertIsNone(fold())

    def test_facade_corner_fill_avoids_the_door_opening_only_under_trim(self):
        image = np.ones((30, 40, 4), dtype=np.uint8) * 255
        image[3:, 9:32, 3] = 0
        sprites = [[0, 0, 0, 40, 30, 0, 0]]
        rows = [[0, 1., 3., 0., 3., 0., 2., 0, 0, 2., .4, -1]]
        slab = walls3d._slabs(rows, set(), (1, 1))[0]

        def strip(backing):
            with mock.patch.object(walls3d, "_polygon") as draw:
                walls3d._corner_fill({}, None, sprites, [(40, 30)], 15, (40, 40),
                                     rows, [0], slab, 1., 2., False, [image], backing=backing)
            a, b = draw.call_args.args[4][:2]
            return image[:, a[3]:b[3], 3]

        self.assertFalse(strip(False).all())
        self.assertTrue(strip(True).all())

    def test_facade_grille_folds_on_both_wall_ends_and_keeps_game_panel(self):
        scene = self.sample_scene()
        scene["doors"] = []
        tile = 15723
        u, v = donor_proj.px_to_ground(*donor_proj.hex_px(tile))
        scene["pages"][0]["size"] = [256, 256]
        scene["sprites"] = [[0, 0, 0, 60, 124, 0, 0], [0, 64, 0, 34, 121, -19, -105]]
        scene["walls"] = [
            [0, u + 1.2, v + .68, u, v + .68, .4, 2.83, 0, 0, 2.83, .06, -1],
            [0, u - .4, v - 4, u - .4, v - .93, 0, 1.72, 0, 1, 1.31, .4, -1],
            [1, u + .86, v + .70, u + .16, v + .70, .19, 2.5, 0, 2, 2.5, 0, -1],
        ]
        objects = [SimpleNamespace(tile=tile, fid=i) for i in range(3)]
        names = ["adb1018.frm", "adb1030.frm", "vccorn06.frm"]

        def render(art):
            data = encode_wall_sidecar(scene, map_objects=objects, facade_art=art, art_name=names.__getitem__)
            return decode_wall_sidecar(data)["batches"]

        def game(batches):
            return sorted(q for batch in batches if not batch["fly_only"] for q in batch["vertices"])

        before = render(None)
        # No second wall or an incompatible replacement frame must keep even the
        # high support exactly as it was.
        names[1] = "sign.frm"
        self.assertEqual(before, render({2: (names[2], 1)}))
        names[1] = "adb1030.frm"
        scene["sprites"][1][3] = 10
        self.assertEqual(render(None), render({2: (names[2], 1)}))
        scene["sprites"][1][3] = 34
        after = render({2: (names[2], 1)})
        self.assertEqual(game(before), game(after))
        self.assertEqual(scene["walls"][0][5], .4)
        vertices = [q for batch in after if batch["fly_only"] for q in batch["vertices"] if q[8] == 2]
        self.assertEqual(len(vertices), 12)
        self.assertTrue(all(0 < q[1] < 1.31 for q in vertices))
        xz = {(round(q[0] + 50, 2), round(q[2] + 50, 2)) for q in vertices}
        self.assertEqual(len(xz), 3)
        self.assertAlmostEqual(min(x for x, _ in xz), u - .8, delta=.01)
        self.assertAlmostEqual(max(z for _, z in xz), v + .04, delta=.01)


    def test_open_stock_chain_link_is_upright_only_in_the_free_camera(self):
        scene = self.sample_scene()
        atlas = np.zeros((100, 100, 4), np.uint8)
        atlas[20:40:2, 10:20, 3] = 255
        objects = [SimpleNamespace(tile=0, fid=0), SimpleNamespace(tile=27336, fid=0x0300015c)]

        def batches():
            payload = encode_wall_sidecar(scene, map_objects=objects, atlas=[atlas])
            return decode_wall_sidecar(payload)["batches"]

        def game_faces(rows):
            return sorted(v for b in rows if not b["fly_only"] for v in b["vertices"])

        # Same opacity on a non-fence must not change solid-wall handling.
        objects[1].fid = 0x03000100
        regular = batches()
        objects[1].fid = 0x0300015c
        fence = batches()
        self.assertEqual(game_faces(fence), game_faces(regular))
        fly = [v for b in fence if not b["game_only"] for v in b["vertices"]]
        self.assertEqual(len(fly), 6)
        self.assertEqual({v[2] for v in fly}, {-48.0})
        self.assertEqual({v[1] for v in fly}, {0.0, 2.0})
        self.assertEqual({v[8] for v in fly}, {0.0})

        # A solid replacement of the same art ID must keep its own geometry.
        atlas[20:40, 10:20, 3] = 255
        solid_fence = batches()
        objects[1].fid = 0x03000100
        self.assertEqual(solid_fence, batches())

    def test_a_fixed_fly_rest_is_one_fly_only_plane(self):
        scene = self.sample_scene()
        scene["sprites"][0][5:] = [-5, -20]
        scene["walls"] = []
        scene["trims"] = []
        scene["doors"] = []
        scene["rests"] = [[0, 10.0, 10.0, 0.0, 0.0, 3]]

        batches = decode_wall_sidecar(encode_wall_sidecar(scene))["batches"]
        self.assertEqual(len(batches), 1)
        self.assertTrue(batches[0]["fly_only"])
        self.assertFalse(batches[0]["game_only"])
        self.assertEqual(batches[0]["triangles"], 4)

    @staticmethod
    def hull_scene():
        scene = json.loads(json.dumps(WallSidecarTests.sample_scene()))
        scene["pages"] = [{"image": "sprites0.png", "size": [4096, 4096]}]
        scene["sprites"][0][3:] = [2028, 529, -1014, -529]
        scene["walls"] = []
        scene["trims"] = []
        scene["doors"] = []
        scene["rests"] = [[0, 10.0, 10.0, 0.0, 0.0, 3]]
        return scene

    def test_a_hull_sized_fixed_fly_rest_stands_on_its_water_line(self):
        scene = self.hull_scene()
        water = bytearray(100 * 100)          # row 10 water, its north row land
        for col in range(100):
            water[10 * 100 + col] = 1
        batches = decode_wall_sidecar(encode_wall_sidecar(scene, water=water))["batches"]
        self.assertEqual(len(batches), 1)
        self.assertTrue(batches[0]["fly_only"])
        self.assertEqual(batches[0]["triangles"], 4)
        # The plane stands on the water/land boundary (row 9's south edge),
        # feet on the ground, the whole picture above it. A batch vertex
        # stores u - 50, z, v - 50.
        vs = {round(vertex[2], 6) for vertex in batches[0]["vertices"]}
        self.assertEqual(vs, {-40.0})
        zs = sorted({round(vertex[1], 6) for vertex in batches[0]["vertices"]})
        self.assertEqual(zs[0], 0.0)
        self.assertGreater(zs[1], 0.0)

    def test_a_shore_to_the_west_turns_the_hull_along_v(self):
        scene = self.hull_scene()
        water = bytearray(100 * 100)          # column 10 water, land on both sides
        for row in range(100):
            water[row * 100 + 10] = 1
        batches = decode_wall_sidecar(encode_wall_sidecar(scene, water=water))["batches"]
        self.assertEqual(len(batches), 1)
        # The walk finds the west shore first (it steps west before east);
        # the plane stands on the column 9/10 boundary (tile u 10), along v:
        # a batch vertex stores u - 50.
        us = {round(vertex[0], 6) for vertex in batches[0]["vertices"]}
        self.assertEqual(us, {-40.0})

    def test_water_without_a_water_line_leaves_the_sidecar_unchanged(self):
        scene = self.hull_scene()
        self.assertEqual(encode_wall_sidecar(scene),
                         encode_wall_sidecar(scene, water=bytearray(100 * 100)))

    def test_a_fractional_anchor_uses_the_square_it_lands_in(self):
        scene = self.hull_scene()
        scene["rests"] = [[0, 10.75, 10.75, 0.0, 0.0, 3]]
        water = bytearray(100 * 100)          # row 10 water, its north row land
        for col in range(100):
            water[10 * 100 + col] = 1
        batches = decode_wall_sidecar(encode_wall_sidecar(scene, water=water))["batches"]
        self.assertEqual(len(batches), 1)
        # The containing square (10, 10) decides: the hull stands on row 9's
        # south edge, exactly as an integral anchor there would. Rounding read
        # the neighbour (11, 11) - land - and kept the game-screen plane.
        vs = {round(vertex[2], 6) for vertex in batches[0]["vertices"]}
        self.assertEqual(vs, {-40.0})

    def test_an_anchor_past_the_far_edge_reads_no_water(self):
        scene = self.hull_scene()
        scene["rests"] = [[0, 10.0, 99.75, 0.0, 0.0, 3]]
        rows = [[1] * 100 for _ in range(100)]   # all water, no shore in reach
        # floor(99.75) is the containing row 99: the walk finds no shore and
        # the anchor keeps rest_card's plane. Rounding read water[100] of the
        # row-split grid and raised IndexError before the bounds check.
        self.assertEqual(encode_wall_sidecar(scene, water=rows),
                         encode_wall_sidecar(scene))

    def test_encodes_game_view_front_and_cap_only(self):
        decoded = decode_wall_sidecar(encode_wall_sidecar(self.sample_scene()))
        self.assertEqual(decoded["version"], WALL_VERSION)
        batch = decoded["batches"][0]
        self.assertEqual(batch["page"], 0)
        self.assertEqual(batch["size"], (100, 100))
        vertices = batch["vertices"]

        # First front triangle: donor upright() lower crop, with GL x/z offset.
        for actual, expected in zip(vertices[0], (-49.0, 0.0, -48.0, 0.1, 0.4)):
            self.assertAlmostEqual(actual, expected)
        for actual, expected in zip(vertices[1], (-47.0, 0.0, -48.0, 0.2, 0.4)):
            self.assertAlmostEqual(actual, expected)
        # Then the top: a horizontal face as deep as the wall is thick, cut square
        # at the free ends, and what of the picture is higher as an upright face
        # on the slab's far side. Every point samples the texel the game drew it
        # on and keeps the depth of the front plane that texel lies on.
        scene = self.sample_scene()
        hpx = scene["proj"]["hpx"]
        zc, thick = 2.0 - 10.0 / hpx, 0.25
        proj = Projection(scene["proj"])
        e0, e1 = proj.ground_to_px(1.0, 2.0, zc), proj.ground_to_px(3.0, 2.0, zc)
        slope = (e1[1] - e0[1]) / (e1[0] - e0[0])
        top = vertices[6:]
        self.assertTrue([vertex for vertex in top if abs(vertex[1] - zc) < 1e-5])
        for vertex in top:
            u, z, v = vertex[0] + 50.0, vertex[1], vertex[2] + 50.0
            self.assertTrue(2.0 - thick - 1e-5 <= v <= 2.0 + 1e-5)
            self.assertTrue(zc - 1e-5 <= z <= 2.0 + 1e-5)
            if z > zc + 1e-5:
                self.assertAlmostEqual(v, 2.0 - thick, places=5)
            if v > 2.0 - thick + 1e-5:
                self.assertTrue(1.0 - 1e-5 <= u <= 3.0 + 1e-5)
            qx, qy = proj.ground_to_px(u, v, z)
            column = (qx - e0[0]) * 10 / (e1[0] - e0[0])
            rows = min(e0[1] + slope * (qx - e0[0]) - qy, 10.0)
            self.assertAlmostEqual(vertex[3], (10 + column) / 100, places=4)
            self.assertAlmostEqual(vertex[4], (20 + 10 - rows) / 100, places=4)
            self.assertAlmostEqual(vertex[7], -48.0, places=5)
            self.assertAlmostEqual(vertex[6], zc + rows / hpx, places=5)
        # No back face (sprite 1), slab end or door: the game's camera does not see
        # backs and ends, and the engine draws doors live so they open.
        for vertex in vertices:
            self.assertTrue(0.1 - 1e-6 <= vertex[3] <= 0.2 + 1e-6)

    def test_sheet_backs_follow_their_own_exterior_and_keep_the_front_mask(self):
        scene = self.sample_scene()
        roof = np.zeros((100, 100), "<u2")
        roof[20:24, 20:25] = roof[30:34, 20:25] = 1
        scene["roof"] = base64.b64encode(roof).decode()
        names = ["jas2000.frm", "jas1000.frm", "jcs1000.frm", "jcs3000.frm",
                 "jcw1000.frm", "jcs2001.frm", "jcs1001.frm", "jas1001.frm"]
        objects = [SimpleNamespace(fid=i) for i in range(len(names))]
        atlas = np.zeros((100, 100, 4), np.uint8)
        scene["walls"], scene["sprites"] = [], []
        for i, (x, v) in enumerate([(23, 20), (23 - 1 / 6, 20), (23, 24), (23 - 1 / 6, 24),
                                    (21, 24), (20.5, 34), (24, 24), (23, 22)]):
            scene["sprites"].append([0, i * 8, 0, 8, 12, 0, 0])
            scene["walls"].append([i, x, v, x - 1 / 6, v, 0, 1, 0, i, 1, 0.05, -1])
            atlas[:12, i * 8:i * 8 + 8] = (i, 0, 0, 255)
        scene["hiddenWalls"] = [6]
        atlas[5, 3] = 0
        original = atlas.copy()
        pages, lookup, sprites = walls3d._mirror_back_atlases(scene, [atlas], objects, names.__getitem__)
        self.assertTrue(np.array_equal(original, atlas))
        for i, expected in enumerate([2, 3, 2, 3, 4, 5, 6, 7]):
            page, x, y, w, h, *_ = sprites[lookup[i]]
            back = pages[page - 1][y:y + h, x:x + w]
            self.assertTrue(np.array_equal(back[..., 3], original[:12, i * 8:i * 8 + 8, 3]))
            self.assertTrue(np.all(back[back[..., 3] > 0, 0] == expected))

    def test_house_backs_follow_panel_order_across_openings_and_keep_the_mix(self):
        scene = self.sample_scene()
        roof = np.zeros((100, 100), "<u2")
        roof[20:24, 20:25] = 1
        scene.update(roof=base64.b64encode(roof).decode(), walls=[], sprites=[])
        atlas = np.zeros((100, 100, 4), np.uint8)
        objects = []

        def panel(name, offset, v, colour):
            i = len(objects)
            objects.append(SimpleNamespace(fid=name + ".frm"))
            x = 24 - offset / 48
            scene["sprites"].append([0, i * 8, 0, 8, 12, 0, 0])
            scene["walls"].append([i, x, v, x - 8 / 48, v, 0, 1, 0, i, 1, 0.2, -1])
            atlas[:12, i * 8:i * 8 + 8] = (colour, 0, 0, 255)

        # Three A panels then two B panels. A two-panel return starts
        # at the last A to keep both kinds in their original order.
        for offset in (32, 0, 8, 24, 16):
            panel("nec008" if offset < 24 else "nec011", offset, 24, 1 if offset < 24 else 2)
        atlas[6, :40, 1] = 42  # masonry belt at the height of the adjoining window
        panel("nec098", 32, 20, 3)
        panel("nec150", 8, 20, 4)  # existing window
        panel("nec096", 0, 20, 5)
        panel("nec055", 40, 24, 6)  # emblem
        panel("nec050", 48, 24, 7)  # corner
        panel("nec145", 56, 24, 8)  # painted window
        panel("nec098", 64, 24, 9)  # room lining
        pages, lookup, sprites = walls3d._mirror_back_atlases(scene, [atlas], objects, lambda fid: fid)
        for i, colour in ((7, 1), (6, 4), (5, 2)):
            page, x, y, w, h, *_ = sprites[lookup[i]]
            back = pages[page - 1][y:y + h, x:x + w]
            self.assertTrue(np.all(back[..., 0] == colour))
            if i != 6:
                self.assertEqual(np.flatnonzero(back[:, 0, 1]).tolist(), [6])

    def test_house_backs_prefer_the_same_axis_then_scale_the_other_facade(self):
        scene = self.sample_scene()
        roof = np.zeros((100, 100), "<u2")
        roof[20:24, 20:25] = 1
        scene.update(roof=base64.b64encode(roof).decode(), walls=[], sprites=[])
        atlas = np.zeros((100, 100, 4), np.uint8)
        names = ["ware005", "ware006", "ware009", "ware010", "ware013", "adb0989", "nec096", "ware011"]
        objects = [SimpleNamespace(fid=n + ".frm") for n in names]
        for i, (u, v, vertical) in enumerate([(24, 20, False), (25, 21, True), (24, 24, False),
                                               (23, 24, False), (22, 24, False), (21, 24, False), (21, 20, False),
                                               (20.5, 24, False)]):
            b = (u, v + 8 / 32) if vertical else (u - 8 / 48, v)
            scene["sprites"].append([0, i * 8, 0, 8, 12, 0, 0])
            scene["walls"].append([i, u, v, *b, 0, 1, 0, i, 1, 0.2, -1])
            atlas[:12, i * 8:i * 8 + 8] = (i, 0, 0, 255)
        atlas[:12, 8:16, 1] = np.arange(8)
        atlas[4, 7 * 8 + 4] = 0  # opening within an otherwise intact panel
        scene["walls"][3][5] = 0.8  # fragment on a higher support
        backs = walls3d._house_backs(scene, [atlas], objects, lambda fid: fid)
        self.assertEqual(set(backs), {0})
        self.assertEqual(backs[0][0][0, :, 0].tolist(), [2] * 8)
        scene["hiddenWalls"] = [2]
        strip, start = walls3d._house_backs(scene, [atlas], objects, lambda fid: fid)[0]
        self.assertEqual(start, 0)
        self.assertEqual(strip[0, :, 1].tolist(), [0, 1, 1, 2, 3, 3, 4, 5, 5, 6, 7, 7])
        scene["hiddenWalls"] = [1, 2]
        self.assertFalse(walls3d._house_backs(scene, [atlas], objects, lambda fid: fid))

    def test_house_backs_stop_at_the_nearest_facade_under_a_shared_roof(self):
        scene = self.sample_scene()
        roof = np.zeros((100, 100), "<u2")
        roof[20:26, 20:26] = roof[28:34, 20:26] = 1
        roof[26:28, 20:23] = 1  # a bridge hides part of the nearer street front
        scene.update(roof=base64.b64encode(roof).decode(), walls=[], sprites=[])
        atlas = np.zeros((12, 26 * 48, 4), np.uint8)
        objects = []

        def panel(name, u, v, vertical=False):
            i = len(objects)
            objects.append(SimpleNamespace(fid=f"nec{name:03}.frm"))
            end = (u, v + 1) if vertical else (u - 1, v)
            w = 32 if vertical else 48
            scene["sprites"].append([0, i * 48, 0, w, 12, 0, 0])
            scene["walls"].append([i, u, v, *end, 0, 1, 0, i, 1, 0.2, -1])
            atlas[:, i * 48:i * 48 + w] = (name, 0, 0, 255)

        for j in range(6):
            panel(96, 21 + j, 20)
            panel(103, 20, 20 + j, True)
        # The second house is in line with the first through the bridge.
        panel(30, 23, 34)
        panel(35, 26, 29, True)
        bridge = len(objects)
        for x in range(21, 27):
            panel(52 + x % 2, x, 26)
        for y in range(20, 26):
            panel(60 + y % 3, 26, y, True)
        backs = walls3d._house_backs(scene, [atlas], objects, lambda fid: fid)
        self.assertEqual(set(backs[0][0][0, :, 0]), {52, 53})
        self.assertEqual(set(backs[1][0][0, :, 0]), {60, 61, 62})

        # A stepped facade has no nearer wall across its recessed part.
        scene["hiddenWalls"] = list(range(bridge, bridge + 3))
        backs = walls3d._house_backs(scene, [atlas], objects, lambda fid: fid)
        self.assertEqual(set(backs[0][0][0, :, 0]), {30, 52, 53})

        # A continuous front with only windows exposed still blocks the
        # second house, even when the covered part is all windows too.
        scene["hiddenWalls"] = []
        for covered in (52, 54):
            with self.subTest(under_bridge=covered):
                for i in range(bridge, bridge + 6):
                    name = covered if i < bridge + 3 else 54
                    objects[i].fid = f"nec{name:03}.frm"
                    atlas[:, i * 48:(i + 1) * 48, 0] = name
                backs = walls3d._house_backs(scene, [atlas], objects, lambda fid: fid)
                self.assertEqual(set(backs[0][0][0, :, 0]), {60, 61, 62})

        # Thin siding reaches the roof. A low rail leaves the view open.
        for height, expected in ((walls3d._roof_grid(scene).height, {60, 61, 62}), (1, {30})):
            for row in scene["walls"][bridge:bridge + 6]:
                row[10] = 0.06
                row[6] = row[9] = height
            backs = walls3d._house_backs(scene, [atlas], objects, lambda fid: fid)
            self.assertEqual(set(backs[0][0][0, :, 0]), expected)

    def test_house_backs_do_not_cross_an_alley_beneath_a_connected_roof(self):
        cells = {(x, y) for x in range(10, 20) for y in range(10, 20)
                 if x == 10 or y == 19 or (x != 15 and y not in (15, 16))}
        # The wings share a roof at the left and bottom. Even collinear
        # street fronts belong to separate facades across the vertical lane.
        def edge(x, y):
            return walls3d._house_edge(cells, [0, x + .5, y, x, y])

        _, _, target = edge(13, 10)
        for x, y, expected in ((13, 15, True), (17, 15, False), (13, 20, False)):
            exterior, column, street = edge(x, y)
            self.assertTrue(exterior)
            self.assertEqual(walls3d._same_house(cells, target, street, column), expected)

    def test_back_alpha_mirrors_front_below_cap_and_darkens_only_newly_opaque_texels(self):
        import numpy as np
        import wall_sidecar

        scene = self.sample_scene()
        scene["sprites"] = [[0, 10, 10, 4, 4, 0, 0], [0, 30, 30, 4, 3, 0, 0]]
        scene["walls"] = [[0, 1.0, 2.0, 3.0, 2.0, 0.0, 1.0, 0, 1,
                            1.0 - 1.0 / scene["proj"]["hpx"], 0.25, 1]]
        atlas = np.zeros((100, 100, 4), dtype=np.uint8)
        front_alpha = np.array([[255, 0, 255, 255], [255, 255, 0, 255],
                                [255, 0, 0, 255], [0, 255, 255, 0]], dtype=np.uint8)
        atlas[10:14, 10:14, :3] = 120
        atlas[10:14, 10:14, 3] = front_alpha
        atlas[30:33, 30:34, :3] = (90, 80, 70)
        atlas[30:33, 30:34, 3] = 0
        atlas[30, 30, 3] = 255

        generated_pages, row_sprites, generated_sprites = wall_sidecar._mirror_back_atlases(scene, [atlas])
        page, x, y, width, height, *_ = generated_sprites[row_sprites[0]]
        image = generated_pages[page - 1][y:y + height, x:x + width]
        expected = front_alpha[1:] >= 128
        self.assertEqual(image[..., 3].tolist(), (expected.astype(np.uint8) * 255).tolist())
        self.assertEqual(tuple(image[0, 0, :3]), (90, 80, 70))  # existing opaque back pixel
        self.assertEqual(tuple(image[0, 1, :3]), (24, 24, 24))  # transparent back, opaque front
        self.assertEqual(int(image[1, 2, 3]), 0)  # transparent front stays open
        exported_pages = []
        sidecar = decode_wall_sidecar(encode_wall_sidecar(scene, atlas=[atlas], wall_back_pages=exported_pages))
        self.assertEqual(len(exported_pages), 1)
        front_batch = next(batch for batch in sidecar["batches"] if batch["page"] == 0 and not batch["fly_only"])
        back_batch = next(batch for batch in sidecar["batches"] if batch["page"] == 1 and batch["fly_only"])
        # At the same world endpoint (a, z=0), front and back winding/UVs
        # already reverse together. Both therefore address their local left edge.
        front_a = next(v for v in front_batch["vertices"]
                       if abs(v[0] + 50.0 - 1.0) < 1e-5 and abs(v[1]) < 1e-5)
        back_a = next(v for v in back_batch["vertices"]
                      if abs(v[0] + 50.0 - 1.0) < 1e-5 and abs(v[1]) < 1e-5)
        self.assertAlmostEqual(front_a[3] * 100.0 - 10.0, 0.0, places=4)
        self.assertAlmostEqual(back_a[3] * 2048.0 - x, 0.0, places=4)
        self.assertEqual(int(front_alpha[-1, 0]), 0)
        self.assertEqual(int(image[-1, 0, 3]), 0)  # same world endpoint remains open on both faces

    def test_rejects_invalid_sprite_index_and_bad_page(self):
        scene = self.sample_scene()
        scene["walls"][0][0] = 2
        with self.assertRaisesRegex(ValueError, "outside scene.sprites"):
            encode_wall_sidecar(scene)
        scene = self.sample_scene()
        scene["sprites"][0][0] = 2
        with self.assertRaisesRegex(ValueError, "outside scene.pages"):
            encode_wall_sidecar(scene)

    def test_tables_keep_the_game_drum_and_leave_no_stem_card_in_flight(self):
        scene = self.sample_scene()
        scene.update(walls=[], doors=[], boards=[[0, 10, 10, 1, 0, 0]], hidden=[0],
                     props=[[0, 10, 10, 0, 1, 10, 10, .3, .14, .3, .45, .45, .45]],
                     rests=[[0, 10, 10, 0, .30, 0], [0, 10, 10, .45, 0, 0]],
                     sprites=[[0, 1, 1, 38, 39, -18, -30], [0, 1, 45, 76, 39, -18, -30]])
        profile = table_models.TABLES["tbl2000"]
        fit = table_models.Fit({0: (profile, 1, 10, 10)}, {0}, {0}, {0, 1})
        obj = SimpleNamespace(tile=1234, fid=2 << 24)

        def vertices(tables):
            data = encode_wall_sidecar(scene, map_objects=[obj], tables_fit=tables)
            batches = decode_wall_sidecar(data)["batches"]
            return ([v for b in batches if not b["fly_only"] for v in b["vertices"]],
                    [v for b in batches if not b["game_only"] for v in b["vertices"]])

        game, flight = vertices(fit)
        # Shared sides move to the game-only batch. Preserve each full
        # triangle, including winding, owner, depth and texture coordinates.
        def triangles(rows):
            return sorted(rows[i:i+3] for i in range(0, len(rows), 3))
        self.assertEqual(triangles(game), triangles(vertices(None)[0]))
        self.assertTrue(game and flight)
        self.assertTrue(all(v[8] == 0 and v[4] >= .45 for v in flight))
        self.assertEqual(min(v[1] for v in flight), 0)
        self.assertAlmostEqual(max(v[1] for v in flight) * scene["proj"]["hpx"], 22, places=4)

    def test_table_profiles_stay_in_their_atlas_and_rest_on_the_floor(self):
        proj = Projection(self.sample_scene()["proj"])
        for name, profile in table_models.TABLES.items():
            with self.subTest(name=name):
                w, h = profile.size
                sprite = (0, 13, 17, 2*w, h, -w//2, -h)
                mesh = np.asarray(list(table_models.faces(proj, profile, sprite, 10, 10)))
                self.assertEqual(mesh.shape[1:], (4, 5))
                self.assertTrue(np.isfinite(mesh).all())
                self.assertEqual(mesh[..., 2].min(), 0)
                self.assertTrue(np.all((mesh[..., 3] >= 13.5) & (mesh[..., 3] <= 13+2*w-.5)))
                self.assertTrue(np.all((mesh[..., 4] >= 17.5) & (mesh[..., 4] <= 17+h-.5)))
                self.assertTrue(np.any(np.isclose(mesh[..., 2] * proj.hpx, profile.height)))
                if profile.feet:
                    self.assertEqual(len(mesh[6:10]), 4)
                    self.assertTrue(np.all(mesh[6:10, :2, 2] == 0))
                    index = np.ones((h, w), np.uint8)
                    rgba = np.full((h, w, 4), 255, np.uint8)
                    tex = table_models.material(profile, index, rgba)
                    self.assertEqual(tex.shape, (h, 2*w, 4))
                    self.assertTrue(tex[:, w:, 3].all())
                    for x, y in profile.feet:
                        self.assertTrue(tex[y, x, 3])
                    self.assertFalse(tex[h-2, w//2, 3])

    def test_table_plinth_uses_dark_metal_above_a_separate_bright_foot(self):
        proj = Projection(self.sample_scene()["proj"])
        for name in ("tblmetl2", "tblmetl4", "tblrust2", "tblrust4"):
            with self.subTest(name=name):
                profile = table_models.TABLES[name]
                w, h = profile.size
                sprite = (0, 0, 0, 2*w, h, 0, 0)
                mesh = np.asarray(list(table_models.faces(proj, profile, sprite, 0, 0)))
                # All four frames have dark metal inside the top, black
                # shadow below it and a bright strip near the floor.
                uv = mesh[..., 3:].astype(int) - (w, 0)
                foot, upright = uv[6:12], uv[12:]
                self.assertGreaterEqual(foot[..., 1].min(), 54)
                self.assertTrue(np.all(upright.min(axis=(0, 1)) >= (34, 13)))
                self.assertTrue(np.all(upright.max(axis=(0, 1)) <= (65, 27)))

    def test_table_halves_require_their_exact_seam_and_static_paint(self):
        from fp import props
        objects = [SimpleNamespace(tile=1200+i, fid=i, obj_type=2, flags=0) for i in range(4)]
        frame = SimpleNamespace(frame_count=1, direction_count=1)
        names = ["ltable3.frm", "ltable4.frm", "tbl1000.frm", "tbl2000.frm"]

        positions = [(0, 0, 43, 61), (43, 1, 62, 86), (50, 0, 50, 48), (5, 2, 38, 39)]

        def piece(obj, frm, order, board):
            x, y, w, h = positions[order]
            return props.Piece(obj, np.ones((h, w), np.uint8), np.full((h, w, 4), 255, np.uint8),
                               x, y, order, "table", board=board)

        cards = [(obj, frame, i) for i, obj in enumerate(objects)]
        builder = SimpleNamespace(gf=SimpleNamespace(art=SimpleNamespace(name=names.__getitem__)),
                                  serial={id(obj): i for i, obj in enumerate(objects)}, piece=piece, forms=[],
                                  hidden=[0, 1], props=[], lifts=[[2, 0, 0, .2]], decals=[], prop_members=[(0, 1)],
                                  rest_members={3: (0, 1), 5: (2,)}, card_info=cards, set_boards=set(), panels=[],
                                  things=[], decal_info=[], sprites=[], sprite=lambda *args: 0,
                                  fly_sprites=set(), forced_boards=set(), occupied_tops={3: {23 / donor_proj.HPX}},
                                  anchor=lambda obj: (10, 10))
        fit = table_models.fit(builder)
        self.assertEqual(set(fit.meshes), {0, 3})
        self.assertEqual(fit.members, {0, 1, 3})
        self.assertEqual((fit.props, fit.rests), ({0}, {3}))
        self.assertEqual(builder.forced_boards, {3})
        self.assertAlmostEqual(fit.meshes[3][0].height, 23)
        builder.occupied_tops[3] = {.9}
        cards[1] = objects[1], SimpleNamespace(frame_count=2), 1
        self.assertFalse(table_models.fit(builder).meshes)
        cards[1] = objects[1], frame, 1
        positions[1] = (43, 2, 62, 86)
        self.assertFalse(table_models.fit(builder).meshes)
        positions[1] = (43, 1, 62, 86)
        builder.prop_members = [(0, 1, 2)]
        self.assertFalse(table_models.fit(builder).meshes)

    def test_seat_cards_keep_the_game_view_and_skip_unmatched_frames(self):
        objects = [SimpleNamespace(fid=(2 << 24) + i, tile=1000 + i, obj_type=2,
                                   x=0, y=0, rotation=0) for i in range(6)]
        frame = SimpleNamespace(frame_count=1, direction_count=1, size=lambda: (29, 51),
                                placement=lambda *args: (-13, -45, 29, 51),
                                rgba=lambda palette: np.full((51, 29, 4), 255, np.uint8),
                                frame=lambda: SimpleNamespace(array=lambda: np.ones((51, 29), np.uint8)))
        cards = [(obj, frame, i) for i, obj in enumerate(objects[:5])]
        cards[2] = objects[2], SimpleNamespace(frame_count=2), 2
        cards[3] = objects[3], SimpleNamespace(frame_count=1, direction_count=1, size=lambda: (28, 51)), 3
        gf = SimpleNamespace(art=SimpleNamespace(name=lambda fid: "SS108.FRM"),
                             palette=SimpleNamespace(glow_sprite=None))
        builder = SimpleNamespace(gf=gf, hidden=[1], props=[[0, 0, 0, 1]], lifts=[[4, 0, 0, .4]],
                                  serial={id(obj): n for n, obj in enumerate(objects)},
                                  card_info=cards, set_boards=set(), decal_info=[], panels=[], prop_sheets={},
                                  things=[(objects[5], frame, 5, [])], decals=[[0, 10, 10, 0, 5]],
                                  sprite=lambda *args: 0, anchor=lambda obj: (10, 10),
                                  forced_boards=set(), sprites=[object()], fly_sprites=set())
        export.SceneBuilder.build_seats(builder)
        self.assertFalse(builder.fly_sprites)  # An existing game sprite stays in the same atlas.
        self.assertEqual(set(builder.seats), {0, 1, 5})
        scene = self.sample_scene()
        scene.update(walls=[], doors=[], hidden=[1], flyBoards=list(builder.forced_boards), decals=builder.decals,
                     boards=[[0, 10, 10, 0, 0, n] for n in range(len(cards))])
        original = baked_objects(scene, objects)
        self.assertEqual([r[2] for r in original], [BAKED_FLY_SKIP, BAKED_SKIP, BAKED_FLAT])
        lit = baked_objects(scene, objects, local_light=builder.seats)
        self.assertEqual(decode_baked_sidecar(encode_baked_sidecar(lit)),
                         [(tile, fid, mode | LOCAL_LIGHT, *pos) for tile, fid, mode, *pos in original])
        partial = baked_objects(scene, objects, local_light=[0])
        self.assertEqual(partial[1:], original[1:])

    def test_seat_replaces_only_the_flight_box_and_keeps_its_object(self):
        scene = self.sample_scene()
        scene.update(walls=[], boards=[[0, 10, 10, 1, 0, 0]], hidden=[0],
                     props=[[0, 10, 10, 0, 0, 10, 10, .4, .4, 0, .35, 0, .7]],
                     sprites=[[0, 1, 1, 29, 51, -13, -45], [0, 40, 1, 29, 51, -13, -45]])
        obj = SimpleNamespace(tile=1234, fid=2 << 24)
        def batches(seats):
            return decode_wall_sidecar(encode_wall_sidecar(scene, map_objects=[obj], seats=seats))["batches"]

        old = batches({})
        new = batches({0: (seating.SEATS["ss108"], 1, 10, 10)})
        self.assertEqual([v for b in old if not b["fly_only"] for v in b["vertices"]],
                         [v for b in new if not b["fly_only"] for v in b["vertices"]])
        flight = [v for b in new if not b["game_only"] for v in b["vertices"]]
        self.assertTrue(flight)
        self.assertTrue(all(v[8] == 0 and v[3] >= .40 for v in flight))
        self.assertEqual(min(v[1] for v in flight), 0)
        self.assertGreater(max(v[1] for v in flight), .7)

    def test_pew_stands_in_for_both_the_thin_panel_and_its_original_box(self):
        scene = self.sample_scene()
        scene.update(doors=[], hiddenWalls=[0], sprites=[[0, 0, 0, 57, 57, -18, -31],
                                                       [0, 60, 0, 30, 30, -15, -30]],
                     props=[[1, 2, 2, -1, 0, 2, 2, .5, .5, 0, .3, .5, .3]])
        scene["walls"][0][10] = 0
        obj = SimpleNamespace(tile=1234, fid=2 << 24)
        def vertices(**options):
            result = decode_wall_sidecar(encode_wall_sidecar(scene, map_objects=[None, obj], **options))
            return ([v for b in result["batches"] if not b["fly_only"] for v in b["vertices"]],
                    [v for b in result["batches"] if not b["game_only"] for v in b["vertices"]])
        game, flight = vertices(seats={1: (seating.SEATS["bspew"], 0, 2, 2)}, seat_props={0})
        self.assertEqual(game, vertices()[0])
        self.assertEqual(len(flight), 36 * len(list(seating.parts("pew"))))
        self.assertTrue(all(v[8] == 0 and v[3] < .57 for v in flight))

    def test_seat_rows_fit_the_nearest_neighbour_on_both_axes(self):
        proj = Projection(self.sample_scene()["proj"])
        for name, spacing in (("char05", 32), ("char06", 32), ("pue01", 64),
                              ("necpew1", 64), ("tempsf04", 64)):
            with self.subTest(art=name):
                profile = seating.SEATS[name]
                x, y = profile.floor
                sprite = (0, 0, 0, *profile.size, -x, -y)
                across = 1 if profile.front.endswith("u") else 0
                seats = {}
                for i, at in enumerate((0, spacing, 2 * spacing + 4, 256)):
                    centre = [10, 10]
                    centre[across] += at / 64
                    seats[i] = (profile, 0, *centre)
                layout = list(seating.layout(proj, seats, [sprite]))
                self.assertEqual([r[-1] for r in layout],
                                 [spacing - .5, spacing - .5, spacing + 3.5, seating.SIZES[profile.kind][0]])
                for i, _, _, u, v, width in layout:
                    self.assertEqual((u, v), seats[i][2:])
                    mesh = np.asarray(list(seating.faces(proj, profile, sprite, u, v, width)))
                    self.assertAlmostEqual(np.ptp(mesh[..., across]) * 64, width)
                    self.assertEqual(mesh[..., 2].min(), 0)

    def test_coincident_seats_keep_their_ids_and_clear_each_other(self):
        proj = Projection(self.sample_scene()["proj"])
        seats, sprites = {}, []
        for i, name in enumerate(("ss112", "ss118")):
            profile = seating.SEATS[name]
            x, y = profile.floor
            sprites.append((0, 0, 0, *profile.size, -x, -y))
            seats[i] = (profile, i, 10, 10)
        layout = list(seating.layout(proj, seats, sprites))
        self.assertEqual([r[:3] for r in layout], [(i, *seats[i][:2]) for i in seats])
        self.assertAlmostEqual((layout[0][3] + layout[1][3]) / 2, 10)
        self.assertGreater(abs(layout[0][3] - layout[1][3]) * 64, 21)

    def test_chair_panels_sample_the_original_feet_and_keep_one_back(self):
        proj = Projection(self.sample_scene()["proj"])
        for name, profile in seating.SEATS.items():
            if profile.kind not in seating.CHAIRS:
                continue
            with self.subTest(art=name):
                w, h = profile.size
                faces = list(seating.faces(proj, profile, (0, 9, 10, w, h, 0, 0), 10, 10))
                sides, top, back = faces[:4], faces[4], faces[5]
                self.assertEqual(len(faces), 11 if profile.kind in ("wood", "metal") else 7)
                self.assertEqual(back, faces[6][::-1])
                self.assertEqual(back[0][:3], top[0][:3])
                self.assertEqual(back[1][:3], top[1][:3])
                self.assertGreater(top[0][2], 0)
                self.assertTrue(all(p[2] == top[0][2] for p in top))
                bottom = []
                for i, side in enumerate(sides):
                    self.assertEqual(side[1][:3], sides[(i + 1) % 4][0][:3])
                    self.assertTrue(all(p[2] == 0 for p in side[:2]))
                    self.assertTrue(all(p[2] == top[0][2] for p in side[2:]))
                    bottom.extend((x - 9.5, y - 10.5) for *_, x, y in side[:2])
                self.assertEqual(set(bottom), set(profile.feet))
                base = np.asarray(sides)[:, 0, :2]
                self.assertTrue((np.ptp(base, axis=0) < np.ptp(np.asarray(top)[:, :2], axis=0)).all())

    def test_rear_pedestal_back_meets_seat_after_alpha_cutout(self):
        proj = Projection(self.sample_scene()["proj"])
        # Opaque spans of both FRMs from 19 to 10 pixels above the floor anchor.
        spans = [(2, 26), (2, 26), (3, 27), (4, 26), (4, 25),
                 (5, 23), (6, 19), (7, 17), (8, 15), (8, 12)]
        for name in ("chrb000", "bvs06"):
            with self.subTest(art=name):
                profile = seating.SEATS[name]
                w, h = profile.size
                alpha = np.zeros((h, w), bool)
                for y, (left, right) in enumerate(spans, profile.floor[1] - 19):
                    alpha[y, left:right + 1] = True
                faces = seating.faces(proj, profile, (0, 9, 10, w * 2, h, 0, 0), 10, 10)
                seat, back = np.asarray(next(faces)), np.asarray(next(faces))
                np.testing.assert_array_equal(seat[:2, :3], back[:2, :3])
                for face in (seat, back):
                    uv = np.linspace(face[0, 3:], face[1, 3:], 500)
                    x, y = (uv - (9, 10)).astype(int).T
                    self.assertTrue(alpha[y, x].all())

    def test_all_seats_are_grounded_and_solid_components_are_closed(self):
        proj = Projection(self.sample_scene()["proj"])
        for name, profile in seating.SEATS.items():
            with self.subTest(art=name):
                w, h = profile.size
                if profile.kind in seating.POST_CHAIRS:
                    w *= 2
                faces = list(seating.faces(proj, profile, (0, 0, 0, w, h, 0, 0), 10, 10))
                self.assertTrue(all(0 < tx < w and 0 < ty < h for q in faces for *_, tx, ty in q))
                self.assertEqual(np.asarray(faces)[..., 2].min(), 0)
                if profile.kind in seating.CHAIRS:
                    continue
                if profile.kind in seating.POST_CHAIRS:
                    start = 7 if profile.kind == "swivel" else 3
                    self.assertEqual(faces[1], faces[2][::-1])
                    self.assertTrue(all(tx < w / 2 for q in faces[:start] for *_, tx, _ in q))
                    faces = faces[start:]
                    self.assertTrue(all(tx > w / 2 for q in faces for *_, tx, _ in q))
                boxes = np.asarray(faces).reshape(-1, 6, 4, 5)[..., :3]
                centres = boxes.mean(axis=(1, 2))
                normals = np.cross(boxes[:, :, 1] - boxes[:, :, 0], boxes[:, :, 2] - boxes[:, :, 0])
                self.assertTrue(((normals * (boxes.mean(axis=2) - centres[:, None])).sum(axis=2) > 0).all())
                for box in boxes:
                    # Every corner is shared by three faces.
                    self.assertEqual(np.unique(box.reshape(-1, 3), axis=0, return_counts=True)[1].tolist(), [3] * 8)

    def test_chair_cutouts_preserve_dark_rails_and_remove_detached_shadow_flecks(self):
        rgba = np.zeros((12, 9, 4), np.uint8)
        rgba[7:, 1] = rgba[8, 2:6] = rgba[9, 6] = [7, 6, 8, 255]
        rgba[11, 7] = rgba[11, 4] = [8, 7, 6, 255]
        expected = rgba.copy()
        expected[11, 4] = 0
        clean = seating.material(rgba, "slats", ((1, 11), (7, 11)))
        np.testing.assert_array_equal(clean, expected)
        self.assertEqual(rgba[11, 4, 3], 255)

    def test_seat_material_extends_only_original_colours_and_preserves_the_card(self):
        rgba = np.zeros((7, 8, 4), np.uint8)
        rgba[1, 2] = [30, 70, 20, 255]
        rgba[5, 6] = [15, 30, 80, 255]
        for kind in seating.CHAIRS:
            np.testing.assert_array_equal(seating.material(rgba, kind, ((6, 5),)), rgba)
        opaque = seating.material(rgba, "couch")
        for kind in seating.POST_CHAIRS:
            material = seating.material(rgba, kind)
            np.testing.assert_array_equal(material[:, :8], rgba)
            np.testing.assert_array_equal(material[:, 8:], opaque)
        self.assertTrue((opaque[..., 3] == 255).all())
        np.testing.assert_array_equal(opaque[0, 0], rgba[1, 2])
        np.testing.assert_array_equal(opaque[-1, -1], rgba[5, 6])
        self.assertEqual(np.count_nonzero(rgba[..., 3]), 2)

    def test_furniture_solid_shows_its_sprite_from_the_game_camera(self):
        scene = self.sample_scene()
        scene["walls"] = []
        scene["sprites"].append([0, 40, 40, 50, 50, -25, -40])
        # box: [sprite, u, v, board, round, cu, cv, a, b, z0, z1, wallU, wallV]
        scene["props"] = [[2, 10.0, 10.0, 0, 0, 10.0, 10.1, 0.5, 0.4, 0.0, 0.3, 0.0, 0.6]]
        scene["boards"] = [[2, 10.0, 10.0, 1, 0, 0]]  # [sprite, u, v, stack, name, object]
        decoded = decode_wall_sidecar(encode_wall_sidecar(scene))
        vertices = decoded["batches"][0]["vertices"]
        self.assertGreater(len(vertices), 12)
        p = scene["proj"]
        def px(u, v, z):
            return (p["origin"][0] + u * p["squ"][0] + v * p["sqv"][0],
                    p["origin"][1] + u * p["squ"][1] + v * p["sqv"][1] - p["hpx"] * z)
        # Every vertex shows the sprite pixel it lands on from the game's camera
        # (anchor (u, v), sprite top-left 25 px left and 40 px up of it).
        ax, ay = px(10.0, 10.0, 0.0)
        proj = Projection(p)
        toward = proj.toward
        plane = row_plane(proj, 10.0, 10.0, 1) + 2e-5
        # The far sides (v = 9.9, u = 9.75, up to the top; the headboard above
        # faces the camera) face away from the game's camera and show the near
        # sides' pixels mirrored.
        def far(vertex):
            return (abs(vertex[2] + 50.0 - 9.9) < 1e-4 or abs(vertex[0] + 50.0 - 9.75) < 1e-4) and vertex[1] <= 0.3 + 1e-4
        for vertex in vertices:
            x, y, z, s_, t = vertex[:5]
            sx, sy = px(x + 50.0, z + 50.0, y)
            if far(vertex):
                continue
            self.assertAlmostEqual(s_ * 100.0, 40 + sx - ax + 25, places=3)
            self.assertAlmostEqual(t * 100.0, 40 + sy - ay + 40, places=3)
            # Depth: the card's hex row plane, a hair nearer, along the game's ray.
            dx, dy, dz = (vertex[5 + k] - vertex[k] for k in range(3))
            self.assertAlmostEqual(vertex[7] + 50.0, plane, places=4)
            self.assertAlmostEqual(dx * toward[1] - dz * toward[0], 0.0, places=4)
            self.assertAlmostEqual(dy * toward[1] - dz * toward[2], 0.0, places=4)
        # The near faces face the game's camera (counter-clockwise on its screen,
        # y up); the far sides face away, so it culls them.
        away = 0
        for index in range(0, len(vertices), 3):
            triangle = vertices[index:index + 3]
            a, b, c = (px(v[0] + 50.0, v[2] + 50.0, v[1]) for v in triangle)
            area = (b[0] - a[0]) * (-(c[1] - a[1])) - (c[0] - a[0]) * (-(b[1] - a[1]))
            if all(far(v) for v in triangle):
                self.assertLess(area, 0.0)
                away += 1
            else:
                self.assertGreater(area, 0.0)
        self.assertGreater(away, 0)

        # The rest of its sprite, a card on its axis, takes its card's plane,
        # stack and all, not the hex row's at the axis, a hair nearer than the
        # solid: it shows what the solid does not.
        scene["rests"] = [[2, 10.0, 10.1, 0.0, 0.0, 0]]
        homes = [vertex[7] + 50.0 for batch in decode_wall_sidecar(encode_wall_sidecar(scene))["batches"]
                 for vertex in batch["vertices"]]
        self.assertTrue(any(abs(home - (plane + 2e-5)) < 1e-5 for home in homes))
        self.assertFalse(any(abs(home - row_plane(proj, 10.0, 10.1)) < 1e-5 for home in homes))
        scene["rests"] = []

        # A drum: sixteen sides and a top (the sides away from the camera
        # repeat the facing quarter mirrored, so they are not checked here).
        # It stands for several cards (board -1), so it keeps its own depth.
        scene["props"] = [[2, 20.0, 20.0, -1, 1, 20.0, 20.0, 9.0, 6.0, 0.0, 0.4, 0.0, 0.0]]
        drum = decode_wall_sidecar(encode_wall_sidecar(scene))
        self.assertGreater(drum["triangles"], 16)
        for vertex in drum["batches"][0]["vertices"]:
            self.assertEqual(vertex[5:8], vertex[:3])

    def test_a_back_view_row_points_the_away_faces_at_it_mirrored(self):
        # 124: a row naming a back view (row[17]) sends its away faces to that
        # sprite's page, sampled mirrored about the anchor; without the field
        # they stay on the near sprite's page as they always were.
        scene = self.sample_scene()
        scene["walls"] = []
        scene["pages"].append({"image": "sprites1.png", "size": [100, 100]})
        scene["sprites"].append([0, 40, 40, 50, 50, -25, -40])       # 2: the near view
        scene["sprites"].append([1, 0, 0, 100, 100, -50, -50])       # 3: the back view, the whole page
        scene["props"] = [[2, 10.0, 10.0, 0, 0, 10.0, 10.1, 0.5, 0.4, 0.0, 0.3, 0.0, 0.6,
                           0, 0, 0, [], 3]]
        scene["boards"] = [[2, 10.0, 10.0, 1, 0, 0]]
        decoded = decode_wall_sidecar(encode_wall_sidecar(scene))
        self.assertIn(1, [batch["page"] for batch in decoded["batches"]])
        p = scene["proj"]

        def px(u, v, z):
            return (p["origin"][0] + u * p["squ"][0] + v * p["sqv"][0],
                    p["origin"][1] + u * p["squ"][1] + v * p["sqv"][1] - p["hpx"] * z)

        ax_, ay_ = px(10.0, 10.0, 0.0)
        vertices = next(batch["vertices"] for batch in decoded["batches"] if batch["page"] == 1)
        self.assertEqual(len(vertices), 12)                      # the two away faces, unclipped
        for k, (x, y, z, s_, t, *_) in enumerate(vertices):
            u, v, height = x + 50.0, z + 50.0, y
            # the away faces sample the near faces' points: the v0 face from
            # the v1 face, the u0 face from the u1 face (six vertices each)
            su, sv = (u, 10.3) if k < 6 else (10.25, v)
            sx, sy = px(su, sv, height)
            # the back view is read mirrored: the texel of the mirrored
            # world pixel, in the back sprite's own rect
            self.assertAlmostEqual(s_ * 100.0, 0 + (ax_ - sx) + 50, places=3)
            self.assertAlmostEqual(t * 100.0, 0 + (sy - ay_) + 50, places=3)
        scene["props"][0] = scene["props"][0][:16]                   # no back view field
        decoded = decode_wall_sidecar(encode_wall_sidecar(scene))
        self.assertNotIn(1, [batch["page"] for batch in decoded["batches"]])

    def test_the_fly_camera_gets_a_whole_drum_of_its_own(self):
        # Its near half, for the game's camera alone, shows the sprite's outline
        # stretched round the sides; the fly camera's drum repeats the front.
        scene = self.sample_scene()
        scene["walls"] = []
        scene["pages"][0]["size"] = [400, 400]
        scene["sprites"].append([0, 100, 100, 200, 200, -100, -150])
        scene["props"] = [[2, 10.0, 10.0, 0, 1, 10.0, 10.0, 18.0, 8.0, 0.0, 0.5, 0.0, 0.0]]
        scene["boards"] = [[2, 10.0, 10.0, 0, 0, 0]]
        batches = decode_wall_sidecar(encode_wall_sidecar(scene))["batches"]
        self.assertEqual(sorted((b["fly_only"], b["game_only"]) for b in batches),
                         [(False, False), (False, True), (True, False)])
        game = next(b for b in batches if b["game_only"])["triangles"]
        fly = next(b for b in batches if b["fly_only"])["triangles"]
        self.assertEqual(fly, 2 * game)

    def test_drum_body_is_as_wide_as_its_rim(self):
        # A drum on its card's depth shows the near half of its body: on the game's
        # screen the body spans the rim's width (a burning barrel's rim stood out).
        scene = self.sample_scene()
        scene["walls"] = []
        scene["pages"][0]["size"] = [400, 400]
        scene["sprites"].append([0, 100, 100, 200, 200, -100, -150])
        scene["props"] = [[2, 10.0, 10.0, 0, 1, 10.0, 10.0, 18.0, 8.0, 0.0, 0.5, 0.0, 0.0]]
        scene["boards"] = [[2, 10.0, 10.0, 0, 0, 0]]
        p = scene["proj"]
        def screen_x(vertex):
            u, v = vertex[0] + 50.0, vertex[2] + 50.0
            return p["origin"][0] + u * p["squ"][0] + v * p["sqv"][0]
        # What the game's camera draws: every batch but the fly camera's own.
        vertices = [vertex for batch in decode_wall_sidecar(encode_wall_sidecar(scene))["batches"]
                    if not batch["fly_only"] for vertex in batch["vertices"]]
        body = [screen_x(v) for v in vertices if v[1] < 0.25]
        rim = [screen_x(v) for v in vertices]
        self.assertAlmostEqual(min(body), min(rim), places=3)
        self.assertAlmostEqual(max(body), max(rim), places=3)
        self.assertAlmostEqual(max(rim) - min(rim), 2 * 18.0, places=3)

    def test_a_fly_drum_is_sliced_at_the_walls_it_crosses(self):
        # A fly-only drum annotated with a wall plane (scene.keep_apart, 120)
        # keeps its size and ends flat at the plane: the fly mesh loses the part
        # past it and keeps the rest whole. The game's faces are not drawn anyway.
        scene = self.sample_scene()
        scene["walls"] = []
        scene["pages"][0]["size"] = [400, 400]
        scene["sprites"].append([0, 100, 100, 200, 200, -100, -150])
        scene["props"] = [[2, 10.0, 10.0, 0, 1, 10.0, 10.0, 18.0, 8.0, 0.0, 0.5, 0.0, 0.0,
                           0, 0, 1, [[0, 10.0, 1]]]]
        scene["boards"] = [[2, 10.0, 10.0, 0, 0, 0]]
        decoded = decode_wall_sidecar(encode_wall_sidecar(scene))
        fly = [v for b in decoded["batches"] if b["fly_only"] for v in b["vertices"]]
        self.assertTrue(fly)
        us = [v[0] + 50.0 for v in fly]         # the sidecar vertices are ground minus (50, 50)
        self.assertGreaterEqual(min(us), 10.0 - 1e-4)
        # The kept side reaches as far as the whole drum did.
        whole = [2, 10.0, 10.0, 0, 1, 10.0, 10.0, 18.0, 8.0, 0.0, 0.5, 0.0, 0.0, 0, 0, 1]
        scene["props"] = [whole]
        whole_us = [v[0] + 50.0 for b in decode_wall_sidecar(encode_wall_sidecar(scene))["batches"]
                    if b["fly_only"] for v in b["vertices"]]
        self.assertLess(min(whole_us), 10.0)    # the drum did cross the plane
        self.assertAlmostEqual(max(us), max(whole_us), places=3)

    def test_faces_name_the_map_object_they_show(self):
        from types import SimpleNamespace
        scene = self.sample_scene()
        thin = [1, 4.0, 2.0, 5.0, 2.0, 0.0, 1.0, 0, 0, 1.0, 0.0, -1]
        scene["walls"].append(thin)
        objects = [SimpleNamespace(tile=20100, fid=0x3000010), SimpleNamespace(tile=20102, fid=0x3000011)]
        decoded = decode_wall_sidecar(encode_wall_sidecar(scene, map_objects=objects))
        self.assertEqual(decoded["objects"], [(20102, 0x3000011), (20100, 0x3000010)])
        owners = {vertex[8] for vertex in decoded["batches"][0]["vertices"]}
        self.assertEqual(owners, {0.0, 1.0})
        # Without the map's objects no face names one.
        plain = decode_wall_sidecar(encode_wall_sidecar(self.sample_scene()))
        self.assertEqual(plain["objects"], [])
        self.assertEqual({vertex[8] for vertex in plain["batches"][0]["vertices"]}, {-1.0})

    def test_wall_tops_meet_where_a_wall_goes_on(self):
        from wall_sidecar import _continuations
        row = lambda ua, ub, thick=0.25: [0, ua, 2.0, ub, 2.0, 0.0, 2.0, 0, 1, 1.8, thick, -1]
        across = [0, 3.0, 2.0, 3.0, 4.0, 0.0, 2.0, 0, 1, 1.8, 0.25, -1]
        ends = _continuations([row(1.0, 3.0), row(3.0, 5.0), across, row(5.0, 6.0, 0.0)])
        self.assertEqual(ends[0], (False, True))
        self.assertEqual(ends[1], (True, False))   # a thin wall does not go on a thick one
        self.assertEqual(ends[2], (False, False))  # nor does one across it
        self.assertNotIn(3, ends)

    def test_a_corner_closes_for_the_free_camera_only(self):
        from unittest import mock
        import wall_sidecar
        # An L: the wall along u runs 0.4 past the far face of the one along v
        # (u 3.0), which stops 0.5 short of the first's front (v 2.0). Both
        # fronts face out of the corner: each runs to the other's front, the
        # backs and tops stop at the other's back; nothing ends in between.
        along_u = [0, 1.0, 2.0, 3.4, 2.0, 0.0, 2.0, 0, 1, 1.8, 0.25, -1]
        along_v = [1, 3.0, 0.0, 3.0, 1.5, 0.0, 2.0, 0, 1, 1.8, 0.25, -1]
        corners = wall_sidecar._corner_fits([along_u, along_v], set(), (0.49, 0.74, 0.46))
        self.assertAlmostEqual(corners.keep[0][1], 2.0 / 2.4)  # the front to u 3.0
        self.assertAlmostEqual(corners.back_keep[0][1], 1.75 / 2.4)  # the back and top to u 2.75
        self.assertAlmostEqual(corners.top_keep[0][1], 1.75 / 2.4)
        self.assertEqual([(round(s0, 3), round(s1, 3), back) for _, _, s0, s1, back in corners.fills],
                         [(1.5, 2.0, False), (1.5, 1.75, True)])
        self.assertEqual(len(corners.caps), 3)  # each end's, and the square's
        self.assertEqual(len(corners.moved), 2)
        # What the game's camera draws is the same triangles as without the pass.
        scene = self.sample_scene()
        scene["walls"] = [along_u, along_v]
        def game(data):
            return sorted(tuple(round(n, 5) for n in vertex) for batch in data["batches"] if not batch["fly_only"]
                          for vertex in batch["vertices"])
        with mock.patch.object(wall_sidecar, "_corner_fits", return_value=wall_sidecar._Corners()):
            plain = decode_wall_sidecar(encode_wall_sidecar(scene))
        closed = decode_wall_sidecar(encode_wall_sidecar(scene))
        self.assertEqual(game(closed), game(plain))
        fly = lambda data: sum(batch["triangles"] for batch in data["batches"] if batch["fly_only"])
        self.assertGreater(fly(closed), fly(plain))

    def test_a_wall_ending_above_the_floor_gets_a_foot_for_the_free_camera(self):
        # Task 081: a picture whose clear bottom rows were trimmed ends 0.12
        # over the floor; its front and back run down to it in the fly
        # batches, in one picture row; the game's camera keeps what it had.
        scene = self.sample_scene()
        scene["walls"] = [[0, 1.0, 2.0, 3.0, 2.0, 0.12, 2.0, 0, 1, 1.8, 0.25, -1]]
        decoded = decode_wall_sidecar(encode_wall_sidecar(scene))
        fly = [v for batch in decoded["batches"] if batch["fly_only"] for v in batch["vertices"]]
        game = [v for batch in decoded["batches"] if not batch["fly_only"] for v in batch["vertices"]]
        self.assertAlmostEqual(min(v[1] for v in game), 0.12)
        feet = [v for v in fly if v[1] < 0.12 - 1e-6]
        self.assertEqual(len(feet), 2 * 3)  # the front's and the back's lower edge
        self.assertTrue(all(abs(v[1]) < 1e-6 for v in feet))
        page_h = scene["pages"][0]["size"][1]
        self.assertLess(max(v[4] for v in feet) - min(v[4] for v in feet), 1.0 / page_h)  # one picture row
        scene["walls"][0][5] = 0.6  # a row this high stands on something else
        decoded = decode_wall_sidecar(encode_wall_sidecar(scene))
        self.assertFalse([v for batch in decoded["batches"] for v in batch["vertices"] if v[1] < 0.6 - 1e-6])

    def test_a_wall_over_a_roof_is_cut_at_the_roof_for_the_free_camera_only(self):
        import wall_sidecar
        # Task 081: a wall face 2.5 high from u 1 to 3 at v 2.5; only square
        # (2, 2) has a roof. The game's camera keeps both triangles whole; the
        # free camera keeps all of it but the part over that square, its rim
        # included, above the roof height.
        off, height = wall_sidecar.GL_MAP_OFFSET, 1.88
        opaque, clear = [[255] * 100] * 100, [[0] * 100] * 100  # the roof cell's texels, rim included
        corner = lambda u, y: (u - off, y, 2.5 - off, u - 1.0, y, u, y, 2.5, 0.0)
        a, b, c, d = corner(1.0, 0.0), corner(3.0, 0.0), corner(3.0, 2.5), corner(1.0, 2.5)
        shared = {0: [n for vertex in (a, b, c, a, c, d) for n in vertex]}
        game, fly = {}, {}
        wall_sidecar._cut_by_roofs(shared, wall_sidecar._Roofs(height, {(2, 2): (0, 0)}, opaque), game, fly)
        self.assertEqual(shared, {})
        self.assertEqual(len(game[0]), 6 * wall_sidecar.FLOATS)
        points = [fly[0][i:i + wall_sidecar.FLOATS] for i in range(0, len(fly[0]), wall_sidecar.FLOATS)]
        rim = wall_sidecar.ROOF_RIM
        self.assertFalse([p for p in points if p[1] > height + 0.01 and p[0] + off > 2.0 - rim + 1e-6])
        self.assertTrue([p for p in points if p[1] > 2.4 and p[0] + off < 2.0 - rim])
        self.assertTrue(all(abs(p[3] - (p[0] + off - 1.0)) < 1e-6 for p in points))  # values follow the cut
        area = sum(abs((q[0] - p[0]) * (r[1] - p[1]) - (r[0] - p[0]) * (q[1] - p[1])) / 2
                   for p, q, r in zip(points[0::3], points[1::3], points[2::3]))
        self.assertAlmostEqual(area, 2 * 2.5 - (1 + rim) * (2.5 - height - wall_sidecar.ROOF_SLACK), places=4)
        # a wall in the rim, just off the square, is under the roof the engine
        # draws where the rim's texels are opaque, and stays where they are clear
        near = lambda v, y: (1.97 - off, y, v - off, v, y, 1.97, y, v, 0.0)
        a, b, c, d = near(2.2, 0.0), near(2.8, 0.0), near(2.8, 2.5), near(2.2, 2.5)
        for tiles, cut in ((opaque, True), (clear, False)):
            shared = {0: [n for vertex in (a, b, c, a, c, d) for n in vertex]}
            wall_sidecar._cut_by_roofs(shared, wall_sidecar._Roofs(height, {(2, 2): (0, 0)}, tiles))
            self.assertEqual(not [v for v in shared[0][1::wall_sidecar.FLOATS] if v > height + 0.01], cut)
        # a wall lying on a square's edge is cut, not doubled
        edge = lambda u, y: (u - off, y, 2.0 - off, u - 1.0, y, u, y, 2.0, 0.0)
        a, b, c, d = edge(1.0, 0.0), edge(3.0, 0.0), edge(3.0, 2.5), edge(1.0, 2.5)
        shared = {0: [n for vertex in (a, b, c, a, c, d) for n in vertex]}
        wall_sidecar._cut_by_roofs(shared, wall_sidecar._Roofs(height, {(2, 2): (0, 0)}, clear))
        points = [shared[0][i:i + wall_sidecar.FLOATS] for i in range(0, len(shared[0]), wall_sidecar.FLOATS)]
        area = sum(abs((q[0] - p[0]) * (r[1] - p[1]) - (r[0] - p[0]) * (q[1] - p[1])) / 2
                   for p, q, r in zip(points[0::3], points[1::3], points[2::3]))
        self.assertAlmostEqual(area, 2 * 2.5 - (2.5 - height - wall_sidecar.ROOF_SLACK), places=4)

    def test_a_corner_picture_running_out_past_the_crossing_still_makes_a_corner(self):
        import wall_sidecar
        # Task 081: the wall along v ends in a corner picture (v 1.5 .. 2.8)
        # that runs 0.8 past the other wall's front, out of reach: still an
        # L, and the picture is the corner piece the free camera folds, no
        # fin standing out into the street.
        along_u = [0, 1.0, 2.0, 3.0, 2.0, 0.0, 2.0, 0, 1, 1.8, 0.25, -1]
        along_v = [1, 3.0, 0.0, 3.0, 1.5, 0.0, 2.0, 0, 1, 1.8, 0.25, -1]
        piece = [2, 3.0, 1.5, 3.0, 2.8, 0.0, 2.0, 0, 1, 1.8, 0.25, -1]
        corners = wall_sidecar._corner_fits([along_u, along_v, piece], set(), (0.49, 0.74, 0.46),
                                            lambda index: 16, (48.0, 32.0))
        self.assertIn(2, corners.pieces)

    def test_a_corner_block_takes_a_wide_picture_not_the_end_strip(self):
        import wall_sidecar
        # The wall along v ends in a 2-column strip short of the corner: the
        # faces that fill the shortfall take the 16-column row behind it, not
        # the strip stretched into stripes.
        along_u = [0, 1.0, 2.0, 3.4, 2.0, 0.0, 2.0, 0, 1, 1.8, 0.25, -1]
        along_v = [1, 3.0, 0.0, 3.0, 1.45, 0.0, 2.0, 0, 1, 1.8, 0.25, -1]
        strip = [2, 3.0, 1.45, 3.0, 1.5, 0.0, 2.0, 0, 1, 1.8, 0.25, -1]
        walls = [along_u, along_v, strip]
        width = lambda index: (16, 16, 2)[index]
        corners = wall_sidecar._corner_fits(walls, set(), (0.49, 0.74, 0.46), width, (48.0, 32.0))
        self.assertEqual([pool for _, pool, _, _, _ in corners.fills], [[1], [1]])

    @staticmethod
    def decor_corner():
        """An L whose wall along u ends in a corner piece (u 2.6 .. 3.4) that
        runs into the square where the walls cross: walls, sprites (16 x 60
        pictures side by side), projection, corners."""
        import wall_sidecar
        proj = Projection(donor_proj.as_json())
        walls = [[0, 1.0, 2.0, 2.6, 2.0, 0.0, 2.0, 0, 1, 1.8, 0.25, -1],
                 [1, 2.6, 2.0, 3.4, 2.0, 0.0, 2.0, 0, 1, 1.8, 0.25, -1],
                 [2, 3.0, 0.0, 3.0, 1.5, 0.0, 2.0, 0, 1, 1.8, 0.25, -1]]
        sprites = [[0, 20 * index, 0, 16, 60, 0, 0] for index in range(3)]
        corners = wall_sidecar._corner_fits(walls, set(), proj.toward, lambda index: 16, (48.0, 32.0))
        return walls, sprites, proj, corners

    def test_a_decor_corner_folds_onto_both_fronts_seen_as_the_game_draws_it(self):
        from unittest import mock
        import wall_sidecar
        walls, sprites, proj, corners = self.decor_corner()
        self.assertEqual(list(corners.pieces), [1])
        slab, out, twin, twin_out, start, cut = corners.pieces[1]
        self.assertAlmostEqual(start, 2.6)
        self.assertAlmostEqual(cut, 3.0)
        faces = []
        with mock.patch.object(wall_sidecar, "_polygon", lambda batches, proj, page, size, corners: faces.append(corners)):
            wall_sidecar._corner_decor(None, proj, sprites, [[100, 100]], proj.toward, walls[1], slab, out, twin, twin_out)
        self.assertGreater(len(faces), 1)
        lift = wall_sidecar.DECOR_LIFT
        x, y, w, h = sprites[1][1:5]
        e0 = proj.ground_to_px(2.6, 2.0, 0.0)
        e1 = proj.ground_to_px(3.4, 2.0, 0.0)
        spans = []
        for face in faces:
            for u, v, z, tx, ty in face:
                # On a front: the u wall's (v 2.0) up to the corner's edge, or
                # the v wall's (u 3.0) up to it, a hair out of the face.
                on_u = abs(v - (2.0 + lift)) < 1e-6 and u <= 3.0 + lift + 1e-6
                on_v = abs(u - (3.0 + lift)) < 1e-6 and v <= 2.0 + lift + 1e-6
                self.assertTrue(on_u or on_v, (u, v))
                # The game's camera sees the texel where the game drew it.
                column, rows = tx - x, h - (ty - y)
                sx, sy = proj.ground_to_px(u, v, z)
                self.assertAlmostEqual(sx, e0[0] + (e1[0] - e0[0]) * column / w, places=4)
                self.assertAlmostEqual(sy, e0[1] + (e1[1] - e0[1]) * column / w - rows, places=4)
            spans.append((min(tx for *_, tx, _ in face) - x, max(tx for *_, tx, _ in face) - x))
        # Every column of the picture lands somewhere: no gap opens in it.
        reach = 0.0
        for lo, hi in sorted(spans):
            self.assertLessEqual(lo, reach + 1e-6)
            reach = max(reach, hi)
        self.assertAlmostEqual(reach, w)

    def test_a_corner_piece_is_cut_at_the_corner_line_and_the_past_stretch_takes_the_other_face(self):
        from unittest import mock
        import wall_sidecar
        walls, sprites, proj, corners = self.decor_corner()
        _, out, _, _, _, cut = corners.pieces[1]
        quads = []
        with mock.patch.object(wall_sidecar, "_quad",
                               lambda batches, page, size, cs: quads.append([list(c) for c in cs])):
            wall_sidecar._wall_front(wall_sidecar._Batches(), proj, sprites, [[100, 100]], walls[1],
                                     proj.toward[:2], (False, False), corner=(cut, out, proj.toward))
        # The picture splits at the corner line (u 3.0): the face's own
        # stretch keeps no depth points, the stretch past it takes the plane
        # of the wall it continues there, its vertices staying where they were.
        self.assertEqual(len(quads), 2, [q[0][:3] for q in quads])
        for quad, past in zip(quads, (False, True)):
            for corner in quad:
                du, dv, dz = corner[5:8] or (0.0, 0.0, 0.0)
                if past:
                    self.assertAlmostEqual(corner[0] + du, 3.0, places=4)
                    self.assertTrue(2.99 <= corner[0] <= 3.41, corner[:3])
                else:
                    self.assertAlmostEqual(du + dv + dz, 0.0, places=6)

    def test_a_painted_post_rehomes_only_the_terminal_half_to_its_crossing_wall(self):
        import numpy as np
        import wall_sidecar

        atlas = np.zeros((24, 32, 4), dtype=np.uint8)
        atlas[5:15, 0:8, 3] = 255  # horizontal rail in the donor picture
        atlas[:, 8:15, 3] = 255  # opaque post at the end of that picture
        atlas[5:15, 16:24, 3] = 255  # perpendicular face carries rails, not a second post mask
        sprites = [[0, 0, 0, 16, 24, 0, 0], [0, 16, 0, 16, 24, 0, 0]]
        walls = [
            [0, 1.0, 2.0, 0.67, 2.0, 0.0, 1.0, 0, 5, 1.0, 0.06, -1],
            [1, 0.67, 2.0, 0.67, 3.0, 0.0, 1.0, 0, 5, 1.0, 0.06, -1],
            [1, 0.67, 2.0, 0.67, 3.0, 0.0, 1.0, 0, 6, 1.0, 0.06, -1],
        ]

        homes = wall_sidecar._corner_post_homes(walls, sprites, [atlas], [0.49, 0.74, 0.46])

        self.assertEqual(list(homes), [0])
        split, to_end, home = homes[0][0]
        self.assertAlmostEqual(split, 11.5 / 16.0)
        self.assertTrue(to_end)
        self.assertEqual(home[:2], (0, 0.67))

    def test_a_post_home_splits_the_wall_surface_at_the_painted_axis(self):
        from unittest import mock
        import wall_sidecar

        proj = Projection(donor_proj.as_json())
        row = [0, 1.0, 2.0, 2.0, 2.0, 0.0, 1.0, 0, 0, 1.0, 0.06, -1]
        calls = []
        with mock.patch.object(wall_sidecar, "_upright",
                               lambda *args, **kwargs: calls.append((args[-1], kwargs.get("plane_home")))):
            wall_sidecar._wall_front(wall_sidecar._Batches(), proj, [[0, 0, 0, 16, 24, 0, 0]],
                                     [[100, 100]], row, proj.toward[:2], (False, False),
                                     post_homes=[(0.5, True, (0, 1.0, proj.toward))])

        self.assertEqual([part for part, _ in calls], [(0.0, 0.5), (0.5, 1.0)])
        self.assertIsNone(calls[0][1])
        self.assertEqual(calls[1][1][:2], (0, 1.0))

    def test_a_thin_fence_row_across_the_other_line_is_cut_at_it(self):
        import wall_sidecar
        # A fence along u ends at a fence along v; the rows of it whose span
        # crosses the other fence's plane are cut there (096), the fence
        # along v is not.
        along_v = [0, 2.0, 2.1, 2.0, 3.0, 0, 0.84, 0, 1, 0.0, 0.06, -1]
        along_u = [1, 2.2, 2.05, 1.0, 2.05, 0, 0.8, 0, 1, 0.0, 0.06, -1]
        sliver = [2, 2.03, 2.05, 1.97, 2.05, 0, 0.84, 0, 1, 0.0, 0.06, -1]
        corners = wall_sidecar._corner_fits([along_v, along_u, sliver], set(), (0.49, 0.74, 0.46),
                                            lambda index: 16, (48.0, 32.0))
        self.assertEqual(corners.thin_cuts, {1: (2.0, 1), 2: (2.0, 1)})

    def test_only_a_dull_corner_piece_unlike_its_wall_counts_as_decor(self):
        import numpy as np
        import wall_sidecar
        walls, sprites, proj, corners = self.decor_corner()
        hpx = donor_proj.as_json()["hpx"]
        def decor(piece):
            atlas = np.full((100, 100, 4), 255, np.uint8)
            atlas[:, :, :3] = 120  # plain gray walls
            atlas[:60, 20:36, :3] = piece
            return wall_sidecar._decor_pieces([atlas], sprites, hpx, walls, corners)
        self.assertEqual(decor((120, 120, 120)), [])  # the plain wall turning the corner
        self.assertEqual(decor((70, 70, 70)), [1])  # a darker pilaster
        self.assertEqual(decor((150, 80, 60)), [])  # bricks: the wall's own material
        stripes = np.full((60, 16, 3), 120, np.uint8)
        stripes[:, ::2] = 40
        self.assertEqual(decor(stripes), [1])  # same shade, but a pattern the wall lacks
        self.assertEqual(wall_sidecar._decor_pieces(None, sprites, hpx, walls, corners), [])

    def test_a_front_up_to_decor_repeats_its_last_columns(self):
        from unittest import mock
        import wall_sidecar
        walls, sprites, proj, corners = self.decor_corner()
        hpx = donor_proj.as_json()["hpx"]
        slab, pool, s0, s1, back = next(fill for fill in corners.fills if fill[0] is corners.pieces[1][0]
                                        and not fill[4])
        faces = []
        with mock.patch.object(wall_sidecar, "_polygon", lambda batches, proj, page, size, corners, away=False:
                               faces.append(corners)):
            wall_sidecar._corner_fill(None, proj, sprites, [[100, 100]], hpx, (48.0, 32.0), walls, pool, slab,
                                      s0, s1, back, None, True)
        # 0.4 + seam + edge along u at 48 columns a unit: one whole run of
        # the row's last 16 columns (its b end at u 2.6 shows column 16), then
        # the start of the next.
        self.assertEqual(len(faces), 2)
        first, second = ([tx for _, _, _, tx, _ in face] for face in faces)
        self.assertAlmostEqual(first[0], 0)
        self.assertAlmostEqual(first[1], 16)
        self.assertAlmostEqual(second[0], 0)
        self.assertLess(second[1], 16)
        self.assertAlmostEqual(faces[0][1][0], faces[1][0][0])  # the runs meet

    def test_a_corner_core_stands_in_solid_walls_only(self):
        import numpy as np
        # The L of the test above gets an opaque core inside the corner for
        # the free camera; a clear mesh (half its texels clear) gets none.
        scene = self.sample_scene()
        scene["walls"] = [[0, 1.0, 2.0, 3.4, 2.0, 0.0, 2.0, 0, 1, 1.8, 0.25, -1],
                          [1, 3.0, 0.0, 3.0, 1.5, 0.0, 2.0, 0, 1, 1.8, 0.25, -1]]
        solid = np.full((100, 100, 4), 255, np.uint8)
        mesh = solid.copy()
        mesh[::2, :, 3] = 0
        fly = lambda atlas: sum(batch["triangles"] for batch in decode_wall_sidecar(
            encode_wall_sidecar(scene, atlas=None if atlas is None else [atlas]))["batches"] if batch["fly_only"])
        self.assertGreater(fly(solid), fly(mesh))
        self.assertEqual(fly(None), fly(solid))  # without the atlas every wall counts as solid
        # A lower wall gets no fin: the core's arm in it stays below its top.
        # (The corner's cap piece stands a hair above the top by design, and a
        # clear mesh takes no cap at all: no column of its band stays opaque.)
        scene["walls"][1][6], scene["walls"][1][9] = 0.9, 0.8
        vertices = lambda atlas: {tuple(round(n, 4) for n in v[:3]) for batch in decode_wall_sidecar(
            encode_wall_sidecar(scene, atlas=[atlas]))["batches"] if batch["fly_only"] for v in batch["vertices"]}
        arm = [z for x, z, y in vertices(solid) - vertices(mesh) if y + 50.0 < 1.7 and z < 0.8 + 0.002]
        self.assertTrue(arm)
        self.assertLessEqual(max(arm), 0.8)

    def test_first_person_surfaces_are_for_the_fly_camera_only(self):
        # Backs and trims go into fly-only batches: what the game's camera
        # draws stays the same.
        scene = self.sample_scene()
        scene["walls"][0].extend([1, 1])
        scene["trims"] = [[0, 1.0, 2.0, 3.0, 2.0, 0.0, 1.0, 0, 0, 1, 1]]
        decoded = decode_wall_sidecar(encode_wall_sidecar(scene))
        plain = decode_wall_sidecar(encode_wall_sidecar(self.sample_scene()))
        def game(batches):
            return [batch for batch in batches if not batch["fly_only"]]
        self.assertEqual(game(decoded["batches"]), game(plain["batches"]))
        fly = [batch for batch in decoded["batches"] if batch["fly_only"]]
        self.assertTrue(fly)
        # The trim: two triangles between its ground points, rows 0..1 of its sprite.
        trim = [v for batch in fly for v in batch["vertices"] if abs(v[2] + 50.0 - 2.0) < 1e-6 and v[0] + 50.0 in (1.0, 3.0)]
        self.assertGreaterEqual(len(trim), 6)

    def test_binary_corruption_is_rejected(self):
        payload = encode_wall_sidecar(self.sample_scene())
        self.assertEqual(payload[:4], WALL_MAGIC)
        bad_version = bytearray(payload)
        struct.pack_into("<H", bad_version, 4, WALL_VERSION + 1)
        with self.assertRaisesRegex(ValueError, "magic/version"):
            decode_wall_sidecar(bad_version)
        with self.assertRaisesRegex(ValueError, "truncated"):
            decode_wall_sidecar(payload[:-1])
        bad_count = bytearray(payload)
        struct.pack_into("<I", bad_count, 16, 999)
        with self.assertRaisesRegex(ValueError, "triangle count mismatch"):
            decode_wall_sidecar(bad_count)
        bad_page = bytearray(payload)
        struct.pack_into("<I", bad_page, WALL_HEADER.size, 1)
        with self.assertRaisesRegex(ValueError, "page batch"):
            decode_wall_sidecar(bad_page)
        bad_uv = bytearray(payload)
        vertex_offset = WALL_HEADER.size + BATCH.size + 12
        struct.pack_into("<f", bad_uv, vertex_offset, float("nan"))
        with self.assertRaisesRegex(ValueError, "non-finite"):
            decode_wall_sidecar(bad_uv)

    def test_a_scene_without_walls_has_no_batches(self):
        scene = self.sample_scene()
        scene["sprites"], scene["walls"], scene["props"], scene["rests"] = [], [], [], []
        data = decode_wall_sidecar(encode_wall_sidecar(scene))
        self.assertEqual((data["triangles"], data["batches"]), (0, []))

    def test_rejects_other_map_and_out_of_atlas_uv(self):
        scene = self.sample_scene()
        scene["map"] = "../arroyo"
        with self.assertRaisesRegex(ValueError, "one map elevation"):
            encode_wall_sidecar(scene)
        scene = self.sample_scene()
        scene["sprites"][0][1] = 95
        with self.assertRaisesRegex(ValueError, "outside its atlas"):
            encode_wall_sidecar(scene)


class BakedSidecarTests(unittest.TestCase):
    class MapObject:
        def __init__(self, tile, fid):
            self.tile, self.fid = tile, fid

    def sample(self):
        objects = [self.MapObject(100, 0x03000010), self.MapObject(205, 0x02000007),
                   self.MapObject(300, 0x02000099), self.MapObject(400, 0x00000036),
                   self.MapObject(500, 0x00000011)]
        scene = {
            "walls": [[0, 0, 0, 0, 0, 0, 0, 5, 1], [0, 0, 0, 0, 0, 0, 0, 5, 1], [0, 0, 0, 0, 0, 0, 0, 5, 0]],
            # boards: [sprite, u, v, stack, name, object]
            "boards": [[0, 1, 1, 0, 0, 2], [0, 1, 1, 0, 0, 3], [0, 1, 1, 0, 0, 4]],
            "hidden": [0, 1],
            "props": [[0, 1, 1, 0], [0, 1, 1, 1]],
            "lifts": [[2, 0.25, -0.5, 0.75]],
            "forms": [],
        }
        return scene, objects

    def test_grouped_table_on_a_form_map_keeps_its_cards_only_in_the_game(self):
        scene, objects = self.sample()
        scene.update(forms=[[1]], props=[[0, 1, 1, -1]])
        before = baked_objects(scene, objects)
        after = baked_objects(scene, objects, flight_parts={2, 3}, local_light={2})
        self.assertEqual([row for row in after if row[0] not in (300, 400)], before)
        self.assertEqual([row[2] for row in after if row[0] in (300, 400)],
                         [BAKED_FLY_SKIP | LOCAL_LIGHT, BAKED_FLY_SKIP])
        scene["forms"] = []
        self.assertEqual(baked_objects(scene, objects, flight_parts={2, 3}), baked_objects(scene, objects))

    def test_walls_and_solids_are_skipped_and_things_on_them_lifted(self):
        scene, objects = self.sample()
        entries = baked_objects(scene, objects)
        self.assertEqual(entries, [(100, 0x03000010, BAKED_SKIP, 0.0, 0.0, 0.0),
                                   (205, 0x02000007, BAKED_SKIP, 0.0, 0.0, 0.0),
                                   (300, 0x02000099, BAKED_SKIP, 0.0, 0.0, 0.0),
                                   (400, 0x00000036, BAKED_SKIP, 0.0, 0.0, 0.0),
                                   (500, 0x00000011, BAKED_LIFT, 0.25, -0.5, 0.75)])
        payload = encode_baked_sidecar(entries)
        self.assertEqual(payload[:4], BAKED_MAGIC)
        self.assertEqual(len(payload), BAKED_HEADER.size + 5 * BAKED_ENTRY.size)
        self.assertEqual(decode_baked_sidecar(payload), entries)

    def test_things_the_donor_lays_flat_are_flat_but_not_critters(self):
        scene, objects = self.sample()
        objects += [self.MapObject(600, 0x02000020), self.MapObject(700, 0x01000030), self.MapObject(800, 0x00000040)]
        # decals: [sprite, u, v, name, object]; a wall's object stays skipped.
        scene["decals"] = [[0, 1, 1, 0, 5], [0, 1, 1, 0, 6], [0, 1, 1, 0, 7], [0, 1, 1, 0, 0]]
        entries = baked_objects(scene, objects)
        self.assertIn((600, 0x02000020, BAKED_FLAT, 0.0, 0.0, 0.0), entries)
        self.assertIn((800, 0x00000040, BAKED_FLAT, 0.0, 0.0, 0.0), entries)
        self.assertNotIn(700, [entry[0] for entry in entries])
        self.assertIn((100, 0x03000010, BAKED_SKIP, 0.0, 0.0, 0.0), entries)
        self.assertEqual(decode_baked_sidecar(encode_baked_sidecar(entries)), entries)

    def test_a_flat_part_in_a_composite_is_skipped_only_in_flight(self):
        scene, objects = self.sample()
        objects.append(self.MapObject(600, 0x02000020))
        scene["decals"] = [[0, 1, 1, 0, 5]]
        scene["flyDecals"] = [0]
        entries = baked_objects(scene, objects)
        self.assertIn((600, 0x02000020, BAKED_FLY_SKIP, 0.0, 0.0, 0.0), entries)

    def test_doors_lie_on_their_wall_and_low_cards_lie_flat_in_flight(self):
        scene, objects = self.sample()
        objects += [self.MapObject(600, 0x02000020), self.MapObject(700, 0x02000030), self.MapObject(800, 0x02000040)]
        scene["sprites"] = [[0, 0, 0, 30, 15], [0, 0, 0, 20, 40]]  # page, x, y, w, h: low, tall
        scene["boards"] += [[0, 1, 1, 0, 0, 5], [1, 1, 1, 0, 0, 6]]
        # doors: [sprite, ua, va, ub, vb, z0, z1, name, object]; GL x, z = u, v less 50
        scene["doors"] = [[0, 51.0, 52.0, 51.0, 54.0, 0.0, 1.0, 0, 7]]
        entries = baked_objects(scene, objects)
        self.assertIn((600, 0x02000020, BAKED_FLY_FLAT, 0.0, 0.0, 0.0), entries)
        self.assertNotIn(700, [entry[0] for entry in entries])
        door = next(entry for entry in entries if entry[0] == 800)
        self.assertEqual(door[2:5], (BAKED_PLANE, 1.0, 2.0))
        self.assertAlmostEqual(door[5], 1.5707963, places=6)
        self.assertIn((500, 0x00000011, BAKED_LIFT, 0.25, -0.5, 0.75), entries)
        decoded = decode_baked_sidecar(encode_baked_sidecar(entries))
        self.assertEqual([entry[:3] for entry in decoded], [entry[:3] for entry in entries])

    def test_a_solid_by_name_hides_its_card_only_in_flight(self):
        scene, objects = self.sample()
        scene["props"][0] = [0, 1, 1, 0] + [0.0] * 10 + [1]  # row[14]: made by name (overrides.json)
        entries = baked_objects(scene, objects)
        self.assertIn((300, 0x02000099, BAKED_FLY_SKIP, 0.0, 0.0, 0.0), entries)
        self.assertIn((400, 0x00000036, BAKED_SKIP, 0.0, 0.0, 0.0), entries)
        self.assertEqual(decode_baked_sidecar(encode_baked_sidecar(entries)), entries)

    def test_railings_join_along_u_only_in_flight_and_leave_decals_alone(self):
        objects = [self.MapObject(tile, 0x02000020) for tile in (17280, 17282, 17284, 17286)]
        scene = {"walls": [], "sprites": [[0, 0, 0, 48, 56, -16, -49]],
                 "boards": [[0, 40 + i, 43, 0, 0, i] for i in range(3)],
                 "decals": [[0, 43, 43, 0, 3]]}
        entries = baked_objects(scene, objects, live_boards={2}, art_name=lambda fid: "SFROAD11.FRM")
        self.assertEqual([row[2:] for row in entries], [
            (BAKED_FLY_PLANE, -10, -6.875, 0), (BAKED_FLY_PLANE, -9, -6.875, 0),
            (BAKED_FLAT, 0, 0, 0)])
        self.assertEqual(decode_baked_sidecar(encode_baked_sidecar(entries)), entries)
        for name in ("fence01.frm", "sfroad12.frm"):
            self.assertEqual(len(baked_objects(scene, objects, art_name=lambda fid: name)), 1)

    def test_a_card_on_the_hand_list_keeps_its_plane(self):
        scene, objects = self.sample()
        objects += [self.MapObject(600, 0x02000020), self.MapObject(700, 0x02000030), self.MapObject(800, 0x03000040)]
        scene["sprites"] = [[0, 0, 0, 30, 15], [0, 0, 0, 20, 40]]  # low, tall
        scene["boards"] += [[1, 1, 1, 0, 0, 5], [1, 1, 1, 0, 0, 6], [1, 1, 1, 0, 0, 7]]
        names = {0x02000020: "NJUNK1.FRM", 0x02000030: "other.frm", 0x03000040: "NJUNK1.FRM"}
        entries = baked_objects(scene, objects, frozenset(), frozenset({"njunk1.frm"}), names.get)
        self.assertIn((600, 0x02000020, BAKED_FIXED_CARD, 0.0, 0.0, 0.0), entries)   # on the list
        self.assertNotIn(700, [entry[0] for entry in entries])                         # not on it
        self.assertNotIn(800, [entry[0] for entry in entries])                         # a wall type
        self.assertNotIn(BAKED_FIXED_CARD, [entry[2] for entry in baked_objects(scene, objects)])
        self.assertEqual(decode_baked_sidecar(encode_baked_sidecar(entries)), entries)

    def test_a_detail_of_a_joined_thing_hides_its_card_in_flight_beside_forms(self):
        scene, objects = self.sample()
        scene["forms"], scene["props"], scene["flyBoards"] = [[0]], [[0, 1, 1, 0]], [1]  # board 1 names no row
        entries = baked_objects(scene, objects)
        self.assertIn((400, 0x00000036, BAKED_FLY_SKIP, 0.0, 0.0, 0.0), entries)

    def test_a_plant_s_object_casts_no_shadow(self):
        scene, objects = self.sample()
        scene["plants"] = [0]  # board 0 is the object at (300, 0x02000099)
        entries = baked_objects(scene, objects)
        self.assertIn((300, 0x02000099, BAKED_SKIP | BAKED_NOCAST, 0.0, 0.0, 0.0), entries)
        self.assertIn((205, 0x02000007, BAKED_SKIP, 0.0, 0.0, 0.0), entries)
        decoded = decode_baked_sidecar(encode_baked_sidecar(entries))
        self.assertIn((300, 0x02000099, BAKED_SKIP | BAKED_NOCAST, 0.0, 0.0, 0.0), decoded)
        scene["plants"] = [9]
        with self.assertRaisesRegex(ValueError, "outside scene.boards"):
            baked_objects(scene, objects)

    def test_an_animated_solid_stays_live(self):
        scene, objects = self.sample()
        entries = baked_objects(scene, objects, live_boards={1})
        self.assertNotIn(400, [entry[0] for entry in entries])
        self.assertIn(300, [entry[0] for entry in entries])

    def test_rejects_unknown_serial_and_corruption(self):
        with self.assertRaisesRegex(ValueError, "outside the map"):
            baked_objects({"walls": [[0, 0, 0, 0, 0, 0, 0, 5, 3]]}, [self.MapObject(1, 2)])
        payload = encode_baked_sidecar([(1, 2, BAKED_SKIP, 0.0, 0.0, 0.0)])
        with self.assertRaisesRegex(ValueError, "bad length"):
            decode_baked_sidecar(payload[:-1])
        bad_version = bytearray(payload)
        struct.pack_into("<H", bad_version, 4, 1)
        with self.assertRaisesRegex(ValueError, "magic/version"):
            decode_baked_sidecar(bad_version)
        with self.assertRaisesRegex(ValueError, "hex grid"):
            encode_baked_sidecar([(40000, 1, BAKED_SKIP, 0.0, 0.0, 0.0)])


class ProjectionSidecarTests(unittest.TestCase):
    @staticmethod
    def sample_scene():
        return {"map": "kladwtwn", "elevation": 0, "proj": donor_proj.as_json()}

    def test_versioned_projection_has_donor_golden_world_anchor(self):
        payload = encode_projection_sidecar(self.sample_scene())
        projection = decode_projection_sidecar(payload)
        self.assertEqual(payload[:4], PROJECTION_MAGIC)
        self.assertEqual(PROJECTION_HEADER.unpack_from(payload)[:],
                         (PROJECTION_MAGIC, PROJECTION_VERSION, PROJECTION_HEADER.size, 10))
        self.assertEqual(projection["squ"], (-48.0, 12.0))
        self.assertEqual(projection["sqv"], (32.0, 24.0))
        self.assertAlmostEqual(projection["hpx"], 51.06858)
        for actual, expected in zip(hero_anchor(projection, 25075), (-12.5416666667, 12.6875)):
            self.assertAlmostEqual(actual, expected, places=8)

    def test_object_pixel_movement_is_applied_once_to_anchor(self):
        projection = decode_projection_sidecar(encode_projection_sidecar(self.sample_scene()))
        base = hero_anchor(projection, 25075)
        moved = hero_anchor(projection, 25075, 16, -12)
        for actual, expected in zip((moved[0] - base[0], moved[1] - base[1]), (-0.5, -0.25)):
            self.assertAlmostEqual(actual, expected, places=10)
        for actual, expected in zip(moved, (-13.0416666667, 12.4375)):
            self.assertAlmostEqual(actual, expected, places=8)

    def test_art_offsets_define_upright_card_width_and_height(self):
        projection = decode_projection_sidecar(encode_projection_sidecar(self.sample_scene()))
        left, right, up0, up1 = standing_card(projection, 48, 72, -4, 3)
        self.assertAlmostEqual(left, -0.48913987199, places=9)
        self.assertAlmostEqual(right, 0.34938562285, places=9)
        self.assertEqual(up0, 0.0)
        self.assertAlmostEqual(up1, 1.37070582342, places=9)
        odd_left, odd_right, _, _ = standing_card(projection, 47, 72, -4, 3)
        self.assertAlmostEqual(odd_left, -27 / projection["bbPx"], places=12)
        self.assertAlmostEqual(odd_right, 20 / projection["bbPx"], places=12)

    def test_rejects_bad_projection_values_header_and_length(self):
        scene = self.sample_scene()
        scene["proj"]["hpx"] = float("nan")
        with self.assertRaisesRegex(ValueError, "finite"):
            encode_projection_sidecar(scene)
        payload = bytearray(encode_projection_sidecar(self.sample_scene()))
        payload[0] = ord("X")
        with self.assertRaisesRegex(ValueError, "magic/version/header"):
            decode_projection_sidecar(payload)
        with self.assertRaisesRegex(ValueError, "bad length"):
            decode_projection_sidecar(payload[:-1])


class ShadowSidecarTests(unittest.TestCase):
    class _Image:
        def __init__(self, width, height):
            self.shape = (height, width, 4)
            self.pixels = bytes(index % 256 for index in range(width * height * 4))

        def astype(self, kind, copy):
            return self

        def tobytes(self):
            return self.pixels

    class _Object:
        def __init__(self, tile, fid):
            self.tile = tile
            self.fid = fid

    @staticmethod
    def sample_scene():
        return {
            "boards": [[9, 72.5, 37.2, 0, 9, 0]],
            "sprites": [[0, 0, 0, 8, 4, 3, 4]],
            "shadows": [[0, 0, 1, 3, 2]],
        }

    def test_versioned_binary_round_trip(self):
        images = [self._Image(8, 4)]
        objects = [self._Object(1234, 0x0300000B)]
        payload = encode_shadow_sidecar(self.sample_scene(), images, objects)
        self.assertEqual(payload[:4], SHADOW_MAGIC)
        rows = decode_shadow_sidecar(payload)
        self.assertEqual(len(rows), 1)
        row = rows[0]
        self.assertEqual(row["tile"], 1234)
        self.assertEqual(row["fid"], 0x0300000B)
        self.assertEqual(row["frame"], 3)
        self.assertEqual(row["rotation"], 2)
        self.assertEqual((row["width"], row["height"]), (8, 4))
        self.assertEqual((row["ox"], row["oy"]), (3, 4))
        self.assertEqual(row["rgba"], images[0].pixels)

    def test_row_without_a_map_object_of_this_elevation_is_skipped(self):
        payload = encode_shadow_sidecar(self.sample_scene(), [self._Image(8, 4)], [])
        self.assertEqual(decode_shadow_sidecar(payload), [])

    def test_rejects_board_or_sprite_outside_the_scene(self):
        scene = self.sample_scene()
        scene["shadows"][0][0] = 5
        with self.assertRaisesRegex(ValueError, "outside scene.boards"):
            encode_shadow_sidecar(scene, [self._Image(8, 4)], [self._Object(1, 1)])
        scene = self.sample_scene()
        scene["shadows"][0][1] = 5
        with self.assertRaisesRegex(ValueError, "outside scene.sprites"):
            encode_shadow_sidecar(scene, [self._Image(8, 4)], [self._Object(1, 1)])

    def test_rejects_unsupported_version_and_truncation(self):
        payload = encode_shadow_sidecar(self.sample_scene(), [self._Image(8, 4)], [self._Object(1, 1)])
        bad_version = bytearray(payload)
        struct.pack_into("<H", bad_version, 4, SHADOW_VERSION + 1)
        with self.assertRaisesRegex(ValueError, "magic/version"):
            decode_shadow_sidecar(bad_version)
        with self.assertRaisesRegex(ValueError, "truncated"):
            decode_shadow_sidecar(payload[:-1])
        with self.assertRaisesRegex(ValueError, "truncated"):
            decode_shadow_sidecar(payload[:-33])


class ThingShapeTests(unittest.TestCase):
    """Task 075: the pieces of one thing are fitted together, and solids keep out of walls and each other."""

    @staticmethod
    def piece(name, x, y, w, h, tile=1, order=0):
        import numpy as np
        from types import SimpleNamespace
        from vendor.fp import props
        return props.Piece(SimpleNamespace(tile=tile), np.ones((h, w), np.uint8), np.zeros((h, w, 4), np.uint8),
                           x, y, order, name)

    def test_a_detail_inside_a_bigger_piece_of_its_name_joins_it(self):
        from vendor.fp import props
        bed, rail = self.piece("Bed", 0, 0, 80, 60, tile=1), self.piece("Bed", 50, 30, 25, 20, tile=401, order=1)
        crate = self.piece("Crate", 10, 10, 20, 20, tile=3, order=2)
        groups = sorted(props.groups([bed, rail, crate]), key=len)
        self.assertEqual([[crate], [bed, rail]], groups)
        self.assertIs(bed, props.lead(groups[1]))
        apart = self.piece("Bed", 70, 30, 25, 20, tile=402)          # half of it outside the bed: a bed of its own
        self.assertEqual(2, len(props.groups([bed, apart])))

    def test_numbered_art_parts_join_by_nearby_tile_cluster(self):
        from vendor.fp import props
        first = [10722, 10723, 11922, 12127, 12316, 12330, 12517, 13323, 13325]
        second = [16522, 16721, 17921, 17926, 18315, 18316, 18329, 19122, 19124]
        pieces = []
        for cluster, tiles in enumerate((first, second)):
            for part, tile in enumerate(tiles):
                p = self.piece("Vertibird", part * 8, cluster * 200, 8, 8,
                               tile=tile, order=len(pieces))
                p.family = ("verti", part + 1)
                p.obj.pid = 1000 + part
                p.stands = part != 0
                pieces.append(p)
        # A short numbered pair is too ambiguous to treat as one object.
        small = [self.piece(f"small-{i}", i * 30, 500, 8, 8, tile=25000 + i * 10, order=18 + i)
                 for i in range(3)]
        for i, p in enumerate(small):
            p.family = ("pair", i + 1)
            p.obj.pid = 2000 + i
        groups = sorted(props.groups(pieces + small), key=len)
        self.assertEqual([1, 1, 1, 9, 9], [len(group) for group in groups])
        self.assertTrue(all(not any(p in small for p in group) for group in groups if len(group) > 1))
        self.assertEqual([9, 9], sorted(len(group) for group in props.multipart_groups(pieces)))

    def test_numbered_art_from_separate_objects_does_not_join_by_family_alone(self):
        from vendor.fp import props
        pieces = []
        for i in range(props.MULTIPART_MIN_PARTS):
            piece = self.piece("Graffiti", i * 100, 0, 20, 20, tile=10000 + i, order=i)
            piece.family = ("gy", i + 1)
            piece.obj.pid = 3000 + i
            pieces.append(piece)
        self.assertEqual([], props.multipart_groups(pieces))

        for i, piece in enumerate(pieces):
            piece.name = "Weed" if i % 2 else "Scrub"
            piece.family = ("weed", i + 1)
        self.assertEqual([], props.multipart_groups(pieces))

    def scene(self, rows, boxes=()):
        from types import SimpleNamespace
        return SimpleNamespace(props=[list(row) for row in rows], boxes=list(boxes), prop_sheets={},
                               prop_members=[(i,) for i in range(len(rows))])

    @staticmethod
    def row(round_, cu, cv, a, b, u=None, v=None, z1=0.5):
        return [0, cu if u is None else u, cv if v is None else v, -1, round_, cu, cv, a, b, 0.0, z1, z1, z1, 0, 0, 0]

    def test_two_things_that_overlap_in_plan_are_cut_back_by_half_each(self):
        from vendor.fp import scene
        fake = self.scene([self.row(0, 0.0, 0.0, 1.0, 1.0), self.row(0, 0.8, 0.1, 1.0, 1.0)])
        fake.prop_sheets[0] = 21
        scene.SceneBuilder.keep_apart(fake, [0, 1])
        self.assertEqual(fake.prop_sheets, {0: 21, 2: 21})
        self.assertEqual(fake.prop_members, [(0,), (1,), (0,), (1,)])
        game, cut = fake.props[:2], fake.props[2:]
        self.assertEqual([2, 2, 1, 1], [row[15] for row in fake.props])  # the game's camera keeps them as made
        self.assertEqual(1.0, game[0][7])
        first, second = cut
        self.assertAlmostEqual(first[5] + first[7] / 2, second[5] - second[7] / 2, places=3)   # they meet at u = 0.4
        self.assertAlmostEqual(0.4, first[5] + first[7] / 2, places=3)
        self.assertEqual(1.0, first[8])                                  # cut across u only
        slices = self.scene([self.row(0, 0.0, 0.0, 1.0, 1.0), self.row(0, 0.8, 0.1, 1.0, 1.0)])
        scene.SceneBuilder.keep_apart(slices, [0, 0])                          # slices of one thing stay
        held = self.scene([self.row(0, 0.0, 0.0, 2.0, 2.0), self.row(0, 0.1, 0.1, 1.0, 1.0)])
        scene.SceneBuilder.keep_apart(held, [0, 1])                            # one holds the other along u
        big, small = held.props[2:]
        self.assertAlmostEqual(big[5] + big[7] / 2, small[5] - small[7] / 2, places=3)
        self.assertEqual(2, len(slices.props))
        self.assertEqual(1.0, slices.props[0][7])

    def test_a_drum_in_a_wall_keeps_its_hex_side_and_its_near_edge(self):
        from vendor.fp import proj, scene
        radius = 0.5
        fake = self.scene([self.row(1, 0.0, 0.0, radius * proj.BB_PX, radius * proj.BB_PX * 0.5, u=0.0, v=0.4)],
                          boxes=[(-2.0, -0.2, 2.0, 0.1)])                 # a slab along u through the drum's axis
        scene.SceneBuilder.keep_apart(fake, [0])
        cu, cv, a = fake.props[1][5:8]
        r = a / proj.BB_PX
        self.assertAlmostEqual(0.1, cv - r, places=3)                    # on the slab's face
        self.assertAlmostEqual(0.5, cv + r, places=3)                    # its near edge where it was
        self.assertAlmostEqual(0.0, cu, places=3)

    def test_a_cut_solid_is_the_fly_cameras_and_as_made_the_games(self):
        import solids
        faces = [(0, [], False, "both"), (0, [], False, "game"), (0, [], True, "fly")]
        row = self.row(1, 0.0, 0.0, 1.0, 1.0)
        row[15] = 1
        self.assertEqual(["fly", "fly"], [face[3] for face in solids._forced(row, faces)])
        row[15] = 2
        self.assertEqual(["game", "game"], [face[3] for face in solids._forced(row, faces)])
        row[14] = 1                                                      # by name: the game's camera keeps the card
        self.assertEqual([], solids._forced(row, faces))

    def test_a_cut_solid_by_name_keeps_its_axis_for_its_rests(self):
        import solids
        from vendor.fp import scene
        crate = self.row(0, 0.0, 0.0, 1.0, 1.0)
        crate[14] = 1
        fake = self.scene([crate, self.row(0, 0.8, 0.1, 1.0, 1.0)])
        scene.SceneBuilder.keep_apart(fake, [0, 1])
        self.assertEqual([2, 2, 1, 1], [row[15] for row in fake.props])
        self.assertEqual((0.0, 0.0), tuple(fake.props[0][5:7]))       # as made: its rests' axis
        self.assertEqual([], solids._forced(fake.props[0], [(0, [], False, "both")]))
        self.assertAlmostEqual(0.4, fake.props[2][5] + fake.props[2][7] / 2, places=3)

class FillHolesTests(unittest.TestCase):
    """Task 115: a solid's texture has no enclosed holes; the open border stays."""

    @staticmethod
    def rgba(pattern):
        import numpy as np
        out = np.zeros((len(pattern), len(pattern[0]), 4), np.uint8)
        for y, row in enumerate(pattern):
            for x, cell in enumerate(row):
                if cell == 'x':
                    out[y, x] = (200, 100, 50, 255)
                elif cell == 'o':
                    out[y, x] = (10, 200, 30, 255)
        return out

    def test_an_enclosed_hole_takes_the_average_of_its_neighbours(self):
        import numpy as np
        from vendor.fp import props
        rgba = self.rgba([
            'xxxxx',
            'xooox',
            'xo.ox',
            'xooox',
            'xxxxx',
        ])
        filled = props.fill_holes(rgba)
        self.assertEqual(255, filled[2, 2, 3])
        # the ring around the hole is two 'o' columns and two 'o' rows: the
        # average of the four neighbours of the centre texel
        self.assertEqual(int(rgba[1, 2, 0] + rgba[3, 2, 0] + rgba[2, 1, 0] + rgba[2, 3, 0]) // 4,
                         int(filled[2, 2, 0]))

    def test_the_open_border_stays_transparent(self):
        import numpy as np
        from vendor.fp import props
        rgba = self.rgba([
            'xxx.x',
            'x....',
            'xxx.x',
        ])
        filled = props.fill_holes(rgba)
        self.assertEqual(0, filled[1, 3, 3])   # the notch open to the border
        self.assertEqual(0, filled[1, 2, 3])
        self.assertEqual(0, filled[1, 1, 3])

    def test_a_fully_opaque_or_empty_texture_is_returned_as_is(self):
        import numpy as np
        from vendor.fp import props
        full = self.rgba(['xxx', 'xxx'])
        empty = self.rgba(['...', '...'])
        self.assertTrue((props.fill_holes(full) == full).all())
        self.assertTrue((props.fill_holes(empty) == empty).all())

class LidDrumTests(unittest.TestCase):
    """Task 116: a round body under a lid cap fits a drum whose top face takes
    the lid; blobs without a neck and plain drums do not."""

    @staticmethod
    def capsule(r, lift, foot, width=None):
        """A drum silhouette in the game's screen slopes: columns 0..2r, its
        lower outline on the floor ellipse, its top `lift` px above the floor."""
        import numpy as np
        from vendor.fp import props
        cols = 2 * int(r)
        half = props.K * r * np.sqrt(np.clip(1 - ((np.arange(cols) + 0.5 - r) / r) ** 2, 0, 1))
        height = int(foot + half.max() + 1)
        alpha = np.zeros((height, cols), bool)
        for x in range(cols):
            top = max(0, int(foot - lift - half[x]))
            alpha[top:int(foot + half[x]), x] = True
        return alpha

    @staticmethod
    def stacked(parts, gap):
        """Sprite of parts stacked top to bottom, `gap` empty rows between, centred."""
        import numpy as np
        width = max(p.shape[1] for p in parts)
        height = sum(p.shape[0] for p in parts) + gap * (len(parts) - 1)
        alpha = np.zeros((height, width), bool)
        at = 0
        for p in parts:
            x0 = (width - p.shape[1]) // 2
            alpha[at:at + p.shape[0], x0:x0 + p.shape[1]] |= p
            at += p.shape[0] + gap
        return alpha

    def test_a_plain_drum_is_no_lid(self):
        import numpy as np
        from vendor.fp import props
        res = props.fit(self.capsule(12, 25, 40), 0, 0)
        self.assertIsNotNone(res)
        shape, found = res
        self.assertEqual(found.kind, "drum")
        self.assertFalse(found.lid)

    def test_a_stove_is_a_drum_whose_top_takes_the_lid(self):
        import numpy as np
        from vendor.fp import props
        body = self.capsule(13, 26, 46)
        cap = self.capsule(11, 6, 22)
        alpha = self.stacked([cap, body], 3)
        shape = props.Shape(alpha, 0, 0)
        found = props._lid_drum(shape)
        self.assertIsNotNone(found)
        error, fit = found
        self.assertEqual(fit.kind, "drum")
        self.assertTrue(fit.lid)
        self.assertGreater(fit.z1, 1.0)        # the raise climbed onto the cap

    def test_blobs_without_a_neck_are_no_lid(self):
        import numpy as np
        from vendor.fp import props
        top = np.zeros((12, 14), bool)
        top[:] = True
        bottom = np.zeros((26, 20), bool)
        bottom[:] = True                       # a pile: the seam stays as wide as the top
        alpha = self.stacked([top, bottom], 0)
        res = props.fit(alpha, 0, 0)
        self.assertTrue(res is None or not res[1].lid)   # a pile is never a drum with a lid

    def test_a_footed_drum_never_reads_as_a_lid(self):
        import numpy as np
        from vendor.fp import props
        body = self.capsule(12, 22, 38)
        alpha = self.stacked([body, self.capsule(4, 2, 8)], 2)   # small feet under the belly
        res = props.fit(alpha, 0, 0)
        self.assertIsNotNone(res)
        self.assertFalse(res[1].lid)   # the feet are not a cap: no lid drum, whatever wins


class CarveTests(unittest.TestCase):
    """Task 120: the carve fallback - a multi-view art the plain fit refused
    stands as the forced box raised to the art's own height bands."""

    @staticmethod
    def box_sprite(a, b, lifts):
        """The true projection of a row of floor-standing boxes (the carve's
        body and cabin): the near corner right of centre, the boxes marching
        along the long axis, each `lift` px tall."""
        import numpy as np
        from vendor.fp import props
        ones = np.ones((150, 280), bool)
        geom = props.Shape(ones, 0, 0)
        corner = (190.0, 100.0)
        alpha = np.zeros_like(ones)
        y = geom.top + np.arange(geom.h)[:, None] + 0.5
        for n, (run, lift) in enumerate(lifts):
            block = props.Block(geom, (corner[0] - n * run * props.proj.SQ_U[0], corner[1] - n * run * props.proj.SQ_U[1]),
                                run, b, 0)
            alpha |= (y >= block.far[None, :] - lift) & (y < block.near[None, :]) & block.on[None, :]
        return alpha

    def test_a_car_profile_splits_into_body_and_cabin(self):
        from vendor.fp import props
        alpha = self.box_sprite(1.3, 0.9, [(0.8, 22), (0.5, 36)])
        shape, fit = props.fit(alpha, 0, 0, force="box")
        carved = props.carved(shape, fit)
        lifts = sorted(block.lift for block in carved.blocks)
        self.assertGreaterEqual(len(lifts), 2)                  # the bands split
        self.assertLess(lifts[0], 22 + 7)                       # the body's own height
        self.assertGreater(lifts[-1], 36 - 7)                   # the cabin's own height
        self.assertAlmostEqual(carved.z1, lifts[-1] / props.proj.HPX, places=3)

    def test_a_flat_profile_keeps_one_block_at_the_sprites_height(self):
        from vendor.fp import props
        alpha = self.box_sprite(1.4, 0.9, [(1.4, 28)])
        shape, fit = props.fit(alpha, 0, 0, force="box")
        carved = props.carved(shape, fit)
        self.assertEqual(len(carved.blocks), 1)
        self.assertAlmostEqual(carved.blocks[0].lift, 28.0, delta=7)

    def test_placeholder_cards_are_no_directions(self):
        from vendor.fp import props
        import numpy as np
        view = np.zeros((20, 30), bool)
        view[4:16, 3:26] = True                                 # a silhouette: open canvas around it
        card = np.ones((22, 46), bool)                          # the UNUSED ART card: edge to edge
        self.assertEqual(props.real_directions([view, view, card, card]), 2)
        self.assertEqual(props.real_directions([card]), 0)
        self.assertEqual(props.real_directions([view]), 1)

    def test_the_carve_takes_long_low_arts_only(self):
        # 123: the carve's ground boxes would lie a tall leaning frame down;
        # the vehicles' profile is long and low.
        import numpy as np
        from vendor.fp import props
        wide = np.zeros((40, 130), bool)
        wide[10:32, 4:126] = True                               # a car's side view
        tall = np.zeros((140, 100), bool)
        tall[6:134, 20:80] = True                               # a leaning burnt frame
        self.assertGreaterEqual(props.real_aspect([wide, wide]), props.CARVE_LONG)
        self.assertLess(props.real_aspect([tall, tall]), props.CARVE_LONG)
        # the placeholder cards count in neither measure
        card = np.ones((22, 46), bool)
        self.assertLess(props.real_aspect([tall, tall, card, card]), props.CARVE_LONG)


class WallCardTests(unittest.TestCase):
    """123: a burnt rebar piece joins its wall - the baked sidecar's PLANE."""

    def test_a_wall_card_row_names_the_run_s_plane(self):
        import math
        row = [51.5339, 20.9883, 51.5339, 24.7695, 1]           # a run along v, one object
        scene = {"walls": [], "boards": [], "wallCards": [row]}
        objects = [BakedSidecarTests.MapObject(9302, 0x2000505), BakedSidecarTests.MapObject(9303, 0x2000506)]
        entries = baked_objects(scene, objects)
        self.assertEqual(len(entries), 1)
        tile, fid, mode, du, dv, dz = entries[0]
        self.assertEqual((tile, fid), (9303, 0x2000506))
        self.assertEqual(mode & 0x7FFFFFFF, BAKED_PLANE)
        self.assertAlmostEqual(du, row[0] - GL_MAP_OFFSET)
        self.assertAlmostEqual(dv, row[1] - GL_MAP_OFFSET)
        self.assertAlmostEqual(dz, math.atan2(row[3] - row[1], row[2] - row[0]))


class BackSpriteTests(unittest.TestCase):
    """Task 124: the carve's back view - the art's own opposite direction
    composed into the near view's pixel frame, and the gates that keep the
    plain mirror."""

    palette_rgba = None                                        # built once, below

    @classmethod
    def setUpClass(cls):
        import numpy as np
        cls.palette_rgba = np.zeros((4, 4), np.uint8)
        cls.palette_rgba[1] = (200, 30, 30, 255)               # the near view's colour
        cls.palette_rgba[2] = (30, 30, 200, 255)               # the opposite view's colour

    @staticmethod
    def stub_frm(views, x_offsets):
        """A directions-wide Frm stub over index-array views, the real
        placement math, one frame per direction."""
        import types

        class StubFrm:
            direction_count, frame_count = len(views), 1
            y_offsets = [0] * len(views)

            def __init__(self):
                self.x_offsets = x_offsets

            def frame(self, direction, index=0):
                return types.SimpleNamespace(array=lambda: views[direction])

            def placement(self, direction, index=0, obj_x=0, obj_y=0):
                height, width = views[direction].shape
                return (self.x_offsets[direction] + obj_x - width // 2, self.y_offsets[direction] + obj_y - (height - 1),
                        width, height)

            def rgba(self, palette, direction, index=0):
                return palette.rgba[views[direction]]

        return StubFrm()

    def builder(self, stub):
        import types
        from vendor.fp.atlas import Atlas
        from vendor.fp.scene import SceneBuilder
        box = SceneBuilder.__new__(SceneBuilder)
        box.atlas = Atlas()
        box.sprites = []
        box._sprite_ids = {}
        palette = types.SimpleNamespace(rgba=self.palette_rgba)
        box.gf = types.SimpleNamespace(art=types.SimpleNamespace(load=lambda fid: stub),
                                       palette=types.SimpleNamespace(glow_sprite=palette))
        return box

    def views(self, opposite):
        """Six views: the near view (direction 0) a red 23x15 blob on a 20x30
        canvas, direction `opposite` a blue 27x17 blob covering it at the
        world alignment (its x_offset sits 4 px round), the rest red."""
        import numpy as np
        near = np.zeros((20, 30), np.uint8)
        near[3:18, 4:27] = 1
        views = [near.copy() for _ in range(6)]
        if opposite is not None:
            back = np.zeros((20, 30), np.uint8)
            back[2:19, 2:29] = 2
            views[opposite] = back
        return views

    def piece(self):
        import types
        return types.SimpleNamespace(
            obj=types.SimpleNamespace(fid=0x2000500, rotation=0, frame=0, x=0, y=0))

    def test_the_opposite_view_composes_over_the_near_body(self):
        import numpy as np
        from vendor.fp.scene import SceneBuilder
        views = self.views(3)
        stub = self.stub_frm(views, [0, 0, 0, 4, 0, 0])
        box = self.builder(stub)
        frames = [view != 0 for view in views]
        left, top, _, _ = stub.placement(0, 0)
        back = SceneBuilder.back_sprite(box, self.piece(), self.palette_rgba[views[0]], frames, left, top)
        self.assertGreaterEqual(back, 0)
        image, ox, oy = box.sprites[back]
        got = box.atlas.images[image]
        col0, row0 = ox - left, oy - top
        # where only the opposite is opaque, its blue; where only the near is,
        # the near's red as the fallback; and the near silhouette stays whole
        self.assertEqual(tuple(got[10 - row0, 28 - col0]), (30, 30, 200, 255))
        self.assertEqual(tuple(got[10 - row0, 5 - col0]), (200, 30, 30, 255))
        near_alpha = views[0] != 0
        for i, j in zip(*np.nonzero(near_alpha)):
            self.assertTrue(got[i - row0, j - col0, 3] > 0, f"hole over the near body at {i}, {j}")

    def test_a_placeholder_opposite_keeps_the_mirror(self):
        import numpy as np
        from vendor.fp.scene import SceneBuilder
        views = self.views(3)
        views[3] = np.ones((22, 46), np.uint8)                  # the UNUSED ART card
        stub = self.stub_frm(views, [0, 0, 0, 4, 0, 0])
        back = SceneBuilder.back_sprite(self.builder(stub), self.piece(), self.palette_rgba[views[0]],
                                        [v != 0 for v in views], *stub.placement(0, 0)[:2])
        self.assertEqual(back, -1)

    def test_an_opposite_too_small_against_the_near_body_keeps_the_mirror(self):
        import numpy as np
        from vendor.fp.scene import SceneBuilder
        views = self.views(3)
        views[3] = np.zeros((20, 30), np.uint8)
        views[3][8:12, 12:16] = 2                               # 16 texels of 345: under BACK_COVER
        stub = self.stub_frm(views, [0, 0, 0, 4, 0, 0])
        back = SceneBuilder.back_sprite(self.builder(stub), self.piece(), self.palette_rgba[views[0]],
                                        [v != 0 for v in views], *stub.placement(0, 0)[:2])
        self.assertEqual(back, -1)

    def test_an_art_without_opposite_directions_keeps_the_mirror(self):
        from vendor.fp.scene import SceneBuilder
        views = self.views(3)[:3]                               # three stored directions
        stub = self.stub_frm(views, [0, 0, 0])
        back = SceneBuilder.back_sprite(self.builder(stub), self.piece(), self.palette_rgba[views[0]],
                                        [v != 0 for v in views], *stub.placement(0, 0)[:2])
        self.assertEqual(back, -1)


if __name__ == "__main__":
    unittest.main()


class FillHolesBandTests(unittest.TestCase):
    """121: the band pass - a transparent gap the shape straddles fills."""

    def test_a_lid_gap_over_a_body_fills(self):
        from vendor.fp.props import fill_holes
        import numpy as np
        rgba = np.zeros((12, 10, 4), np.uint8)
        rgba[..., :3] = 200
        rgba[1:4, 2:8, 3] = 255          # the lid
        rgba[7:11, 1:9, 3] = 255         # the body
        out = fill_holes(rgba)
        self.assertTrue((out[4:7, 3:7, 3] == 255).all())   # the gap between them filled
        self.assertTrue((out[0, :, 3] == 0).all())          # the open border stays

    def test_an_open_sky_cutout_stays_open(self):
        from vendor.fp.props import fill_holes
        import numpy as np
        rgba = np.zeros((10, 10, 4), np.uint8)
        rgba[..., :3] = 200
        rgba[1:9, 1:3, 3] = 255           # a left post
        rgba[1:9, 7:9, 3] = 255           # a right post
        out = fill_holes(rgba)
        self.assertTrue((out[1:9, 4:6, 3] == 0).all())      # between the posts: open to the top

    def test_a_tall_gap_between_rails_stays_open(self):
        from vendor.fp.props import fill_holes
        import numpy as np
        rgba = np.zeros((20, 10, 4), np.uint8)
        rgba[..., :3] = 200
        rgba[1:4, 1:9, 3] = 255           # the upper rail
        rgba[12:15, 1:9, 3] = 255         # the lower rail: 8 open rows between
        out = fill_holes(rgba)
        self.assertTrue((out[4:12, 3:7, 3] == 0).all())     # a real gap the game's view shows too


class RpMapExportEdgeTests(unittest.TestCase):
    def test_engine_script_helpers_without_prototypes_are_not_scene_objects(self):
        from types import SimpleNamespace
        placed = SimpleNamespace(pid=1, tile=200)
        hidden_script_helper = SimpleNamespace(pid=-1, tile=0)
        invalid = SimpleNamespace(pid=2, tile=40000)
        self.assertEqual(renderable_map_objects([hidden_script_helper, invalid, placed]), [placed])

    def test_light_at_reset_floor_is_not_an_emitter(self):
        from types import SimpleNamespace
        from vendor.fp.light import mapfile
        light = SimpleNamespace(light_intensity=donor_light.INTENSITY_FLOOR,
                                flags=mapfile.OBJECT_LIGHTING, light_distance=4, tile=100)
        self.assertEqual(donor_light.emitters([light]), [])
        light.light_intensity += 1
        self.assertEqual(len(donor_light.emitters([light])), 1)
