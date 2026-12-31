#!/usr/bin/env python3
"""Write src/mapcard/vectors.json from the real scripts/maps tools.

The web page must lay a card out exactly as build_map_card.py does, so its
tests compare against numbers that came out of that code, not a copy of them.

    python3 webapp/scripts/map-card-vectors.py
"""
import hashlib
import json
import os
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(HERE, "..", "..", "scripts", "maps"))

from PIL import Image  # noqa: E402

import build_map_card as card  # noqa: E402
import fetch_satellite_map as fetch  # noqa: E402

PLACES = [(37.7544, -122.4477), (51.5007, -0.1246), (-33.8568, 151.2153),
          (0.0, 0.0), (-54.8019, -68.303), (69.6492, 18.9553), (35.6586, 139.7454)]


def main():
    places = []
    for lat, lon in PLACES:
        for zoom in (8, 13, 15, 17, 20):
            x, y = card.tile_plan(lat, lon, zoom, 0, 49)[:2]
            places.append({"lat": lat, "lon": lon, "zoom": zoom, "x": x, "y": y,
                           "px": card.px_x(lon, zoom), "py": card.px_y(lat, zoom)})

    # A picture that visits every level of every channel. The test rebuilds it.
    image = Image.new("RGB", (card.TILE_W, card.TILE_H))
    image.putdata([((x * 7 + y) % 256, (x + y * 3) % 256, (x * 5 + y * 11) % 256)
                   for y in range(card.TILE_H) for x in range(card.TILE_W)])
    ramp = Image.new("RGB", (256, 1))
    ramp.putdata([(v, v, v) for v in range(256)])
    vectors = {
        "tile": [card.TILE_W, card.TILE_H],
        "places": places,
        "rgb565": {"bytes": len(fetch.to_rgb565(image)),
                   "first": fetch.to_rgb565(image)[:16].hex(),
                   "sha256": hashlib.sha256(fetch.to_rgb565(image)).hexdigest()},
        "punch": [p[0] for p in fetch.punch_imagery(ramp).getdata()],
    }
    out = os.path.join(HERE, "..", "src", "mapcard", "vectors.json")
    with open(out, "w") as handle:
        json.dump(vectors, handle, separators=(",", ":"))
        handle.write("\n")
    return 0


if __name__ == "__main__":
    sys.exit(main())
