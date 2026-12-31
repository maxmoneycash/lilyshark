/** A ZIP writer for files that arrive one at a time.
 *
 *  Finished bytes go into Blobs, which the browser can keep on disk, so the
 *  script's own memory stays at a few megabytes however large the card is.
 *  Plain ZIP is enough: MAX_TILES keeps a card far below 65,535 files and 4 GB. */

const CRC_TABLE = Uint32Array.from({ length: 256 }, (_, n) => {
	let c = n;
	for (let bit = 0; bit < 8; bit++) c = c & 1 ? 0xedb88320 ^ (c >>> 1) : c >>> 1;
	return c >>> 0;
});

export function crc32(bytes: Uint8Array): number {
	let crc = 0xffffffff;
	for (let i = 0; i < bytes.length; i++) crc = CRC_TABLE[(crc ^ bytes[i]) & 0xff] ^ (crc >>> 8);
	return (crc ^ 0xffffffff) >>> 0;
}

async function deflate(bytes: Uint8Array<ArrayBuffer>): Promise<Uint8Array<ArrayBuffer> | null> {
	if (typeof CompressionStream === "undefined") return null;
	let stream: CompressionStream;
	try {
		stream = new CompressionStream("deflate-raw");
	} catch {
		return null; // Older browsers have the class without this format.
	}
	// Written straight in rather than through a Blob: reading a Blob back goes by
	// way of the browser's main process, once per tile, and that can be slow.
	const writer = stream.writable.getWriter();
	const written = writer.write(bytes).then(() => writer.close());
	const packed = new Uint8Array(await new Response(stream.readable).arrayBuffer());
	await written;
	return packed;
}

const FLUSH_BYTES = 8 * 1024 * 1024;

export class ZipWriter {
	private done: Blob[] = [];
	private open: Uint8Array<ArrayBuffer>[] = [];
	private openBytes = 0;
	private central: Uint8Array<ArrayBuffer>[] = [];
	private offset = 0;
	private readonly stamp: { time: number; date: number };

	constructor(now = new Date()) {
		this.stamp = {
			time: (now.getHours() << 11) | (now.getMinutes() << 5) | (now.getSeconds() >> 1),
			date: ((now.getFullYear() - 1980) << 9) | ((now.getMonth() + 1) << 5) | now.getDate(),
		};
	}

	async add(path: string, bytes: Uint8Array<ArrayBuffer>): Promise<void> {
		const name = new TextEncoder().encode(path);
		const packed = await deflate(bytes);
		const smaller = packed !== null && packed.length < bytes.length;
		const body = smaller ? packed : bytes;

		// The fields the local and central headers share.
		const common = new DataView(new ArrayBuffer(26));
		common.setUint16(0, 20, true); // version needed
		common.setUint16(2, 0x0800, true); // names are UTF-8
		common.setUint16(4, smaller ? 8 : 0, true);
		common.setUint16(6, this.stamp.time, true);
		common.setUint16(8, this.stamp.date, true);
		common.setUint32(10, crc32(bytes), true);
		common.setUint32(14, body.length, true);
		common.setUint32(18, bytes.length, true);
		common.setUint16(22, name.length, true);
		const shared = new Uint8Array(common.buffer);

		const local = new Uint8Array(30 + name.length);
		new DataView(local.buffer).setUint32(0, 0x04034b50, true);
		local.set(shared, 4);
		local.set(name, 30);

		const entry = new Uint8Array(46 + name.length);
		const view = new DataView(entry.buffer);
		view.setUint32(0, 0x02014b50, true);
		view.setUint16(4, 20, true); // version made by
		entry.set(shared, 6);
		view.setUint32(42, this.offset, true);
		entry.set(name, 46);
		this.central.push(entry);

		this.push(local);
		this.push(body);
	}

	finish(): Blob {
		const start = this.offset;
		const count = this.central.length;
		for (const entry of this.central) this.push(entry);
		const end = new DataView(new ArrayBuffer(22));
		end.setUint32(0, 0x06054b50, true);
		end.setUint16(8, count, true);
		end.setUint16(10, count, true);
		end.setUint32(12, this.offset - start, true);
		end.setUint32(16, start, true);
		this.push(new Uint8Array(end.buffer));
		this.flush();
		return new Blob(this.done, { type: "application/zip" });
	}

	private push(bytes: Uint8Array<ArrayBuffer>): void {
		this.open.push(bytes);
		this.openBytes += bytes.length;
		this.offset += bytes.length;
		if (this.openBytes >= FLUSH_BYTES) this.flush();
	}

	private flush(): void {
		this.done.push(new Blob(this.open));
		this.open = [];
		this.openBytes = 0;
	}
}
