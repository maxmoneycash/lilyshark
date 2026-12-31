import { useEffect, useMemo, useRef, useState } from "react";
import { AreaMap } from "./AreaMap";
import { buildCard, type Card } from "./build";
import { type Bounds, countTiles, MAX_TILES, MIN_ZOOM, planCard, TILE_BYTES } from "./grid";
import { BuildError } from "./requests";
import { SOURCES, STREETS } from "./sources";

/** How close the deck can zoom and still have a picture. */
const DETAILS = [
	{ name: "Towns", maxZoom: 13 },
	{ name: "Roads", maxZoom: 15 },
	{ name: "Buildings", maxZoom: 17 },
];

type Job =
	| { state: "idle" }
	| { state: "building"; done: number; total: number }
	| { state: "built"; card: Card; url: string; file: string }
	| { state: "failed"; message: string };

const number = (value: number) => Math.round(value).toLocaleString("en-US");

export function megabytes(tiles: number): string {
	const mb = (tiles * TILE_BYTES) / 1e6;
	return mb >= 1000 ? `${number(mb / 1000)} GB` : `${mb < 10 ? mb.toFixed(1) : number(mb)} MB`;
}

export function areaSize(area: Bounds): string {
	const middle = ((area.north + area.south) / 2) * (Math.PI / 180);
	const wide = (area.east - area.west) * 111.32 * Math.cos(middle);
	const tall = (area.north - area.south) * 110.54;
	const show = (km: number) => (km < 10 ? km.toFixed(1) : number(km));
	return `${show(wide)} × ${show(tall)} km`;
}

const tilesWord = (count: number) => `${number(count)} ${count === 1 ? "tile" : "tiles"}`;

export function MapCard() {
	const [source, setSource] = useState(STREETS);
	const [detail, setDetail] = useState(DETAILS[1]);
	const [area, setArea] = useState<Bounds | null>(null);
	const [job, setJob] = useState<Job>({ state: "idle" });
	const stop = useRef<AbortController>();
	const building = job.state === "building";

	const choices = useMemo(
		() =>
			DETAILS.map((choice) => {
				const maxZoom = Math.min(choice.maxZoom, source.maxZoom);
				const plans = area ? planCard(area, maxZoom) : [];
				return { choice, maxZoom, plans, tiles: countTiles(plans) };
			}),
		[area, source],
	);
	const chosen = choices.find((item) => item.choice === detail) ?? choices[1];
	const refusal = area && source.refuses(area);
	const tooBig = chosen.tiles > MAX_TILES;
	const ready = area !== null && !refusal && !tooBig;

	useEffect(() => () => stop.current?.abort(), []);

	// A built card describes the area it was built for, so it goes when that does.
	const forget = () => {
		setJob((current) => {
			if (current.state === "building") return current;
			if (current.state === "built") URL.revokeObjectURL(current.url);
			return current.state === "idle" ? current : { state: "idle" };
		});
	};

	const save = (url: string, file: string) => {
		const link = document.createElement("a");
		link.href = url;
		link.download = file;
		link.click();
	};

	const build = async () => {
		if (!ready || building) return;
		forget();
		const abort = new AbortController();
		stop.current = abort;
		setJob({ state: "building", done: 0, total: chosen.tiles });
		try {
			const card = await buildCard({
				kind: source.kind,
				plans: chosen.plans,
				credits: source.credits,
				signal: abort.signal,
				open: () => source.open(abort.signal),
				onProgress: (done, total) => setJob({ state: "building", done, total }),
			});
			const url = URL.createObjectURL(card.zip);
			const file = `lilyshark-map-card-${source.name.toLowerCase()}.zip`;
			setJob({ state: "built", card, url, file });
			// With holes in it, saving is the person's decision.
			if (card.unanswered === 0) save(url, file);
		} catch (error) {
			if (abort.signal.aborted) {
				setJob({ state: "idle" });
				return;
			}
			if (!(error instanceof BuildError)) console.error(error);
			setJob({
				state: "failed",
				message: error instanceof BuildError ? error.message : "The card could not be built. Nothing was saved.",
			});
		}
	};

	return (
		<div className="card-page">
			<header>
				<a className="brand" href="/">
					Lilyshark
				</a>
				<h1>Make a map card</h1>
				<p>Offline maps for your T-Deck</p>
			</header>
			<main>
				<AreaMap
					source={source}
					locked={building}
					size={area ? areaSize(area) : ""}
					onArea={(next) => {
						setArea(next);
						forget();
					}}
				/>
				<div className="panel">
					<fieldset disabled={building}>
						<legend>Map</legend>
						<div className="pair">
							{SOURCES.map((item) => (
								<label key={item.kind} className="choice">
									<input
										type="radio"
										name="map"
										checked={source === item}
										onChange={() => {
											setSource(item);
											forget();
										}}
									/>
									<span>{item.name}</span>
								</label>
							))}
						</div>
					</fieldset>
					<fieldset disabled={building}>
						<legend>Closest detail</legend>
						{choices.map(({ choice, tiles }) => (
							<label key={choice.name} className="choice row">
								<input
									type="radio"
									name="detail"
									checked={detail === choice}
									onChange={() => {
										setDetail(choice);
										forget();
									}}
								/>
								<span>{choice.name}</span>
								<span className="size">{refusal ? "–" : tiles > MAX_TILES ? "Too big" : megabytes(tiles)}</span>
							</label>
						))}
					</fieldset>

					<div className="action" aria-busy={building}>
						{job.state === "building" ? (
							<>
								<p className="total" id="progress-text">
									<strong>
										{number(job.done)} of {number(job.total)}
									</strong>{" "}
									tiles
								</p>
								<progress max={job.total} value={job.done} aria-labelledby="progress-text" />
								<button type="button" className="quiet" onClick={() => stop.current?.abort()}>
									Cancel
								</button>
							</>
						) : job.state === "built" ? (
							<Built
								card={job.card}
								onSave={() => save(job.url, job.file)}
								onRetry={build}
							/>
						) : (
							<>
								<p className="total" id="card-total">
									{refusal ??
										(tooBig ? (
											<>Too big. One download holds {number(MAX_TILES)} tiles ({megabytes(MAX_TILES)}). Zoom in or choose less detail.</>
										) : (
											<>
												<strong>{megabytes(chosen.tiles)}</strong> on the card
												<small>
													{tilesWord(chosen.tiles)}, zoom {MIN_ZOOM} to {chosen.maxZoom}
												</small>
											</>
										))}
								</p>
								{job.state === "failed" && (
									<p className="problem" role="alert">
										{job.message}
									</p>
								)}
								<button type="button" className="go" disabled={!ready} aria-describedby="card-total" onClick={build}>
									Download
								</button>
							</>
						)}
					</div>

					<ol>
						<li>
							Unzip it. Copy the <b>maps</b> folder to the top level of the microSD card. If the card already has one, merge
							them.
						</li>
						<li>
							Start the T-Deck with the card in. Open Map and press <kbd>{source.key}</kbd>.
						</li>
					</ol>
				</div>
			</main>
		</div>
	);
}

function Built({ card, onSave, onRetry }: { card: Card; onSave(): void; onRetry(): void }) {
	const holes = card.unanswered > 0;
	return (
		<>
			<div role="status">
				<p className="total">
					<strong>{holes ? "Some tiles are missing" : "Download ready"}</strong>
				</p>
				{holes && (
					<p className="problem">
						The map server did not answer for {number(card.unanswered)} of{" "}
						{tilesWord(card.written + card.unanswered + card.nothingThere)}. The deck draws its plain chart there.
					</p>
				)}
				{card.nothingThere > 0 && (
					<p className="note">{tilesWord(card.nothingThere)} left out: no photograph exists there.</p>
				)}
			</div>
			{holes && (
				<button type="button" className="go" onClick={onRetry}>
					Try again
				</button>
			)}
			<button type="button" className="quiet" onClick={onSave}>
				{holes ? "Save it anyway" : "Save again"}
			</button>
		</>
	);
}
