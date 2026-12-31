import { blocksOf, countTiles, type Block, type Kind, TILE_BYTES, tilePath, toRgb565, type ZoomPlan } from "./grid";
import { BuildError } from "./requests";
import { ZipWriter } from "./zip";

/** Why a tile was left off the card. */
export type Gap = "unanswered" | "nothing-there";

/** Draws blocks of card tiles. See sources.ts for the real ones. */
export interface Renderer {
	/** RGBA pixels for the tile at (x, y), or the reason there are none. A tile
	 *  that is only partly drawn must come back as a gap, never as a picture. */
	draw(block: Block): Promise<(x: number, y: number) => Uint8ClampedArray | Gap>;
	close(): void;
}

export interface Card {
	zip: Blob;
	written: number;
	/** Tiles left off because the server did not answer. Worth another try. */
	unanswered: number;
	/** Tiles left off because the source has no picture of that place. */
	nothingThere: number;
}

export interface BuildOptions {
	kind: Kind;
	plans: ZoomPlan[];
	credits: string;
	signal: AbortSignal;
	open(): Promise<Renderer>;
	onProgress(done: number, total: number): void;
}

export async function buildCard(options: BuildOptions): Promise<Card> {
	const { kind, plans, signal, onProgress } = options;
	const total = countTiles(plans);
	const zip = new ZipWriter();
	const gaps: Record<Gap, number> = { unanswered: 0, "nothing-there": 0 };
	let written = 0;
	onProgress(0, total);
	const renderer = await options.open();
	try {
		for (const plan of plans) {
			for (const block of blocksOf(plan)) {
				signal.throwIfAborted();
				const tileAt = await renderer.draw(block);
				for (let y = block.y; y < block.y + block.rows; y++) {
					for (let x = block.x; x < block.x + block.cols; x++) {
						signal.throwIfAborted();
						const tile = tileAt(x, y);
						if (typeof tile === "string") {
							gaps[tile]++;
						} else {
							const bytes = toRgb565(tile);
							// The deck rejects a file of any other length.
							if (bytes.length !== TILE_BYTES) throw new Error("wrong tile size");
							await zip.add(tilePath(kind, plan.zoom, x, y), bytes);
							written++;
						}
						onProgress(written + gaps.unanswered + gaps["nothing-there"], total);
					}
				}
			}
		}
	} finally {
		renderer.close();
	}
	if (written === 0)
		throw new BuildError(
			gaps.unanswered > 0
				? "The map server did not answer. Nothing was built. Try again."
				: "There is no map of this area. Nothing was built.",
		);
	// The licences ask for credit wherever the map goes, and the deck's screen
	// has no room for it. The firmware only opens tile paths, so it ignores this.
	await zip.add(`maps/CREDITS-${kind}.txt`, new TextEncoder().encode(options.credits));
	return { zip: zip.finish(), written, unanswered: gaps.unanswered, nothingThere: gaps["nothing-there"] };
}
