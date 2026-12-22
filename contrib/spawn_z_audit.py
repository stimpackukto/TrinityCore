#!/usr/bin/env python3
"""Read-only WotLK MAPS v10 terrain audit of creature spawn TSV exports.

Input: mysql --batch --skip-column-names output with columns:
guid, entry, name, map, x, y, z, movement_type, wander_distance
No database connection or updates. Terrain only, not VMAP/MMAP or live spawns.
"""
import argparse
import collections
import csv
import functools
import math
from pathlib import Path
import struct
import sys

SIZE = 533.3333333333333
N = 128
V9 = 129 * 129
V8 = 128 * 128
COLUMNS = ["guid", "entry", "name", "map", "x", "y", "z",
           "movement_type", "wander_distance"]
FIELDS = COLUMNS + ["area_id", "terrain_z", "delta_z", "liquid_z", "status", "note"]


class Tile:
    def __init__(self, data):
        self.data = data
        magic, version, _, ao, az, ho, hz, lo, lz, oo, oz = struct.unpack_from("<4s10I", data)
        if magic != b"MAPS" or version != 10:
            raise ValueError("expected MAPS version 10")
        def block(offset, size, magic=None):
            if not offset or size <= 0 or offset + size > len(data):
                raise ValueError("invalid section bounds")
            b = memoryview(data)[offset:offset + size]
            if magic and b[:4] != magic:
                raise ValueError("invalid section magic")
            return b
        h = block(ho, hz, b"MHGT")
        _, self.hflags, self.base, maximum = struct.unpack_from("<4sIff", h)
        self.scale = 1.0
        if self.hflags & 1:
            self.heights = None
        else:
            form = "H" if self.hflags & 2 else "B" if self.hflags & 4 else "f"
            self.heights = struct.unpack_from("<" + str(V9 + V8) + form, h, 16)
            if form != "f":
                self.scale = (maximum - self.base) / (65535 if form == "H" else 255)
            else:
                self.base = 0.0
        self.holes = struct.unpack_from("<256H", block(oo, oz)) if oz else None
        self.area = None
        self.area_ids = None
        if ao:
            a = block(ao, az, b"AREA")
            _, flags, self.area = struct.unpack_from("<4sHH", a)
            if not flags & 1:
                self.area_ids = struct.unpack_from("<256H", a, 8)
        self.liquid = None
        self.liquid_cells = None
        self.liquid_heights = None
        if lo:
            l = block(lo, lz, b"MLIQ")
            _, flags, typ, entry, ox, oy, w, hgt, level = struct.unpack_from("<4sBBHBBBBf", l)
            self.liquid = (typ, entry, ox, oy, w, hgt, level)
            pos = 16
            if not flags & 1:
                entries = struct.unpack_from("<256H", l, pos)
                types = struct.unpack_from("<256B", l, pos + 512)
                self.liquid_cells = (entries, types)
                pos += 768
            if not flags & 2:
                self.liquid_heights = struct.unpack_from("<" + str(w*hgt) + "f", l, pos)

    def sample(self, gx, gy):
        sx = gx * N
        sy = gy * N
        i, j = int(sx), int(sy)
        u, v = sx - i, sy - j
        i, j = i & 127, j & 127
        idx = (i // 8) * 16 + j // 8
        area = self.area_ids[idx] if self.area_ids else self.area
        if self.holes and self.holes[idx] & (1 << (((i % 8)//2)*4 + (j % 8)//2)):
            return area, None, None, "terrain_hole"
        if self.heights is None:
            ground = self.base
        else:
            hh = self.heights
            p = i * 129 + j
            h1, h2, h3, h4 = hh[p], hh[p+129], hh[p+1], hh[p+130]
            h5 = 2 * hh[V9 + i*128 + j]
            if u + v < 1:
                a,b,c = (h2-h1,h5-h1-h2,h1) if u > v else (h5-h1-h3,h3-h1,h1)
            else:
                a,b,c = (h2+h4-h5,h4-h2,h5-h4) if u > v else (h4-h3,h3+h4-h5,h5-h4)
            ground = (a*u + b*v + c)*self.scale + self.base
        if not math.isfinite(ground) or ground <= -100000:
            return area, None, None, "invalid_terrain"
        water = None
        if self.liquid:
            typ, entry, ox, oy, w, hgt, level = self.liquid
            if self.liquid_cells:
                entry, typ = self.liquid_cells[0][idx], self.liquid_cells[1][idx]
            ix, iy = i-oy, j-ox
            if (typ or entry) and 0 <= ix < hgt and 0 <= iy < w:
                water = self.liquid_heights[ix*w+iy] if self.liquid_heights is not None else level
                if not math.isfinite(water) or water <= ground:
                    water = None
        return area, ground, water, ""


def number(x):
    return "" if x is None else round(x, 4)


def audit(args):
    @functools.lru_cache(maxsize=48)
    def tile(mapid, gx, gy):
        path = args.maps / f"{mapid:03d}{gx:02d}{gy:02d}.map"
        try:
            return Tile(path.read_bytes()), ""
        except (OSError, ValueError, struct.error, OverflowError) as ex:
            return None, str(ex)

    counts = collections.Counter()
    per_map = collections.Counter()
    args.output.mkdir(parents=True, exist_ok=True)
    with args.input.open(encoding="utf-8-sig", errors="replace", newline="") as inp, \
         (args.output / "all_spawns.csv").open("w", encoding="utf-8-sig", newline="") as allf, \
         (args.output / "review_spawns.csv").open("w", encoding="utf-8-sig", newline="") as reviewf:
        writer = csv.DictWriter(allf, fieldnames=FIELDS)
        review = csv.DictWriter(reviewf, fieldnames=FIELDS)
        writer.writeheader()
        review.writeheader()
        for row in csv.reader(inp, delimiter="\t", quoting=csv.QUOTE_NONE):
            if not row or row[0] == "guid":
                continue
            if len(row) != len(COLUMNS):
                raise ValueError(f"Expected {len(COLUMNS)} TSV columns, got {len(row)}")
            result = dict(zip(COLUMNS, row))
            mapid = int(result["map"])
            x, y, z = (float(result[k]) for k in ("x","y","z"))
            gx, gy = 32-x/SIZE, 32-y/SIZE
            area = ground = water = delta = None
            note = ""
            if not all(math.isfinite(v) for v in (gx, gy, z)) or not (0 <= gx < 64 and 0 <= gy < 64):
                status = "invalid_coordinate"
            else:
                t, note = tile(mapid, int(gx), int(gy))
                if t is None:
                    status = "map_unavailable"
                else:
                    area, ground, water, note = t.sample(gx, gy)
                    if ground is None:
                        status = note
                    else:
                        delta = z-ground
                        if delta <= -args.threshold:
                            status = "below_terrain"
                            note = "VMAP/cave/indoor verification required; not a confirmed error"
                        elif water is not None and z < water:
                            status = "below_liquid"
                            note = "may be an intentional submerged spawn"
                        elif delta >= args.threshold:
                            status = "above_terrain"
                            note = "may be flying or on a building/VMAP surface"
                        else:
                            status = "near_terrain"
            result.update(area_id=number(area), terrain_z=number(ground), delta_z=number(delta),
                          liquid_z=number(water), status=status, note=note)
            writer.writerow(result)
            if status != "near_terrain":
                review.writerow(result)
            counts[status] += 1
            per_map[(mapid, status)] += 1
    with (args.output / "summary_by_map.csv").open("w", encoding="utf-8-sig", newline="") as f:
        w = csv.writer(f)
        w.writerow(["map","status","count"])
        for (mapid, status), count in sorted(per_map.items()):
            w.writerow([mapid,status,count])
    print("Total:", sum(counts.values()))
    for status, count in sorted(counts.items()):
        print(f"{status}: {count}")
    print("Output:", args.output.resolve())


def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("--maps", type=Path, required=True, help="Worldserver data/maps directory")
    p.add_argument("--input", type=Path, required=True, help="creature spawn TSV")
    p.add_argument("--output", type=Path, default=Path("spawn_z_audit"))
    p.add_argument("--threshold", type=float, default=3.0)
    args = p.parse_args()
    if not args.maps.is_dir() or not args.input.is_file():
        p.error("maps directory or input TSV not found")
    if not math.isfinite(args.threshold) or args.threshold <= 0:
        p.error("threshold must be positive")
    try:
        audit(args)
    except (OSError, ValueError, struct.error) as ex:
        print(f"Audit failed: {ex}", file=sys.stderr)
        return 1
    return 0


if __name__ == "__main__":
    sys.exit(main())
