"""Build the fence survey inventory and atlas-only controls from a current cache."""

import argparse
import json
from collections import defaultdict
from pathlib import Path
import re
import shutil
import sys

import numpy as np
from PIL import Image

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE.parents[1] / "tools" / "scene_export"))
from export import ReadOnlyGameFiles, sha256_file, stale_reason
from f2lib import MapFile, map as mapfile
from fp import props, proj
from wall_sidecar import decode_wall_sidecar

ART = {334: "fence01", 337: "fence04", 348: "fence15", 351: "fence18"}
TAGS = dict(zip(ART.values(), [(255, 0, 0), (0, 255, 0), (0, 0, 255), (255, 0, 255)]))


def art_name(fid):
    if (fid >> 24) & 0xF == 3:
        return ART.get(fid & 0xFFF)


def inventory(root):
    source = (HERE / "README.md").read_text(encoding="utf-8")
    maps = re.search(r"30 maps -\s*(.+?)\. Every", source, re.S)[1].replace(",", "").split()
    assert len(set(maps)) == 30
    files = ReadOnlyGameFiles(root)
    results = {}
    try:
        for aid, name in ART.items():
            assert files.art.name(0x03000000 | aid).lower() == name + ".frm"
        for name in maps:
            try:
                authored = MapFile.load(name, files)
            except FileNotFoundError as error:
                results[name] = {"missing": str(error)}
                continue
            arts = defaultdict(list)
            for elevation, objects in enumerate(authored.objects):
                for serial, obj in enumerate(objects):
                    if art := art_name(obj.fid):
                        arts[art].append({
                            "elevation": elevation, "tile": obj.tile, "serial": serial,
                            "hidden": bool(obj.flags & mapfile.OBJECT_HIDDEN),
                            "pixel": proj.hex_px(obj.tile) if 0 <= obj.tile < 40000 else None,
                        })
            results[name] = {"map_source": files.find(f"maps/{name}.map"), "arts": arts}
    finally:
        files.close()
    return results


def control_targets(maps):
    for name, entry in maps.items():
        arts = entry.get("arts", {})
        elevations = {obj["elevation"] for objects in arts.values() for obj in objects
                      if obj["pixel"] and not obj["hidden"]}
        for elevation in sorted(elevations):
            yield name, elevation, arts


def verify_cache(game_root, cache, targets):
    files = ReadOnlyGameFiles(game_root)
    try:
        for name, elevation, _ in targets:
            source = cache / name / str(elevation)
            if reason := stale_reason(files, game_root, name, elevation, source):
                raise ValueError(f"{name} e{elevation}: cache does not match the fixture ({reason})")
    finally:
        files.close()


def controls(game_root, cache, output, maps):
    targets = list(control_targets(maps))
    verify_cache(game_root, cache, targets)
    for name, elevation, arts in targets:
        source = cache / name / str(elevation)
        scene = json.loads((source / "scene.json").read_text(encoding="utf-8"))
        manifest = json.loads((source / "provenance.json").read_text(encoding="utf-8"))
        sidecar = decode_wall_sidecar((source / "walls.bin").read_bytes())
        placed = {obj["serial"]: (art, obj["tile"]) for art, objects in arts.items()
                  for obj in objects if obj["elevation"] == elevation
                  and obj["pixel"] and not obj["hidden"]}
        wall_owners = {(art_name(fid), tile) for tile, fid in sidecar["objects"]}
        for art, tile in sorted(set(placed.values()) - wall_owners):
            print(f"{name} e{elevation} tile {tile}: {art} is absent from walls.bin", flush=True)
        by_sprite = defaultdict(set)
        for wall in scene["walls"]:
            by_sprite[wall[0]].add(placed.get(wall[8], (None, None))[0])
        sprites = defaultdict(dict)
        for sprite, owners in by_sprite.items():
            targets = owners - {None}
            if not targets:
                continue
            if len(owners) != 1:
                raise ValueError(f"{name} e{elevation}: sprite {sprite} is shared by {owners}")
            page, x, y, w, h = scene["sprites"][sprite][:5]
            rect = (x, y, w, h)
            art = next(iter(targets))
            if sprites[page].setdefault(rect, art) != art:
                raise ValueError(f"{name} e{elevation}: multiple arts share atlas rectangle {rect}")
        counts = defaultdict(int)
        for kind in ("filled", "hidden", "tagged"):
            destination = output / kind / name / str(elevation)
            shutil.copytree(source, destination)
            for page, patches in sprites.items():
                image = destination / f"sprites{page}.png"
                with Image.open(image) as png:
                    pixels = np.array(png.convert("RGBA"))
                for (x, y, w, h), art in patches.items():
                    texels = pixels[y:y + h, x:x + w]
                    wire = texels[..., 3] != 0
                    if kind == "filled":
                        filled = props.fill_holes(texels)
                        if not np.array_equal(filled[wire], texels[wire]):
                            raise ValueError(f"{name} e{elevation}: filling {art} changed a wire texel")
                        counts[art] += int(np.count_nonzero((filled[..., 3] != 0) & ~wire))
                        texels[:] = filled
                    elif kind == "hidden":
                        texels[..., 3] = 0
                    else:
                        texels[wire, :3] = TAGS[art]
                Image.fromarray(pixels).save(image)
                manifest["artifacts_sha256"][image.name] = sha256_file(image)
            manifest["fence_survey_control"] = kind
            (destination / "provenance.json").write_text(json.dumps(manifest), encoding="utf-8")
        print(name, elevation, manifest["exporter_version"], sidecar["version"],
              sha256_file(source / "walls.bin"), dict(counts), flush=True)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("game_root", type=Path)
    parser.add_argument("output", type=Path)
    parser.add_argument("--cache", type=Path)
    args = parser.parse_args()
    maps = inventory(args.game_root.resolve())
    if args.cache:
        cache, output = args.cache.resolve(), args.output.resolve()
        for name in ("filled", "hidden", "tagged"):
            destination = output / name
            if destination.exists() or cache.is_relative_to(destination):
                parser.error(f"use a fresh directory for the {name} control: {destination}")
        controls(args.game_root.resolve(), cache, output, maps)
    args.output.mkdir(parents=True, exist_ok=True)
    (args.output / "inventory.json").write_text(json.dumps(maps, indent=2), encoding="utf-8")


if __name__ == "__main__":
    main()
