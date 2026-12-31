/** The one way a build talks to a map server: a few requests at a time, a fixed
 *  budget, short retries, and a clear difference between "there is no map here"
 *  and "the server did not answer". */

/** Stops the whole build. The message is shown to the person as it is. */
export class BuildError extends Error {}

/** One request failed for good. The build goes on without what it held. */
export class Unanswered extends Error {}

export interface Budget {
	parallel: number;
	requests: number;
	bytes: number;
	/** Shown when a build would pass `requests` or `bytes`. */
	spent: string;
}

/** After this many failures in a row the server is down, not patchy. */
const FAILURES_IN_A_ROW = 6;
const RETRY_AFTER_MS = [600, 2000];

export class Requests {
	/** Set once the build cannot go on. Callers inside MapLibre have their
	 *  errors swallowed, so the renderer looks here after every frame. */
	fatal: BuildError | null = null;
	private running = 0;
	private waiting: (() => void)[] = [];
	private made = 0;
	private received = 0;
	private failedInARow = 0;

	constructor(
		private readonly budget: Budget,
		private readonly signal: AbortSignal,
		private readonly fetcher: typeof fetch = (...args) => fetch(...args),
		private readonly retryAfter = RETRY_AFTER_MS,
	) {}

	/** The body, or null where the server says it has nothing. */
	async get(url: string): Promise<ArrayBuffer | null> {
		await this.enter();
		try {
			for (let attempt = 0; ; attempt++) {
				this.check();
				if (this.made >= this.budget.requests) this.fail(this.budget.spent);
				this.made++;
				try {
					const body = await this.once(url);
					this.failedInARow = 0;
					return body;
				} catch (error) {
					this.check();
					if (!(error instanceof Unanswered)) throw error;
					if (attempt >= this.retryAfter.length) {
						if (++this.failedInARow >= FAILURES_IN_A_ROW)
							this.fail("The map server is not answering. Check your connection and try again.");
						throw error;
					}
					await this.pause(this.retryAfter[attempt]);
				}
			}
		} finally {
			this.running--;
			this.waiting.shift()?.();
		}
	}

	check(): void {
		this.signal.throwIfAborted();
		if (this.fatal) throw this.fatal;
	}

	private async once(url: string): Promise<ArrayBuffer | null> {
		let response: Response;
		let body: ArrayBuffer;
		try {
			response = await this.fetcher(url, {
				signal: AbortSignal.any([this.signal, AbortSignal.timeout(30_000)]),
			});
			if (response.status === 404 || response.status === 204) return null;
			if (!response.ok) throw new Unanswered(`HTTP ${response.status}`);
			body = await response.arrayBuffer();
		} catch (error) {
			if (error instanceof Unanswered) throw error;
			throw new Unanswered(String(error));
		}
		// Content-Length is the size on the wire; the body here is unpacked.
		this.received += Number(response.headers.get("content-length")) || body.byteLength;
		if (this.received > this.budget.bytes) this.fail(this.budget.spent);
		return body;
	}

	private fail(message: string): never {
		this.fatal ??= new BuildError(message);
		throw this.fatal;
	}

	private async enter(): Promise<void> {
		while (this.running >= this.budget.parallel)
			await new Promise<void>((resolve) => this.waiting.push(resolve));
		this.running++;
	}

	private pause(ms: number): Promise<void> {
		return new Promise((resolve) => {
			const done = () => {
				clearTimeout(timer);
				this.signal.removeEventListener("abort", done);
				resolve();
			};
			const timer = setTimeout(done, ms);
			this.signal.addEventListener("abort", done);
		});
	}
}
