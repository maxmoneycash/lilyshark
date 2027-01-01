import assert from "node:assert/strict";
import { execFileSync } from "node:child_process";
import { mkdtempSync, readFileSync, rmSync, writeFileSync } from "node:fs";
import { tmpdir } from "node:os";
import { join } from "node:path";
import { test } from "node:test";
import { buildCard, type Gap, type Renderer } from "./build";
import { TILE_BYTES, TILE_H, TILE_W } from "./grid";
import { type Budget, BuildError, Requests, Unanswered } from "./requests";
import { crc32 } from "./zip";

const plans = [{ zoom: 9, x0: 81, x1: 86, y0: 246, y1: 247 }];
const picture = (red: number) => {
	const pixels = new Uint8ClampedArray(TILE_W * TILE_H * 4).fill(255);
	for (let i = 0; i < pixels.length; i += 4) pixels[i] = red;
	return pixels;
};

function options(tile: (x: number, y: number) => Uint8ClampedArray | Gap, signal = new AbortController().signal) {
	const log = { closed: 0, progress: [] as number[] };
	const renderer: Renderer = { draw: async () => tile, close: () => void log.closed++ };
	return {
		log,
		options: {
			kind: "dark" as const, plans, credits: "credit", signal,
			open: async () => renderer,
			onProgress: (done: number) => void log.progress.push(done),
		},
	};
}

test("unzip reads the card, with maps/ at its root", async () => {
	const { options: o, log } = options((x) => picture(x));
	const card = await buildCard(o);
	assert.equal(card.written, 12);
	assert.equal(log.closed, 1);
	assert.equal(log.progress.at(-1), 12);
	const folder = mkdtempSync(join(tmpdir(), "map-card-"));
	try {
		const file = join(folder, "card.zip");
		writeFileSync(file, Buffer.from(await card.zip.arrayBuffer()));
		execFileSync("unzip", ["-q", file, "-d", folder]);
		const names = execFileSync("unzip", ["-Z1", file], { encoding: "utf8" }).trim().split("\n");
		assert.equal(names.length, 13);
		assert.ok(names.every((name) => name.startsWith("maps/")));
		const tile = readFileSync(join(folder, "maps/dark/z9/86_247.rgb565"));
		assert.equal(tile.length, TILE_BYTES);
		assert.equal(tile.readUInt16LE(0), ((86 & 0xf8) << 8) | 0x07ff);
	} finally {
		rmSync(folder, { recursive: true });
	}
});

test("missing tiles are left off and counted, never filled in", async () => {
	const { options: o } = options((x) => (x === 81 ? "unanswered" : x === 82 ? "nothing-there" : picture(9)));
	const card = await buildCard(o);
	assert.deepEqual([card.written, card.unanswered, card.nothingThere], [8, 2, 2]);
	const bytes = Buffer.from(await card.zip.arrayBuffer());
	assert.ok(!bytes.includes("81_246"));
	assert.ok(bytes.includes("83_246"));
});

test("a card with nothing on it is an error", async () => {
	await assert.rejects(buildCard(options(() => "unanswered").options), /did not answer/);
	await assert.rejects(buildCard(options(() => "nothing-there").options), /no map of this area/);
});

test("cancelling stops the build and closes the renderer", async () => {
	const abort = new AbortController();
	const { options: o, log } = options((x) => {
		if (x === 83) abort.abort();
		return picture(1);
	}, abort.signal);
	await assert.rejects(buildCard(o), { name: "AbortError" });
	assert.equal(log.closed, 1);
});

test("crc32 check value", () => {
	assert.equal(crc32(new TextEncoder().encode("123456789")), 0xcbf43926);
});

const budget: Budget = { parallel: 4, requests: 100, bytes: 1000, spent: "too much" };
const never = new AbortController().signal;

test("no more than the allowed number of requests at once", async () => {
	let running = 0;
	let most = 0;
	const requests = new Requests(budget, never, async () => {
		most = Math.max(most, ++running);
		await new Promise((resolve) => setTimeout(resolve, 2));
		running--;
		return new Response("x");
	});
	await Promise.all(Array.from({ length: 30 }, (_, i) => requests.get(`u${i}`)));
	assert.equal(most, 4);
});

test("retries, then gives up on one tile without stopping the build", async () => {
	let calls = 0;
	const requests = new Requests(budget, never, async (url) => {
		calls++;
		return url === "bad" ? new Response("", { status: 503 }) : new Response("ok");
	}, [0, 0]);
	await assert.rejects(requests.get("bad"), Unanswered);
	assert.equal(calls, 3);
	assert.equal((await requests.get("good"))?.byteLength, 2);
	assert.equal(requests.fatal, null);
});

test("404 means there is no map there, and is not retried", async () => {
	let calls = 0;
	const requests = new Requests(budget, never, async () => {
		calls++;
		return new Response("", { status: 404 });
	});
	assert.equal(await requests.get("sea"), null);
	assert.equal(calls, 1);
});

test("a dead server and a spent budget both stop the build", async () => {
	const dead = new Requests(budget, never, async () => { throw new TypeError("offline"); }, []);
	for (let i = 0; i < 5; i++) await assert.rejects(dead.get("u"), Unanswered);
	await assert.rejects(dead.get("u"), BuildError);

	// The size on the wire counts, not the size once unpacked.
	const wire = new Requests(budget, never, async () => new Response("x".repeat(900), { headers: { "content-length": "400" } }));
	await wire.get("a");
	await wire.get("b");
	await assert.rejects(wire.get("c"), /too much/);

	const count = new Requests({ ...budget, requests: 2 }, never, async () => new Response("x"));
	await count.get("a");
	await count.get("b");
	await assert.rejects(count.get("c"), /too much/);
});
