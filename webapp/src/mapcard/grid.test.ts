import assert from "node:assert/strict";
import { createHash } from "node:crypto";
import { test } from "node:test";
import * as grid from "./grid";
import vectors from "./vectors.json" with { type: "json" };

// vectors.json is written by scripts/map-card-vectors.py from the Python tool.

test("positions and tile numbers match build_map_card.py", () => {
	assert.deepEqual([grid.TILE_W, grid.TILE_H], vectors.tile);
	for (const v of vectors.places) {
		const x = grid.worldX(v.lon, v.zoom);
		const y = grid.worldY(v.lat, v.zoom);
		assert.ok(Math.abs(x - v.px) < 1e-6 && Math.abs(y - v.py) < 1e-6, JSON.stringify(v));
		assert.equal(Math.floor(x / grid.TILE_W), v.x);
		assert.equal(Math.floor(y / grid.TILE_H), v.y);
	}
});

test("pixels are packed as to_rgb565() packs them", () => {
	const rgba = new Uint8ClampedArray(grid.TILE_W * grid.TILE_H * 4);
	for (let y = 0, i = 0; y < grid.TILE_H; y++)
		for (let x = 0; x < grid.TILE_W; x++, i += 4)
			rgba.set([(x * 7 + y) % 256, (x + y * 3) % 256, (x * 5 + y * 11) % 256, 255], i);
	const bytes = grid.toRgb565(rgba);
	assert.equal(bytes.length, vectors.rgb565.bytes);
	assert.equal(bytes.length, grid.TILE_BYTES);
	assert.equal(Buffer.from(bytes.slice(0, 16)).toString("hex"), vectors.rgb565.first);
	assert.equal(createHash("sha256").update(bytes).digest("hex"), vectors.rgb565.sha256);
	// Low byte first: pure red is 0xF800.
	assert.deepEqual([...grid.toRgb565(new Uint8ClampedArray([255, 0, 0, 255]))], [0x00, 0xf8]);
});

test("satellite contrast matches punch_imagery()", () => {
	assert.deepEqual([...grid.PUNCH], vectors.punch);
});

test("paths are the ones the firmware opens", () => {
	assert.equal(grid.tilePath("sat", 13, 1048, 3963), "maps/sat/z13/1048_3963.rgb565");
	assert.equal(grid.tilePath("dark", 8, 0, 7), "maps/dark/z8/0_7.rgb565");
});

/** map_card_placement() from firmware/src/app/map/tiles.h. */
function placement(lat: number, lon: number, zoom: number) {
	const left = grid.worldX(lon, zoom) - 160;
	const top = grid.worldY(lat, zoom) - 102;
	return {
		x0: Math.floor(left / 320), x1: Math.floor((left + 319) / 320),
		y0: Math.floor(top / 204), y1: Math.floor((top + 203) / 204),
	};
}

test("anywhere inside the area, the whole screen is on the card", () => {
	const area = { west: 18.8, south: 69.6, east: 19.1, north: 69.7 };
	for (const plan of grid.planCard(area, 17)) {
		for (let i = 0; i <= 20; i++) {
			for (let j = 0; j <= 20; j++) {
				const need = placement(area.south + (i / 20) * (area.north - area.south), area.west + (j / 20) * (area.east - area.west), plan.zoom);
				assert.ok(need.x0 >= plan.x0 && need.x1 <= plan.x1 && need.y0 >= plan.y0 && need.y1 <= plan.y1);
			}
		}
	}
});

test("the edges of the world hold no tiles outside it, and leave room to draw", () => {
	const world = { west: -180, south: -grid.MAX_LATITUDE, east: 180, north: grid.MAX_LATITUDE };
	for (const plan of grid.planCard(world, 10)) {
		assert.equal(plan.x0, 0);
		assert.ok(plan.x1 * 320 < grid.worldSpan(plan.zoom));
		// A streets block is up to four tiles tall with 160 pixels around it.
		assert.ok(plan.y0 * 204 - 160 >= 0);
		assert.ok(plan.y1 * 204 + 4 * 204 + 160 <= grid.worldSpan(plan.zoom));
	}
});

test("blocks cover a plan once", () => {
	const plan = { zoom: 12, x0: 5, x1: 14, y0: 2, y1: 7 };
	const seen = new Set<string>();
	for (const b of grid.blocksOf(plan))
		for (let y = b.y; y < b.y + b.rows; y++)
			for (let x = b.x; x < b.x + b.cols; x++) {
				assert.ok(!seen.has(`${x}_${y}`));
				seen.add(`${x}_${y}`);
			}
	assert.equal(seen.size, 60);
	assert.equal(grid.countTiles([plan]), 60);
});

test("longitude and latitude survive the round trip", () => {
	for (const v of vectors.places) {
		assert.ok(Math.abs(grid.lonAt(v.px, v.zoom) - v.lon) < 1e-9);
		assert.ok(Math.abs(grid.latAt(v.py, v.zoom) - v.lat) < 1e-9);
	}
});
