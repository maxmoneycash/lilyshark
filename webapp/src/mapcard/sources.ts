/** Where the pictures come from. This is the only file that names a map server;
 *  to change provider, change it here and nothing else moves.
 *
 *  A card is an offline copy, and most tile servers forbid that. Each source
 *  below says where its terms allow it. Checked 30 December 2026.
 *
 *  Not used, on purpose:
 *  - tile.openstreetmap.org forbids bulk downloading.
 *  - Esri World Imagery, which scripts/maps/build_map_card.py uses, may only be
 *    taken offline through Esri's own packages and software. */
import { addProtocol, Map as MapView, setWorkerUrl } from "maplibre-gl";
import type { StyleSpecification } from "maplibre-gl";
import workerUrl from "maplibre-gl/dist/maplibre-gl-worker.mjs?worker&url";
import type { Gap, Renderer } from "./build";
import { type Block, type Bounds, type Kind, latAt, lonAt, punch, TILE_H, TILE_W, worldSpan } from "./grid";
import { type Budget, BuildError, Requests, Unanswered } from "./requests";
import { streetsStyle } from "./streets-style";

setWorkerUrl(workerUrl);

export interface Source {
	kind: Kind;
	name: string;
	/** The key that shows this picture on the deck's Map screen. */
	key: string;
	maxZoom: number;
	credit: { text: string; href: string }[];
	/** Goes on the card as a text file. */
	credits: string;
	/** Why this area cannot be built, or null when it can. */
	refuses(area: Bounds): string | null;
	/** What the page's own map shows. */
	preview(): Promise<StyleSpecification>;
	open(signal: AbortSignal): Promise<Renderer>;
}

function canvas2d(width: number, height: number): CanvasRenderingContext2D {
	const canvas = document.createElement("canvas");
	canvas.width = width;
	canvas.height = height;
	const context = canvas.getContext("2d", { willReadFrequently: true, alpha: false });
	if (!context) throw new BuildError("This browser could not open a drawing canvas.");
	return context;
}

/* Streets: OpenStreetMap data served by OpenFreeMap.
 *
 * https://openfreemap.org/tos/ : "Your app may let users download areas for
 * offline use if each download is: at most 3,000 tiles and at most 50 MB; made
 * with at most 4 parallel requests". Its FAQ says web apps need no special
 * User-Agent. The budget below is those numbers. The data is vector, so one
 * request covers many card tiles and the drawing happens here. */
const OPENFREEMAP = "https://tiles.openfreemap.org";
const GLYPHS = `${OPENFREEMAP}/fonts/{fontstack}/{range}.pbf`;
const OPENFREEMAP_BUDGET: Budget = {
	parallel: 4,
	requests: 3000,
	bytes: 50_000_000,
	spent: "This area needs more than the map server allows in one download (50 MB). Choose a smaller area or less detail.",
};
/** Drawn around each block and thrown away, so that names crossing the edge of
 *  a block are placed the same way on both sides. */
const MARGIN = 160;
const VECTOR_MAX_ZOOM = 14;

async function vectorTiles(get: (url: string) => Promise<ArrayBuffer | null>): Promise<string[]> {
	const body = await get(`${OPENFREEMAP}/planet`);
	if (!body) throw new Unanswered("no tile index");
	return (JSON.parse(new TextDecoder().decode(body)) as { tiles: string[] }).tiles;
}

/** MapLibre looks up custom URL schemes globally, and only one build runs at a
 *  time, so the running build puts its handler here. */
let answer: ((url: string) => Promise<ArrayBuffer>) | null = null;
addProtocol("mapcard", async ({ url }) => {
	if (!answer) throw new Error("no build is running");
	return { data: await answer(url.replace("mapcard://", "https://")) };
});

/** Resolves when drawing again could change something. Timers alone will not do:
 *  a hidden tab may run them once a minute, and a card takes hundreds of steps. */
function nextStep(map: MapView): Promise<void> {
	return new Promise((resolve) => {
		if (map.areTilesLoaded()) {
			const { port1, port2 } = new MessageChannel();
			port1.onmessage = () => {
				port1.close();
				resolve();
			};
			port2.postMessage(null);
			return;
		}
		const done = () => {
			clearTimeout(timer);
			map.off("data", done);
			map.off("error", done);
			resolve();
		};
		const timer = setTimeout(done, 200);
		map.on("data", done);
		map.on("error", done);
	});
}

async function openStreets(signal: AbortSignal): Promise<Renderer> {
	const requests = new Requests(OPENFREEMAP_BUDGET, signal);
	let tiles: string[];
	try {
		tiles = await vectorTiles((url) => requests.get(url));
	} catch (error) {
		if (error instanceof Unanswered) throw new BuildError("The map server did not answer. Try again.");
		throw error;
	}
	/** Vector tiles that never arrived. Card tiles over them are left off.
	 *  Kept for the whole build: MapLibre remembers a failed tile too, and does
	 *  not ask for it again when the next block needs it. */
	const lost = new Map<string, { zoom: number; x: number; y: number }>();
	answer = async (url) => {
		try {
			const body = await requests.get(url);
			lost.delete(url);
			return body ?? new ArrayBuffer(0);
		} catch (error) {
			if (error instanceof Unanswered) {
				const tile = url.match(/\/(\d+)\/(\d+)\/(\d+)\.pbf$/);
				if (tile) lost.set(url, { zoom: +tile[1], x: +tile[2], y: +tile[3] });
				// Without a font range every later name would be missing, and
				// nothing on the finished tile would show it.
				else requests.fatal ??= new BuildError("The names on the map did not load. Nothing was saved. Try again.");
			}
			throw error;
		}
	};

	const width = 4 * TILE_W + 2 * MARGIN;
	const height = 4 * TILE_H + 2 * MARGIN;
	const holder = document.createElement("div");
	holder.setAttribute("aria-hidden", "true");
	holder.style.cssText = `position:fixed;left:-${width * 2}px;top:0;width:${width}px;height:${height}px;visibility:hidden`;
	document.body.append(holder);

	const close = () => {
		answer = null;
		map?.remove();
		holder.remove();
	};
	let map: MapView | undefined;
	try {
		const viaBuild = (url: string) => url.replace("https://", "mapcard://");
		map = new MapView({
			container: holder,
			style: streetsStyle(tiles.map(viaBuild), viaBuild(GLYPHS)),
			interactive: false,
			attributionControl: false,
			pixelRatio: 1,
			fadeDuration: 0,
			// Without copies MapLibre slides the view back from the edges of the
			// world, and the picture would no longer line up with the grid.
			renderWorldCopies: true,
			refreshExpiredTiles: false,
			canvasContextAttributes: { antialias: true },
		});
	} catch {
		close();
		throw new BuildError("This browser could not start WebGL, which draws the map.");
	}
	const drawing = map;
	// Lost tiles are counted above; without a listener MapLibre logs each one.
	drawing.on("error", () => {});
	let idle = false;
	drawing.on("idle", () => {
		idle = true;
	});
	drawing.on("webglcontextlost", () => {
		requests.fatal ??= new BuildError("The browser stopped drawing the map. Nothing was saved. Try again.");
	});
	const output = canvas2d(width, height);

	return {
		async draw(block) {
			const left = block.x * TILE_W - MARGIN;
			const top = block.y * TILE_H - MARGIN;
			// MapLibre counts zoom in 512-pixel tiles, one less than the card.
			drawing.jumpTo({
				center: [lonAt(left + width / 2, block.zoom), latAt(top + height / 2, block.zoom)],
				zoom: block.zoom - 1,
			});
			const corner = drawing.project([lonAt(left + MARGIN, block.zoom), latAt(top + MARGIN, block.zoom)]);
			if (Math.abs(corner.x - MARGIN) > 0.05 || Math.abs(corner.y - MARGIN) > 0.05)
				throw new Error("the map does not line up with the card grid");
			idle = false;
			// Drawn by hand: browsers stop animation frames in a hidden tab, and
			// a build should carry on while its owner reads something else.
			for (;;) {
				requests.check();
				drawing.redraw();
				if (idle) break;
				await nextStep(drawing);
			}
			requests.check();
			output.drawImage(drawing.getCanvas(), 0, 0);
			const missing = [...lost.values()];
			return (x, y): Uint8ClampedArray | Gap => {
				const zoom = Math.min(block.zoom - 1, VECTOR_MAX_ZOOM);
				const size = worldSpan(block.zoom) / 2 ** zoom;
				const holed = missing.some(
					(m) =>
						m.zoom === zoom &&
						m.x * size < (x + 1) * TILE_W && (m.x + 1) * size > x * TILE_W &&
						m.y * size < (y + 1) * TILE_H && (m.y + 1) * size > y * TILE_H,
				);
				if (holed) return "unanswered";
				return output.getImageData(x * TILE_W - left, y * TILE_H - top, TILE_W, TILE_H).data;
			};
		},
		close,
	};
}

/* Satellite: aerial photographs from the US Geological Survey.
 *
 * https://www.usgs.gov/faqs/what-are-terms-uselicensing-map-services-and-data-national-map :
 * "There are no use restrictions on these services", and what is downloaded is
 * "free and in the public domain". It covers the United States down to zoom 16.
 * Alaska is left out because its photographs are commercially licensed. */
const USGS = "https://basemap.nationalmap.gov/arcgis/rest/services/USGSImageryOnly/MapServer/tile";
const USGS_BUDGET: Budget = { parallel: 4, requests: Infinity, bytes: Infinity, spent: "" };
const USGS_AREAS: Bounds[] = [
	{ west: -125, south: 24.3, east: -66.8, north: 49.5 },
	{ west: -160.6, south: 18.8, east: -154.7, north: 22.3 },
	{ west: -67.4, south: 17.6, east: -64.5, north: 18.6 },
];

export function insideUsgs(area: Bounds): boolean {
	return USGS_AREAS.some(
		(a) => area.west >= a.west && area.east <= a.east && area.south >= a.south && area.north <= a.north,
	);
}

async function openSatellite(signal: AbortSignal): Promise<Renderer> {
	const requests = new Requests(USGS_BUDGET, signal);
	const output = canvas2d(4 * TILE_W, 4 * TILE_H);
	return {
		async draw(block: Block) {
			const left = block.x * TILE_W;
			const top = block.y * TILE_H;
			const right = left + block.cols * TILE_W;
			const bottom = top + block.rows * TILE_H;
			const gaps = new Map<string, Gap>();
			const jobs: Promise<void>[] = [];
			for (let y = Math.floor(top / 256); y * 256 < bottom; y++) {
				for (let x = Math.floor(left / 256); x * 256 < right; x++) {
					jobs.push(
						(async () => {
							try {
								const body = await requests.get(`${USGS}/${block.zoom}/${y}/${x}`);
								if (!body) {
									gaps.set(`${x}_${y}`, "nothing-there");
									return;
								}
								const image = await createImageBitmap(new Blob([body]), { colorSpaceConversion: "none" });
								output.drawImage(image, x * 256 - left, y * 256 - top);
								image.close();
							} catch (error) {
								requests.check();
								// A damaged picture is as good as none.
								gaps.set(`${x}_${y}`, "unanswered");
							}
						})(),
					);
				}
			}
			const failed = (await Promise.allSettled(jobs)).find((job) => job.status === "rejected");
			if (failed) throw failed.reason;
			return (x, y): Uint8ClampedArray | Gap => {
				let gap: Gap | undefined;
				for (let ty = Math.floor((y * TILE_H) / 256); ty * 256 < (y + 1) * TILE_H; ty++) {
					for (let tx = Math.floor((x * TILE_W) / 256); tx * 256 < (x + 1) * TILE_W; tx++) {
						const found = gaps.get(`${tx}_${ty}`);
						if (found === "unanswered" || !gap) gap = found ?? gap;
					}
				}
				if (gap) return gap;
				const pixels = output.getImageData(x * TILE_W - left, y * TILE_H - top, TILE_W, TILE_H).data;
				punch(pixels);
				return pixels;
			};
		},
		close() {},
	};
}

export const STREETS: Source = {
	kind: "dark",
	name: "Streets",
	key: "D",
	maxZoom: 17,
	credit: [
		{ text: "OpenFreeMap", href: "https://openfreemap.org/" },
		{ text: "© OpenMapTiles", href: "https://openmaptiles.org/" },
		{ text: "Data from OpenStreetMap", href: "https://www.openstreetmap.org/copyright" },
	],
	credits: [
		"Street map (the dark folder)",
		"Map data (c) OpenStreetMap contributors, available under the Open Database License:",
		"https://www.openstreetmap.org/copyright",
		"Schema (c) OpenMapTiles, https://openmaptiles.org/",
		"Tiles from OpenFreeMap, https://openfreemap.org/",
		"Made at https://lilyshark.com/map-card/",
		"",
	].join("\r\n"),
	refuses: () => null,
	async preview() {
		const tiles = await vectorTiles(async (url) => {
			const response = await fetch(url);
			return response.ok ? response.arrayBuffer() : null;
		});
		return streetsStyle(tiles, GLYPHS);
	},
	open: openStreets,
};

export const SATELLITE: Source = {
	kind: "sat",
	name: "Satellite",
	key: "I",
	maxZoom: 16,
	credit: [{ text: "USGS The National Map: Orthoimagery, USDA", href: "https://www.usgs.gov/programs/national-geospatial-program/national-map" }],
	credits: [
		"Satellite picture (the sat folder)",
		"USDA, USGS The National Map: Orthoimagery. Public domain.",
		"https://www.usgs.gov/programs/national-geospatial-program/national-map",
		"Contrast raised for the T-Deck's screen.",
		"Made at https://lilyshark.com/map-card/",
		"",
	].join("\r\n"),
	refuses: (area) => (insideUsgs(area) ? null : "Satellite covers the United States only, without Alaska."),
	async preview() {
		return {
			version: 8,
			sources: {
				map: { type: "raster", tiles: [`${USGS}/{z}/{y}/{x}`], tileSize: 256, maxzoom: 16 },
			},
			layers: [
				{ id: "ground", type: "background", paint: { "background-color": "#171c22" } },
				{ id: "map", type: "raster", source: "map", paint: { "raster-fade-duration": 0 } },
			],
		};
	},
	open: openSatellite,
};

export const SOURCES = [STREETS, SATELLITE];
