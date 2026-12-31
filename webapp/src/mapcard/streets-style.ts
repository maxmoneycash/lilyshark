import type { LayerSpecification, StyleSpecification } from "maplibre-gl";

/** The dark street map as the deck shows it, on a 2.8 inch screen outdoors: few
 *  colours, roads brighter than the ground, type no smaller than 11 pixels.
 *  Data layers follow the OpenMapTiles schema. The preview and the card use the
 *  same style, so what is on the page is what lands on the card. */

const road = (
	id: string,
	classes: string[],
	color: string,
	widths: [number, number][],
	minzoom = 0,
): LayerSpecification => ({
	id,
	type: "line",
	source: "map",
	"source-layer": "transportation",
	minzoom,
	filter: ["all", ["==", ["geometry-type"], "LineString"], ["in", ["get", "class"], ["literal", classes]]],
	layout: { "line-cap": "round", "line-join": "round" },
	paint: {
		"line-color": color,
		"line-width": ["interpolate", ["exponential", 1.5], ["zoom"], ...widths.flat()] as never,
	},
});

const NAME = ["coalesce", ["get", "name:en"], ["get", "name:latin"], ["get", "name"]] as never;

/** Country borders are level 2, states and regions level 4. */
const border = (level: number) =>
	["all", ["<=", ["coalesce", ["get", "admin_level"], 99], level], ["!=", ["get", "maritime"], 1]] as never;

const place = (
	id: string,
	classes: string[],
	size: number,
	minzoom: number,
	maxzoom: number,
): LayerSpecification => ({
	id,
	type: "symbol",
	source: "map",
	"source-layer": "place",
	minzoom,
	maxzoom,
	filter: ["in", ["get", "class"], ["literal", classes]],
	layout: {
		"text-field": NAME,
		"text-font": ["Noto Sans Bold"],
		"text-size": size,
		"text-max-width": 8,
		"symbol-sort-key": ["coalesce", ["get", "rank"], 99],
	},
	paint: { "text-color": "#e4e8ec", "text-halo-color": "#0d1115", "text-halo-width": 1.5 },
});

export function streetsStyle(tiles: string[], glyphs: string): StyleSpecification {
	return {
		version: 8,
		glyphs,
		sources: { map: { type: "vector", tiles, minzoom: 0, maxzoom: 14 } },
		layers: [
			{ id: "ground", type: "background", paint: { "background-color": "#171c22" } },
			{
				id: "green",
				type: "fill",
				source: "map",
				"source-layer": "landcover",
				filter: ["in", ["get", "class"], ["literal", ["wood", "grass"]]],
				paint: { "fill-color": "#1b2723", "fill-antialias": false },
			},
			{
				id: "park",
				type: "fill",
				source: "map",
				"source-layer": "park",
				paint: { "fill-color": "#1d2b26", "fill-antialias": false },
			},
			{
				id: "water",
				type: "fill",
				source: "map",
				"source-layer": "water",
				filter: ["!=", ["get", "brunnel"], "tunnel"],
				paint: { "fill-color": "#26475e" },
			},
			{
				id: "waterway",
				type: "line",
				source: "map",
				"source-layer": "waterway",
				filter: ["!=", ["get", "brunnel"], "tunnel"],
				paint: {
					"line-color": "#26475e",
					"line-width": ["interpolate", ["linear"], ["zoom"], 8, 0.6, 16, 3],
				},
			},
			{
				id: "building",
				type: "fill",
				source: "map",
				"source-layer": "building",
				minzoom: 13,
				paint: { "fill-color": "#28303a", "fill-outline-color": "#3b4652" },
			},
			{
				id: "border",
				type: "line",
				source: "map",
				"source-layer": "boundary",
				filter: ["step", ["zoom"], border(2), 4, border(4)],
				paint: { "line-color": "#7d6a86", "line-width": 1, "line-dasharray": [4, 2] },
			},
			{
				...road("path", ["path", "track"], "#53606d", [[13, 0.7], [18, 3]], 13),
			} as LayerSpecification,
			road("rail", ["rail", "transit"], "#665a70", [[10, 0.6], [18, 3]], 10),
			road("minor", ["minor", "service"], "#4a5663", [[11, 0.5], [13, 1.2], [18, 14]], 11),
			road("middling", ["secondary", "tertiary"], "#667584", [[8, 0.5], [12, 1.6], [18, 18]], 8),
			road("major", ["primary", "trunk"], "#8493a2", [[6, 0.6], [12, 2.2], [18, 22]], 6),
			road("motorway", ["motorway"], "#c09a5b", [[5, 0.8], [12, 2.8], [18, 26]], 5),
			{
				id: "water-name",
				type: "symbol",
				source: "map",
				"source-layer": "water_name",
				filter: ["==", ["geometry-type"], "Point"],
				layout: { "text-field": NAME, "text-font": ["Noto Sans Italic"], "text-size": 12, "text-max-width": 7 },
				paint: { "text-color": "#9cc3dc", "text-halo-color": "#1a3344", "text-halo-width": 1 },
			},
			{
				id: "road-name",
				type: "symbol",
				source: "map",
				"source-layer": "transportation_name",
				minzoom: 13,
				filter: ["!=", ["get", "class"], "path"],
				layout: {
					"symbol-placement": "line",
					"symbol-spacing": 220,
					"text-field": NAME,
					"text-font": ["Noto Sans Regular"],
					"text-size": 11,
				},
				paint: { "text-color": "#c8d0d8", "text-halo-color": "#12171c", "text-halo-width": 1.5 },
			},
			{
				id: "road-number",
				type: "symbol",
				source: "map",
				"source-layer": "transportation_name",
				minzoom: 8,
				maxzoom: 13,
				filter: ["in", ["get", "class"], ["literal", ["motorway", "trunk", "primary"]]],
				layout: {
					"symbol-placement": "line",
					"symbol-spacing": 260,
					"text-field": ["get", "ref"],
					"text-font": ["Noto Sans Bold"],
					"text-size": 11,
					"text-rotation-alignment": "viewport",
				},
				paint: { "text-color": "#e8cf9f", "text-halo-color": "#12171c", "text-halo-width": 1.5 },
			},
			place("hamlet", ["hamlet", "neighbourhood", "suburb", "quarter"], 11, 11, 16),
			place("village", ["village"], 11, 9, 16),
			place("town", ["town"], 12, 7, 15),
			place("city", ["city"], 14, 3, 14),
			place("country", ["country"], 13, 0, 5),
		],
	};
}
