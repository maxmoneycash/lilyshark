import { useCallback, useEffect, useRef, useState } from "react";
import {
	MODEL_URL,
	PART_IDS,
	PARTS,
	type PartId,
	SECTION_IDS,
	SECTIONS,
	type Selection,
} from "./model";
import { type AnatomyViewer, mountAnatomy, type ViewState } from "./scene";

const INITIAL: ViewState = {
	section: "board",
	selection: "overview",
	explode: 1,
	isolated: false,
	fullDevice: false,
};

export function Anatomy() {
	const canvas = useRef<HTMLCanvasElement>(null);
	const viewer = useRef<AnatomyViewer>();
	const pins = useRef<Partial<Record<PartId, HTMLButtonElement>>>({});
	const lines = useRef<Partial<Record<PartId, SVGPathElement>>>({});
	const [view, setView] = useState<ViewState>(INITIAL);
	const [status, setStatus] = useState<"loading" | "ready" | "error">(
		"loading",
	);
	const [progress, setProgress] = useState(0);
	const [moving, setMoving] = useState(false);
	const [error, setError] = useState("");
	const [attempt, setAttempt] = useState(0);
	const nextSide = useRef<"front" | "rear">();
	const ready = status === "ready";
	const selected = view.selection === "overview" ? null : PARTS[view.selection];

	const select = useCallback((selection: Selection) => {
		setView((previous) => ({
			...previous,
			selection,
			section:
				selection === "overview" ? previous.section : PARTS[selection].section,
			explode: 1,
			isolated: selection === "overview" ? false : previous.isolated,
			fullDevice: false,
		}));
	}, []);

	// biome-ignore lint/correctness/useExhaustiveDependencies: attempt explicitly recreates the GPU scene after a load failure.
	useEffect(() => {
		if (!canvas.current) return;
		setStatus("loading");
		setProgress(0);
		setMoving(false);
		try {
			const labels = Object.fromEntries(
				PART_IDS.map((id) => {
					const button = pins.current[id],
						line = lines.current[id];
					if (!button || !line) throw new Error("Missing model label");
					return [id, { button, line }];
				}),
			) as Parameters<typeof mountAnatomy>[1];
			viewer.current = mountAnatomy(canvas.current, labels, {
				ready: () => setStatus("ready"),
				progress: setProgress,
				moving: setMoving,
				error: (message) => {
					setError(message);
					setStatus("error");
				},
				select,
			});
		} catch {
			setError(
				"This browser could not start the 3D view. Try reloading or enabling graphics acceleration.",
			);
			setStatus("error");
		}
		return () => {
			viewer.current?.dispose();
			viewer.current = undefined;
		};
	}, [attempt, select]);

	// biome-ignore lint/correctness/useExhaustiveDependencies: restore controls when a retry mounts a fresh scene.
	useEffect(() => {
		viewer.current?.configure(view);
		if (nextSide.current) {
			viewer.current?.view(nextSide.current);
			nextSide.current = undefined;
		}
	}, [view, attempt]);

	function explode(value: number) {
		setView({
			section: view.section,
			selection: "overview",
			explode: value,
			isolated: false,
			fullDevice: false,
		});
	}

	return (
		<div className="anatomy-app">
			<a className="skip-link" href="#anatomy-controls">
				Skip to model controls
			</a>
			<header className="anatomy-header">
				<a className="anatomy-brand" href="/" aria-label="Lilyshark home">
					lilyshark<span aria-hidden="true">↗</span>
				</a>
				<span className="anatomy-section">
					Hardware studies <span>/</span> 01
				</span>
				<a className="anatomy-home" href="/#intro">
					Back to Lilyshark <span aria-hidden="true">↗</span>
				</a>
			</header>

			<main className="anatomy-main">
				<div className="anatomy-heading">
					<div>
						<p className="eyebrow">The anatomy of a handheld</p>
						<h1>Inside the T-Deck Plus.</h1>
					</div>
					<p>
						Take it apart. <br />
						Get closer to what makes it work.
					</p>
				</div>

				<div className="anatomy-workbench">
					<section
						className="anatomy-stage"
						aria-label="Interactive T-Deck Plus model"
						aria-busy={!ready && status !== "error"}
					>
						<div className="stage-caption" aria-hidden="true">
							<span>FIG. 01</span>
							<span>
								{selected ? selected.component : "T-DECK PLUS"}
								<i>
									{view.isolated
										? "Component isolated"
										: moving
											? "Moving assemblies"
											: view.explode === 0
												? "Assembled"
												: view.explode === 1
													? "Exploded assembly"
													: "Opening assembly"}
								</i>
							</span>
						</div>
						<canvas
							key={attempt}
							ref={canvas}
							tabIndex={ready ? 0 : -1}
							role="img"
							aria-label="3D T-Deck Plus. Drag to rotate; scroll or pinch to zoom. When focused, use arrow keys to rotate, plus and minus to zoom, and zero to reframe."
							aria-describedby="model-help"
						/>
						<svg className="anatomy-leaders" aria-hidden="true">
							{PART_IDS.map((id) => (
								<path
									key={id}
									ref={(el) => {
										if (el) lines.current[id] = el;
									}}
								/>
							))}
						</svg>
						<div className="anatomy-pins">
							{PART_IDS.map((id) => (
								<button
									type="button"
									key={id}
									hidden
									ref={(el) => {
										if (el) pins.current[id] = el;
									}}
									onClick={() => select(id)}
									aria-label={`Focus ${PARTS[id].title}`}
									title={PARTS[id].component}
									aria-pressed={view.selection === id}
								>
									{PARTS[id].number}
								</button>
							))}
						</div>
						{status === "loading" && (
							<output className="anatomy-load">
								<span className="load-mark" aria-hidden="true">
									◈
								</span>
								<strong>Opening the handset</strong>
								<span>
									{progress < 0.95
										? `Loading model${progress > 0 ? ` · ${Math.round(progress * 100)}%` : ""}`
										: "Preparing materials"}
								</span>
								<progress
									value={progress}
									max={1}
									aria-label="Model loading progress"
								/>
							</output>
						)}
						{status === "error" && (
							<div className="anatomy-load anatomy-error" role="alert">
								<strong>Couldn’t open the 3D model</strong>
								<span>{error}</span>
								<button
									type="button"
									onClick={() => setAttempt((value) => value + 1)}
								>
									Reload model
								</button>
								<a href={MODEL_URL} download>
									Download the model instead ↗
								</a>
							</div>
						)}
						<div className="stage-bottom">
							<span id="model-help">
								Drag to rotate <b>·</b> Scroll or pinch to zoom
							</span>
							<fieldset className="zoom-controls" aria-label="Zoom controls">
								<button
									type="button"
									disabled={!ready}
									onClick={() => viewer.current?.zoom(false)}
									aria-label="Zoom out"
								>
									−
								</button>
								<button
									type="button"
									disabled={!ready}
									onClick={() => viewer.current?.zoom(true)}
									aria-label="Zoom in"
								>
									+
								</button>
							</fieldset>
						</div>
					</section>

					<aside className="anatomy-inspector" aria-label="Component inspector">
						<div className="inspector-intro">
							<span className="eyebrow">Explore the systems</span>
							<button
								type="button"
								className="text-button"
								disabled={!ready}
								aria-pressed={view.selection === "overview"}
								onClick={() => select("overview")}
							>
								Overview ↗
							</button>
						</div>
						<div className="anatomy-parts">
							<fieldset
								className="part-sections"
								aria-label="Explore an assembly"
							>
								{SECTION_IDS.map((section) => (
									<button
										type="button"
										key={section}
										disabled={!ready}
										aria-pressed={view.section === section}
										onClick={() => setView({ ...INITIAL, section })}
									>
										{SECTIONS[section].title}
									</button>
								))}
							</fieldset>
							{PART_IDS.filter((id) => PARTS[id].section === view.section).map(
								(id) => (
									<button
										type="button"
										className="anatomy-part"
										key={id}
										disabled={!ready}
										aria-pressed={view.selection === id}
										onClick={() => select(id)}
									>
										<span className="part-number">{PARTS[id].number}</span>
										<span>
											<strong>{PARTS[id].title}</strong>
											<small>{PARTS[id].component}</small>
										</span>
										<span className="part-arrow" aria-hidden="true">
											↗
										</span>
									</button>
								),
							)}
						</div>
						<div
							className="anatomy-detail"
							aria-live="polite"
							aria-atomic="true"
						>
							<p className="eyebrow">
								{selected ? selected.reference : SECTIONS[view.section].title}
							</p>
							<h2>{selected ? selected.component : "A closer look."}</h2>
							<p>
								{selected
									? selected.description
									: SECTIONS[view.section].description}
							</p>
							{selected && <p className="detail-note">{selected.detail}</p>}
						</div>
						<label
							className="isolate-control"
							aria-disabled={!ready || !selected}
						>
							<input
								type="checkbox"
								checked={view.isolated}
								disabled={!ready || !selected}
								onChange={(event) =>
									setView((previous) => ({
										...previous,
										isolated: event.target.checked,
									}))
								}
							/>
							<span>
								Isolate component
								<small>
									{selected
										? "Hide the surrounding assembly"
										: "Choose a system above"}
								</small>
							</span>
						</label>
						<div className="inspector-footnote">
							<span className="status-dot" aria-hidden="true" />
							Photo-referenced M10Q variant
						</div>
					</aside>

					<div className="anatomy-controls" id="anatomy-controls">
						<div className="explode-control">
							<div className="explode-readout">
								<label htmlFor="explode">Assembly</label>
								<output htmlFor="explode">
									{Math.round(view.explode * 100)}
									<span>{moving ? "% target" : "% open"}</span>
								</output>
							</div>
							<div className="explode-slider">
								<button
									type="button"
									disabled={!ready}
									onClick={() => explode(0)}
								>
									Assembled
								</button>
								<input
									id="explode"
									type="range"
									min="0"
									max="100"
									step="1"
									value={Math.round(view.explode * 100)}
									disabled={!ready}
									onChange={(event) =>
										explode(Number(event.target.value) / 100)
									}
									aria-valuetext={`${Math.round(view.explode * 100)} percent open`}
								/>
								<button
									type="button"
									disabled={!ready}
									onClick={() => explode(1)}
								>
									Exploded
								</button>
							</div>
						</div>
						<fieldset className="view-controls" aria-label="Camera controls">
							<button
								type="button"
								disabled={!ready}
								onClick={() => viewer.current?.view("front")}
							>
								Front
							</button>
							<button
								type="button"
								disabled={!ready}
								onClick={() => viewer.current?.view("rear")}
							>
								Rear
							</button>
							<button
								type="button"
								disabled={!ready}
								aria-pressed={view.fullDevice}
								onClick={() =>
									setView((previous) => ({
										...previous,
										selection: "overview",
										isolated: false,
										fullDevice: !previous.fullDevice,
									}))
								}
							>
								{view.fullDevice ? "Frame handset" : "Fit antenna"}
							</button>
							<button
								type="button"
								disabled={!ready}
								className="reset-control"
								onClick={() => {
									nextSide.current = "rear";
									setView({ ...INITIAL });
								}}
								aria-label="Reset view"
							>
								↺ <span>Reset</span>
							</button>
						</fieldset>
					</div>
				</div>

				<footer className="anatomy-footer">
					<details>
						<summary>About this reconstruction</summary>
						<div className="model-notes">
							<p>
								The enclosure follows the existing Lilyshark T-Deck Plus model.
								Internal parts are reconstructed from the FCC photographs of an
								MIA-M10Q variant. Your hardware revision may differ.
							</p>
							<p>
								Small dimensions, connector sections and package heights are
								approximate. Surface photographs supply fine markings. This is a
								visual study, not fabrication CAD or a disassembly guide; the
								exploded view separates cable assemblies without simulating
								unplugging them.
							</p>
							<p>
								The front-board photograph and older enclosure model differ by
								1.84 mm at the trackball axis. The display and touch connections
								follow LilyGO’s schematic; hidden ribbon routes are not modeled.
							</p>
							<p>
								The handset framing lets the long external antenna extend beyond
								the view. Use “Fit antenna” to see the whole model.
							</p>
							<a
								href="https://fccid.io/2ASYE-T-DECK-PLUS/Internal-Photos/Internal-Photos-Part-1-8633124.pdf"
								target="_blank"
								rel="noreferrer"
							>
								FCC internal photos · part 1 ↗
							</a>
							<a
								href="https://fccid.io/2ASYE-T-DECK-PLUS/Internal-Photos/Internal-Photos-Part-2-8633125.pdf"
								target="_blank"
								rel="noreferrer"
							>
								FCC internal photos · part 2 ↗
							</a>
							<a
								href="https://github.com/Xinyuan-LilyGO/T-Deck/blob/1dddf6e0d3aaa74cd4e10ba02938865b99682391/schematic/schematic.pdf"
								target="_blank"
								rel="noreferrer"
							>
								LilyGO schematic · display and trackball ↗
							</a>
						</div>
					</details>
					<a href={MODEL_URL} download="lilyshark-tdeck-anatomy-v5.glb">
						Download 3D model <span>GLB · v5 ↗</span>
					</a>
				</footer>
			</main>
		</div>
	);
}
