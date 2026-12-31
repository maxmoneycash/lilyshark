import { Map as MapView } from "maplibre-gl";
import "maplibre-gl/dist/maplibre-gl.css";
import { useEffect, useRef, useState } from "react";
import { type Bounds, MAX_LATITUDE } from "./grid";
import type { Source } from "./sources";

const icon = (d: string) => (
	<svg width="20" height="20" viewBox="0 0 24 24" fill="none" stroke="currentColor" strokeWidth="1.8" strokeLinecap="round" strokeLinejoin="round" aria-hidden="true">
		<path d={d} />
	</svg>
);

/** The map with a fixed frame over it. The frame is the area: people move the
 *  map under it, which is one gesture on a phone and the arrow keys on a
 *  keyboard, and leaves no small handles to catch. */
export function AreaMap({
	source,
	locked,
	size,
	onArea,
}: {
	source: Source;
	/** While a card is being built the area must not change under it. */
	locked: boolean;
	size: string;
	onArea(area: Bounds): void;
}) {
	const holder = useRef<HTMLDivElement>(null);
	const frame = useRef<HTMLDivElement>(null);
	const map = useRef<MapView>();
	const report = useRef(onArea);
	report.current = onArea;
	const [problem, setProblem] = useState("");
	const [locating, setLocating] = useState(false);

	useEffect(() => {
		if (!holder.current) return;
		let view: MapView;
		try {
			view = new MapView({
				container: holder.current,
				style: { version: 8, sources: {}, layers: [] },
				center: [0, 25],
				zoom: 1,
				minZoom: 0.5,
				maxZoom: 17,
				// Keeps the place in the address, so a reload or a shared link
				// opens on the same area.
				hash: "map",
				renderWorldCopies: false,
				attributionControl: false,
				dragRotate: false,
				pitchWithRotate: false,
				touchPitch: false,
				fadeDuration: 0,
			});
		} catch {
			setProblem("This browser could not start WebGL, which draws the map.");
			return;
		}
		view.touchZoomRotate.disableRotation();
		view.keyboard.disableRotation();
		view.getCanvas().setAttribute("aria-label", "Map. Arrow keys move it, plus and minus zoom. The frame is the area on your card.");
		map.current = view;

		const measure = () => {
			if (!frame.current || !holder.current) return;
			const outer = holder.current.getBoundingClientRect();
			const inner = frame.current.getBoundingClientRect();
			const a = view.unproject([inner.left - outer.left, inner.top - outer.top]);
			const b = view.unproject([inner.right - outer.left, inner.bottom - outer.top]);
			const lat = (v: number) => Math.max(-MAX_LATITUDE, Math.min(MAX_LATITUDE, v));
			const lon = (v: number) => Math.max(-180, Math.min(180, v));
			report.current({ west: lon(a.lng), north: lat(a.lat), east: lon(b.lng), south: lat(b.lat) });
		};
		view.on("move", measure);
		view.on("resize", measure);
		measure();
		return () => {
			map.current = undefined;
			view.remove();
		};
	}, []);

	useEffect(() => {
		let current = true;
		setProblem("");
		source.preview().then(
			(style) => {
				if (current) map.current?.setStyle(style);
			},
			() => {
				if (current) setProblem("The map did not load. Check your connection and reload the page.");
			},
		);
		return () => {
			current = false;
		};
	}, [source]);

	useEffect(() => {
		const view = map.current;
		if (!view) return;
		for (const control of [view.dragPan, view.scrollZoom, view.keyboard, view.doubleClickZoom, view.touchZoomRotate])
			locked ? control.disable() : control.enable();
		view.touchZoomRotate.disableRotation();
	}, [locked]);

	const locate = () => {
		if (!navigator.geolocation) {
			setProblem("This browser cannot share a location. Move the map instead.");
			return;
		}
		setLocating(true);
		setProblem("");
		navigator.geolocation.getCurrentPosition(
			({ coords }) => {
				setLocating(false);
				map.current?.jumpTo({ center: [coords.longitude, coords.latitude], zoom: 10 });
			},
			(error) => {
				setLocating(false);
				setProblem(
					error.code === error.PERMISSION_DENIED
						? "Location is turned off for this page. Move the map instead."
						: "Your location could not be found. Move the map instead.",
				);
			},
			{ timeout: 15_000, maximumAge: 600_000 },
		);
	};

	return (
		<section className="area" aria-label="Area">
			<div className="area-map" ref={holder} />
			<div className="area-frame" ref={frame} aria-hidden="true">
				<span>{size}</span>
			</div>
			<div className="area-buttons">
				<button type="button" disabled={locked} aria-label="Zoom in" onClick={() => map.current?.zoomIn()}>
					{icon("M12 5v14M5 12h14")}
				</button>
				<button type="button" disabled={locked} aria-label="Zoom out" onClick={() => map.current?.zoomOut()}>
					{icon("M5 12h14")}
				</button>
				<button type="button" disabled={locked || locating} aria-label="Go to my location" onClick={locate}>
					{icon("M12 2v4M12 18v4M2 12h4M18 12h4M18 12a6 6 0 1 1-12 0 6 6 0 0 1 12 0Z")}
				</button>
			</div>
			{problem && (
				<p className="area-problem" role="alert">
					{problem}
				</p>
			)}
			<p className="area-credit">
				{source.credit.map((item) => (
					<a key={item.href} href={item.href} target="_blank" rel="noreferrer">
						{item.text}
					</a>
				))}
			</p>
		</section>
	);
}
