export type PartId =
	| "brain"
	| "radio"
	| "gps"
	| "battery"
	| "patch"
	| "speaker"
	| "lcd"
	| "touch"
	| "trackball";
export type Section = "board" | "cover" | "front";
export type Selection = "overview" | PartId;
export type Vec3 = [number, number, number];

export const MODEL_URL = "/models/tdeck-plus/tdeck-anatomy-v5.glb";
export const PARTS: Record<
	PartId,
	{
		number: string;
		title: string;
		component: string;
		reference: string;
		description: string;
		detail: string;
		anchor: string;
		span: number;
		section: Section;
		pitch?: number;
		isolatedPitch?: number;
	}
> = {
	brain: {
		section: "board",
		number: "01",
		title: "Brain",
		component: "ESP32-S3",
		reference: "U1 · Processor module",
		description:
			"The processor runs the firmware, draws the interface and coordinates the handheld’s peripherals.",
		detail:
			"The metal shield covers the processor module. Its hidden circuitry is not reconstructed.",
		anchor: "U1",
		span: 0.048,
	},
	radio: {
		section: "board",
		number: "02",
		title: "Radio",
		component: "SX1262",
		reference: "U0 · LoRa radio module",
		description:
			"The LoRa transceiver connects the processor to the sub-GHz radio link.",
		detail:
			"The model shows the shielded LoRa module and its contacts. RF traces beneath the shield remain hidden.",
		anchor: "U0",
		span: 0.043,
	},
	gps: {
		section: "board",
		number: "03",
		title: "GPS",
		component: "MIA-M10Q",
		reference: "GNSS · Receiver daughterboard",
		description:
			"The GNSS receiver provides satellite positioning through the antenna mounted inside the rear cover.",
		detail:
			"This is the M10Q variant in the reference photographs. The daughterboard includes the receiver, backup cell and RF connector.",
		anchor: "GPS",
		span: 0.032,
	},
	battery: {
		section: "cover",
		number: "04",
		title: "Battery",
		component: "2000 mAh pouch",
		reference: "Power · Lithium-polymer cell",
		description:
			"The rechargeable pouch fits between the main board and rear cover. The reference cell is marked 3.7 V, 2000 mAh.",
		detail:
			"Its nominal 4 × 50 × 70 mm envelope follows the 405070 marking and photograph ruler. The folded seals, printed face and terminal film are visible in the reference.",
		anchor: "BAT",
		span: 0.105,
	},
	patch: {
		section: "cover",
		number: "05",
		title: "GPS antenna",
		component: "Ceramic patch",
		reference: "Positioning · Cover-mounted antenna",
		description:
			"The ceramic antenna stands in the bracket at the top of the rear cover. Its coaxial lead connects to the GNSS receiver on the main board.",
		detail:
			"Isolate the antenna to inspect its metallized face, center feed and coaxial lead. Patch dimensions are estimated from photographs.",
		anchor: "PATCH",
		span: 0.04,
		pitch: 20,
		isolatedPitch: 70,
	},
	speaker: {
		section: "cover",
		number: "06",
		title: "Speaker",
		component: "Rear-cover speaker",
		reference: "Audio · Miniature loudspeaker",
		description:
			"The small speaker sits near the bottom of the rear cover and connects to the board through a two-wire lead.",
		detail:
			"The model shows the visible frame, metal rim and dark diaphragm. The internal magnet and voice coil are not reconstructed.",
		anchor: "SPK",
		span: 0.042,
	},
	lcd: {
		section: "front",
		number: "07",
		title: "Display",
		component: "18-pin socket",
		reference: "P2 · Display interface",
		description:
			"The display connects to the front of the board through this 18-contact socket. The model opens the front layers to reveal its housing, latch and contacts.",
		detail:
			"P2 is the display interface in LilyGO’s schematic. The photograph supports the visible socket; the hidden display circuitry and ribbon route are not reconstructed.",
		anchor: "LCD_FPC",
		span: 0.027,
	},
	touch: {
		section: "front",
		number: "08",
		title: "Touch",
		component: "6-pin socket",
		reference: "P4 · Touch interface",
		description:
			"A separate six-contact socket connects the touch interface. It sits below the display connection on the front of the main board.",
		detail:
			"LilyGO’s schematic identifies this as P4. Its housing and contacts follow the reference photograph, with small heights and dimensions estimated.",
		anchor: "TOUCH_FPC",
		span: 0.023,
	},
	trackball: {
		section: "front",
		number: "09",
		title: "Trackball",
		component: "Switch + sensors",
		reference: "T1 / UZ1–UZ4 · Trackball input",
		description:
			"The trackball input area combines a center switch with four surrounding sensor packages. Isolate it to inspect the switch frame, actuator and package leads.",
		detail:
			"The schematic names the sensors AN48841B. The registered photograph and older enclosure model differ by 1.84 mm at the trackball axis; this is a visual reconstruction, not measured assembly CAD.",
		anchor: "TRACKBALL_INPUT",
		span: 0.027,
	},
};
export const PART_IDS = Object.keys(PARTS) as PartId[];
export const SECTION_IDS: Section[] = ["board", "cover", "front"];
export const SECTIONS = {
	board: {
		title: "Main board",
		description:
			"A processor, a LoRa radio and a satellite receiver share this compact board. Choose a system to see where it lives.",
	},
	cover: {
		title: "Enclosure",
		description:
			"A power pouch, a ceramic GPS antenna and a speaker occupy the space behind the board. Explore each part inside the opened cover.",
	},
	front: {
		title: "Front board",
		description:
			"Lift the controls and display to reveal the connections and trackball input beneath them. Choose a part to inspect the front of the board.",
	},
};
export const clamp01 = (value: number) => Math.min(1, Math.max(0, value));
export const smooth = (value: number) => {
	const t = clamp01(value);
	return t * t * (3 - 2 * t);
};

/** The cover withdraws first; both assemblies lift before sliding sideways.
 * Positions are offsets from the exported, assembled model, in metres.
 * The battery seats before the cover when the same path runs in reverse. */
export function explosionPose(amount: number): {
	back_shell: Vec3;
	antenna: Vec3;
	battery: Vec3;
} {
	const a = clamp01(amount);
	const shellSlide = smooth((a - 0.17) / 0.33);
	const packSlide = smooth((a - 0.35) / 0.25);
	const back: Vec3 = [
		0.16 * shellSlide,
		-0.018 * shellSlide,
		-0.065 * smooth(a / 0.17),
	];
	return {
		back_shell: back,
		antenna: [...back],
		battery: [
			-0.11 * packSlide,
			-0.01 * packSlide,
			-0.035 * smooth((a - 0.18) / 0.17),
		],
	};
}

/** Turn only after each assembly has finished its normal and lateral travel. */
export function explosionRotation(amount: number) {
	const a = clamp01(amount);
	const back = ((205 * Math.PI) / 180) * smooth((a - 0.5) / 0.24);
	return {
		back_shell: back,
		antenna: back,
		battery: Math.PI * smooth((a - 0.7) / 0.3),
	};
}

/** The v5 film's verified lift-then-slide path, in the GLB's local metres.
 * Narrow canvases stack the same layers above/below the board. */
export function frontPose(
	amount: number,
	portrait = false,
): {
	front_controls: Vec3;
	display: Vec3;
} {
	const t = clamp01(amount) * 2.9;
	const lift = smooth((t - 0.35) / 0.85);
	const slide = smooth((t - 1.2) / 1.1);
	const displayLift = smooth((t - 1.25) / 0.75);
	const displaySlide = smooth((t - 2) / 0.9);
	return {
		front_controls: [
			(portrait ? -0.01 : -0.135) * slide,
			portrait ? 0.145 * slide : 0,
			0.07 * lift,
		],
		display: [
			(portrait ? 0.01 : 0.115) * displaySlide,
			portrait ? -0.135 * displaySlide : 0,
			0.04 * displayLift,
		],
	};
}

export type Opening = { rear: number; front: number };
export const openingFor = (section: Section, amount: number): Opening =>
	section === "front"
		? { rear: 0, front: clamp01(amount) }
		: { rear: clamp01(amount), front: 0 };

/** Return through the assembled pose when changing sides, including when a
 * new selection interrupts an earlier move. Both sides never open together. */
export function interpolateOpening(
	from: Opening,
	to: Opening,
	progress: number,
): Opening {
	const changesSide =
		(from.rear > 0 && to.front > 0) || (from.front > 0 && to.rear > 0);
	const t = clamp01(progress);
	if (t === 0) return { ...from };
	if (t === 1) return { ...to };
	if (changesSide) {
		if (t < 0.5) {
			const close = 1 - smooth(t * 2);
			return { rear: from.rear * close, front: from.front * close };
		}
		const open = smooth((t - 0.5) * 2);
		return { rear: to.rear * open, front: to.front * open };
	}
	const ease = smooth(t);
	return {
		rear: from.rear + (to.rear - from.rear) * ease,
		front: from.front + (to.front - from.front) * ease,
	};
}

/** Use original glTF names (loader-sanitized object.name loses spaces). */
export function partForNames(ancestry: string[]): PartId | null {
	if (ancestry.some((name) => name.startsWith("Display socket ·")))
		return "lcd";
	if (ancestry.some((name) => name.startsWith("Touch socket ·")))
		return "touch";
	if (ancestry.some((name) => name.startsWith("Trackball ·")))
		return "trackball";
	if (ancestry.includes("battery")) return "battery";
	if (ancestry.includes("GNSS · ceramic patch in rear bracket")) return "patch";
	if (
		ancestry.includes("Rear speaker") ||
		ancestry.some((name) => name.startsWith("Speaker lead"))
	)
		return "speaker";
	if (ancestry.includes("GNSS · MIA-M10Q daughterboard")) return "gps";
	if (
		ancestry.some((name) =>
			/^(U1 (shield|contact)|Solder fillet · U1 contact)/.test(name),
		)
	)
		return "brain";
	if (
		ancestry.some((name) =>
			/^(U0 (radio|contact)|Solder fillet · U0 contact)/.test(name),
		)
	)
		return "radio";
	return null;
}
