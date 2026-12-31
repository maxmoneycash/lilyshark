/** Where card tiles sit and what their bytes are. No browser APIs, so all of it
 *  can be checked against scripts/maps/build_map_card.py, which writes the same
 *  files, and firmware/src/app/map/tiles.h, which reads them.
 *
 *  Tile (x, y) at zoom z is the world pixels [x*320, x*320+320) by
 *  [y*204, y*204+204) on the 256-pixel Web Mercator grid. */

export const TILE_W = 320;
export const TILE_H = 204;
export const TILE_BYTES = TILE_W * TILE_H * 2;

/** kMapZoomMin in firmware/src/app/layout.h: as far out as the deck zooms. */
export const MIN_ZOOM = 8;

/** The most one download builds. It keeps the finished ZIP, which the browser
 *  holds until it is saved, under about 260 MB. */
export const MAX_TILES = 2000;

/** The map ends near 85 degrees, and a block needs room to be drawn inside it. */
export const MAX_LATITUDE = 84;

export interface Bounds {
	west: number;
	south: number;
	east: number;
	north: number;
}

/** Inclusive tile ranges at one zoom. */
export interface ZoomPlan {
	zoom: number;
	x0: number;
	x1: number;
	y0: number;
	y1: number;
}

/** A rectangle of neighbouring tiles that a source draws in one go. */
export interface Block {
	zoom: number;
	x: number;
	y: number;
	cols: number;
	rows: number;
}

export const worldSpan = (zoom: number): number => 256 * 2 ** zoom;

export function worldX(lon: number, zoom: number): number {
	return ((lon + 180) / 360) * worldSpan(zoom);
}

export function worldY(lat: number, zoom: number): number {
	const sine = Math.max(-0.9999, Math.min(0.9999, Math.sin((lat * Math.PI) / 180)));
	return (0.5 - Math.log((1 + sine) / (1 - sine)) / (4 * Math.PI)) * worldSpan(zoom);
}

export function lonAt(x: number, zoom: number): number {
	return (x / worldSpan(zoom)) * 360 - 180;
}

export function latAt(y: number, zoom: number): number {
	const n = Math.PI * (1 - (2 * y) / worldSpan(zoom));
	return (Math.atan(Math.sinh(n)) * 180) / Math.PI;
}

/** Every tile the deck can ask for while its position is inside `bounds`.
 *
 *  The screen is one tile in size and centred on the position, so it reaches
 *  half a screen past the edge of the area. Leaving that margin out would put
 *  blank strips on the screen of somebody standing inside the area. This is
 *  map_card_placement() taken at the two opposite corners. */
export function planZoom(bounds: Bounds, zoom: number): ZoomPlan {
	const clamp = (tile: number, size: number) =>
		Math.max(0, Math.min(Math.floor((worldSpan(zoom) - 1) / size), tile));
	const first = (px: number, size: number) => clamp(Math.floor((px - size / 2) / size), size);
	const last = (px: number, size: number) => clamp(Math.floor((px + size / 2 - 1) / size), size);
	return {
		zoom,
		x0: first(worldX(bounds.west, zoom), TILE_W),
		x1: last(worldX(bounds.east, zoom), TILE_W),
		y0: first(worldY(bounds.north, zoom), TILE_H),
		y1: last(worldY(bounds.south, zoom), TILE_H),
	};
}

export function planCard(bounds: Bounds, maxZoom: number): ZoomPlan[] {
	const plans: ZoomPlan[] = [];
	for (let zoom = MIN_ZOOM; zoom <= maxZoom; zoom++) plans.push(planZoom(bounds, zoom));
	return plans;
}

export function countTiles(plans: ZoomPlan[]): number {
	return plans.reduce((sum, p) => sum + (p.x1 - p.x0 + 1) * (p.y1 - p.y0 + 1), 0);
}

export function* blocksOf(plan: ZoomPlan, size = 4): Generator<Block> {
	for (let y = plan.y0; y <= plan.y1; y += size) {
		for (let x = plan.x0; x <= plan.x1; x += size) {
			yield {
				zoom: plan.zoom,
				x,
				y,
				cols: Math.min(size, plan.x1 - x + 1),
				rows: Math.min(size, plan.y1 - y + 1),
			};
		}
	}
}

/** What the firmware calls the two pictures it can show. */
export type Kind = "sat" | "dark";

export function tilePath(kind: Kind, zoom: number, x: number, y: number): string {
	return `maps/${kind}/z${zoom}/${x}_${y}.rgb565`;
}

/** RGBA to little-endian RGB565, dropping the low bits as to_rgb565() does. */
export function toRgb565(rgba: Uint8ClampedArray): Uint8Array<ArrayBuffer> {
	const out = new Uint8Array((rgba.length / 4) * 2);
	for (let from = 0, to = 0; from < rgba.length; from += 4, to += 2) {
		const value =
			((rgba[from] & 0xf8) << 8) | ((rgba[from + 1] & 0xfc) << 3) | (rgba[from + 2] >> 3);
		out[to] = value & 0xff;
		out[to + 1] = value >> 8;
	}
	return out;
}

/** punch_imagery() from fetch_satellite_map.py as a lookup table: more contrast
 *  for a small screen outdoors, without flattening bright roofs to white. */
export const PUNCH: Uint8Array = Uint8Array.from({ length: 256 }, (_, level) => {
	const value = (level - 128) * 1.16 + 128 + 4;
	if (value <= 0) return 0;
	if (value <= 200) return Math.trunc(value);
	return Math.trunc(200 + 55 * (1 - Math.exp(-(value - 200) / 55)));
});

export function punch(rgba: Uint8ClampedArray): void {
	for (let i = 0; i < rgba.length; i += 4) {
		rgba[i] = PUNCH[rgba[i]];
		rgba[i + 1] = PUNCH[rgba[i + 1]];
		rgba[i + 2] = PUNCH[rgba[i + 2]];
	}
}
