import assert from "node:assert/strict";
import { readFileSync } from "node:fs";
import test from "node:test";
import {
	explosionPose,
	explosionRotation,
	frontPose,
	interpolateOpening,
	MODEL_URL,
	type Opening,
	openingFor,
	PART_IDS,
	PARTS,
	partForNames,
} from "./model";

test("teardown clears the rear floor before sliding, in both directions", () => {
	for (let step = 0; step <= 1000; step++) {
		const amount = step / 1000;
		const pose = explosionPose(amount);
		const rotations = explosionRotation(amount);
		assert.deepEqual(pose.antenna, pose.back_shell);
		assert.equal(rotations.antenna, rotations.back_shell);
		if (Math.abs(pose.battery[0] - pose.back_shell[0]) < 0.0616) {
			const floorGap = 0.00138 + pose.battery[2] - pose.back_shell[2];
			assert.ok(floorGap >= 0.001379, `Rear floor crossed at ${amount}`);
		}
		if (pose.back_shell[0] > 0) assert.equal(pose.back_shell[2], -0.065);
		if (pose.battery[0] < 0) assert.equal(pose.battery[2], -0.035);
		if (rotations.back_shell > 0) assert.equal(pose.back_shell[0], 0.16);
		if (rotations.battery > 0) assert.equal(pose.battery[0], -0.11);
	}
	assert.deepEqual(explosionPose(0).battery, [-0, -0, -0]);
	assert.ok(explosionPose(0.1).back_shell[2] < 0);
	assert.equal(explosionPose(0.1).battery[2], -0);
});

test("the shipped GLB has real selectable geometry and valid anchors for every system", () => {
	const buffer = readFileSync(
		new URL(`../../public${MODEL_URL}`, import.meta.url),
	);
	assert.equal(buffer.toString("ascii", 0, 4), "glTF");
	assert.equal(buffer.readUInt32LE(8), buffer.length);
	const gltf = JSON.parse(
		buffer.toString("utf8", 20, 20 + buffer.readUInt32LE(12)),
	);
	const nodes = gltf.nodes as {
		name: string;
		mesh?: number;
		children?: number[];
	}[];
	const parents = new Map<number, number>();
	nodes.forEach((node, i) =>
		node.children?.forEach((child) => parents.set(child, i)),
	);
	const selected = new Map<string, string[]>();
	for (const id of PART_IDS) selected.set(id, []);
	nodes.forEach((node, i) => {
		if (node.mesh === undefined) return;
		const names = [node.name];
		let index = parents.get(i);
		while (index !== undefined) {
			names.push(nodes[index].name);
			index = parents.get(index);
		}
		const id = partForNames(names);
		if (id) selected.get(id)?.push(node.name);
	});
	const anchors = JSON.parse(gltf.scenes[0].extras.anatomy_anchors);
	const expected = {
		brain: ["U1 shield · face", "U1 shield · body"],
		radio: ["U0 radio · face", "U0 radio · body"],
		gps: ["MIA-M10Q package", "GNSS daughterboard · substrate"],
		battery: ["Battery · pouch core", "Battery · terminal film surface"],
		patch: ["GNSS patch ceramic", "GNSS patch · solder feed"],
		speaker: ["Speaker · frame", "Speaker · rounded metal rim"],
		lcd: ["Display socket · latch", "Display socket · contact 18"],
		touch: ["Touch socket · latch", "Touch socket · contact 06"],
		trackball: ["Trackball · amber center switch", "Trackball · UZ4 body"],
	};
	for (const id of PART_IDS) {
		assert.ok(
			(selected.get(id)?.length ?? 0) >= 5,
			`${id} must include its complete detail assembly`,
		);
		for (const name of expected[id])
			assert.ok(selected.get(id)?.includes(name), `${id}: ${name}`);
		const anchor = anchors[PARTS[id].anchor];
		assert.ok(nodes.some((node) => node.name === anchor.group));
		assert.equal(anchor.point.length, 3);
		assert.ok(
			anchor.point.every(
				(value: number) => Number.isFinite(value) && Math.abs(value) < 0.06,
			),
		);
	}
	assert.ok(selected.get("gps")?.includes("MIA-M10Q package"));
	assert.ok(selected.get("brain")?.includes("U1 shield · face"));
	assert.ok(selected.get("radio")?.includes("U0 radio · face"));
	assert.equal(
		partForNames(["GNSS overview · photographic occlusion mask"]),
		null,
	);
	assert.equal(
		partForNames(["GNSS · ceramic patch in rear bracket", "back_shell"]),
		"patch",
	);
	assert.equal(
		partForNames(["PCB · Plus photographed substrate", "board"]),
		null,
	);
	assert.equal(
		partForNames(["Trackball", "trackball", "front_controls"]),
		null,
	);
	assert.equal(
		selected.get("lcd")?.filter((name) => name.includes("contact")).length,
		18,
	);
	assert.equal(
		selected.get("touch")?.filter((name) => name.includes("contact")).length,
		6,
	);
});

test("front layers lift clear before sliding in either responsive layout", () => {
	// Conservative bounds of the packed v5 master, from its Blender verification.
	// This checks axial/lateral envelopes, not seated interlocking triangles.
	const frontBottom = -0.0002799998;
	const displayTop = 0.0097850002;
	const displayBottom = 0.0061199935;
	const stationaryTop = 0.0097200014;
	for (const portrait of [false, true]) {
		for (let step = 0; step <= 1000; step++) {
			const amount = step / 1000;
			const { front_controls: controls, display } = frontPose(amount, portrait);
			if (Math.abs(controls[0]) > 0) {
				assert.equal(controls[2], 0.07);
				assert.ok(frontBottom + controls[2] - stationaryTop > 0.0599);
			}
			if (display[0] > 0) {
				assert.equal(display[2], 0.04);
				assert.ok(displayBottom + display[2] - stationaryTop > 0.0363);
			}
			if (display[2] > 0) {
				assert.ok(frontBottom + controls[2] - displayTop - display[2] > 0.0199);
			}
		}
	}
});

test("side changes and interrupted reversals close through the assembled pose", () => {
	const targets = [
		openingFor("front", 1),
		openingFor("cover", 1),
		openingFor("front", 0.42),
	];
	const check = (from: Opening, to: Opening) => {
		for (let step = 0; step <= 1000; step++) {
			const pose = interpolateOpening(from, to, step / 1000);
			assert.ok(pose.front >= 0 && pose.front <= 1);
			assert.ok(pose.rear >= 0 && pose.rear <= 1);
			assert.equal(
				pose.front * pose.rear,
				0,
				"both sides must never open together",
			);
		}
		assert.deepEqual(interpolateOpening(from, to, 0), from);
		assert.deepEqual(interpolateOpening(from, to, 1), to);
	};
	for (const from of targets) {
		for (const to of targets) {
			check(from, to);
			for (const progress of [0.15, 0.49, 0.5, 0.65, 0.9]) {
				const interrupted = interpolateOpening(from, to, progress);
				for (const destination of targets) check(interrupted, destination);
			}
		}
	}
});
