import * as THREE from "three";
import { OrbitControls } from "three/addons/controls/OrbitControls.js";
import { RoomEnvironment } from "three/addons/environments/RoomEnvironment.js";
import { GLTFLoader } from "three/addons/loaders/GLTFLoader.js";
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
	type PartId,
	partForNames,
	type Section,
	type Selection,
	smooth,
	type Vec3,
} from "./model";

export interface ViewState {
	section: Section;
	selection: Selection;
	explode: number;
	isolated: boolean;
	fullDevice: boolean;
}
export interface AnatomyViewer {
	configure(state: ViewState): void;
	view(side: "front" | "rear"): void;
	zoom(inward: boolean): void;
	dispose(): void;
}
type Label = { button: HTMLButtonElement; line: SVGPathElement };
type Callbacks = {
	ready(): void;
	progress(value: number): void;
	moving(value: boolean): void;
	error(message: string): void;
	select(part: PartId): void;
};
type Anchor = { group: string; point: Vec3 };
const nameOf = (object: THREE.Object3D) =>
	(object.userData.name as string | undefined) ?? object.name;

/** One model, one scene, and an on-demand render loop. No React updates per frame. */
export function mountAnatomy(
	canvas: HTMLCanvasElement,
	labels: Record<PartId, Label>,
	callbacks: Callbacks,
): AnatomyViewer {
	const renderer = new THREE.WebGLRenderer({
		canvas,
		alpha: true,
		antialias: true,
		powerPreference: "high-performance",
	});
	renderer.outputColorSpace = THREE.SRGBColorSpace;
	renderer.toneMapping = THREE.AgXToneMapping;
	renderer.toneMappingExposure = 1.2;
	const scene = new THREE.Scene();
	const camera = new THREE.PerspectiveCamera(28, 1, 0.0002, 8);
	camera.position.set(-0.15, 0.09, -0.48);
	const controls = new OrbitControls(camera, canvas);
	controls.enableDamping = false;
	controls.minDistance = 0.012;
	controls.maxDistance = 2.5;
	controls.rotateSpeed = 0.65;
	controls.zoomSpeed = 0.75;
	controls.panSpeed = 0.65;
	controls.cursorStyle = "grab";
	const room = new RoomEnvironment();
	const pmrem = new THREE.PMREMGenerator(renderer);
	const environment = pmrem.fromScene(room, 0.04);
	scene.environment = environment.texture;
	scene.environmentIntensity = 0.7;
	room.dispose();
	pmrem.dispose();
	const key = new THREE.DirectionalLight(0xfff6eb, 2.3);
	key.position.set(-0.5, 0.8, -0.6);
	scene.add(key);
	const fill = new THREE.DirectionalLight(0xdce7ff, 1.4);
	fill.position.set(0.6, 0.2, 0.5);
	scene.add(fill, new THREE.HemisphereLight(0xffffff, 0x766d61, 0.9));

	const abort = new AbortController();
	const reducedMotion = window.matchMedia("(prefers-reduced-motion: reduce)");
	const byName = new Map<string, THREE.Object3D>();
	const meshes: THREE.Mesh[] = [];
	const ownership = new Map<THREE.Object3D, PartId | null>();
	let anchors: Record<string, Anchor> = {};
	let root: THREE.Object3D | undefined;
	let state: ViewState = {
		section: "board",
		selection: "overview",
		explode: 1,
		isolated: false,
		fullDevice: false,
	};
	let opening: Opening = openingFor("board", 1);
	let disposed = false;
	let failed = false;
	let inView = true;
	let frame = 0;
	let transition:
		| {
				time: number;
				duration: number;
				opening: Opening;
				toOpening: Opening;
				target: THREE.Vector3;
				toTarget: THREE.Vector3;
				orbit: THREE.Spherical;
				toOrbit: THREE.Spherical;
				camera: boolean;
		  }
		| undefined;
	const raycaster = new THREE.Raycaster();
	const pointer = new THREE.Vector2();
	const world = new THREE.Vector3();
	const projected = new THREE.Vector3();
	const direction = new THREE.Vector3();
	const offset = new THREE.Vector3();
	let pointerDown: { x: number; y: number; id: number } | undefined;

	function applyPose(value: Opening) {
		const pose = {
			...explosionPose(value.rear),
			...frontPose(value.front, camera.aspect < 0.9),
		};
		const rotations = {
			...explosionRotation(value.rear),
			front_controls: 0,
			display: 0,
		};
		for (const [name, position] of Object.entries(pose)) {
			const group = byName.get(name);
			if (!group) continue;
			group.position.fromArray(position);
			group.rotation.set(0, rotations[name as keyof typeof rotations], 0);
		}
		root?.updateMatrixWorld(true);
	}

	function preferredSide() {
		return state.section === "front" ? "front" : "rear";
	}

	function updateVisibility() {
		for (const mesh of meshes)
			mesh.visible =
				!state.isolated ||
				state.selection === "overview" ||
				ownership.get(mesh) === state.selection;
	}

	function getAnchor(id: PartId, output: THREE.Vector3) {
		const anchor = anchors[PARTS[id].anchor];
		if (!anchor) return output.set(0, 0, 0);
		output.fromArray(anchor.point);
		return byName.get(anchor.group)?.localToWorld(output) ?? output;
	}

	function fit(side?: "front" | "rear", destination?: THREE.Spherical) {
		const target = new THREE.Vector3();
		const current = new THREE.Spherical().setFromVector3(
			camera.position.clone().sub(controls.target),
		);
		const orbit = current.clone();
		if (destination) {
			orbit.theta = destination.theta;
			orbit.phi = destination.phi;
		}
		if (side) {
			orbit.theta = THREE.MathUtils.degToRad(side === "front" ? 24 : -163);
			const part =
				state.selection !== "overview" ? PARTS[state.selection] : undefined;
			const pitch =
				side === "rear"
					? ((state.isolated
							? (part?.isolatedPitch ?? part?.pitch)
							: part?.pitch) ?? 14)
					: 14;
			orbit.phi = THREE.MathUtils.degToRad(90 - pitch);
		}
		const tanV = Math.tan(THREE.MathUtils.degToRad(camera.fov / 2));
		const tanH = tanV * camera.aspect;
		if (state.selection !== "overview") {
			applyPose(openingFor(state.section, state.explode));
			getAnchor(state.selection, target);
			const span = PARTS[state.selection].span * (state.isolated ? 0.8 : 1);
			orbit.radius = span / (2 * Math.min(tanV, tanH));
			if (state.isolated) {
				// Include the selected assembly's leads and plug when reframing it.
				const bounds = new THREE.Box3();
				for (const mesh of meshes) {
					if (ownership.get(mesh) !== state.selection) continue;
					if (!mesh.geometry.boundingBox) mesh.geometry.computeBoundingBox();
					if (mesh.geometry.boundingBox)
						bounds.union(
							mesh.geometry.boundingBox.clone().applyMatrix4(mesh.matrixWorld),
						);
				}
				if (!bounds.isEmpty()) {
					bounds.getCenter(target);
					const sphere = bounds.getBoundingSphere(new THREE.Sphere());
					orbit.radius = Math.max(
						orbit.radius,
						(sphere.radius * 1.25) / Math.sin(Math.atan(Math.min(tanV, tanH))),
					);
				}
			}
			applyPose(opening);
		} else {
			// Fit the final pose, then restore the currently displayed one. Whip
			// antenna is excluded only from handset framing, never from rendering.
			applyPose(openingFor(state.section, state.explode));
			const bounds = new THREE.Box3();
			for (const mesh of meshes) {
				if (!mesh.visible) continue;
				let parent: THREE.Object3D | null = mesh;
				let isAntenna = false;
				while (parent) {
					if (nameOf(parent) === "antenna") isAntenna = true;
					parent = parent.parent;
				}
				if (isAntenna && !state.fullDevice) continue;
				if (!mesh.geometry.boundingBox) mesh.geometry.computeBoundingBox();
				if (mesh.geometry.boundingBox)
					bounds.union(
						mesh.geometry.boundingBox.clone().applyMatrix4(mesh.matrixWorld),
					);
			}
			applyPose(opening);
			if (bounds.isEmpty())
				bounds.set(
					new THREE.Vector3(-0.04, -0.06, -0.01),
					new THREE.Vector3(0.04, 0.06, 0.02),
				);
			bounds.getCenter(target);
			const forward = new THREE.Vector3().setFromSpherical(
				new THREE.Spherical(1, orbit.phi, orbit.theta),
			);
			const right = new THREE.Vector3()
				.crossVectors(camera.up, forward)
				.normalize();
			const up = new THREE.Vector3().crossVectors(forward, right).normalize();
			let distance = 0;
			for (const x of [bounds.min.x, bounds.max.x])
				for (const y of [bounds.min.y, bounds.max.y])
					for (const z of [bounds.min.z, bounds.max.z]) {
						const point = new THREE.Vector3(x, y, z).sub(target);
						distance = Math.max(
							distance,
							Math.abs(point.dot(right)) / tanH + point.dot(forward),
							Math.abs(point.dot(up)) / tanV + point.dot(forward),
						);
					}
			orbit.radius = distance * 1.16;
		}
		// Take the short arc when crossing front/back. Camera never travels
		// through the handset as it would with a Cartesian position lerp.
		orbit.theta =
			current.theta +
			Math.atan2(
				Math.sin(orbit.theta - current.theta),
				Math.cos(orbit.theta - current.theta),
			);
		return { target, orbit, current };
	}

	function reframe(
		side?: "front" | "rear",
		instant = false,
		destination?: THREE.Spherical,
	) {
		if (!root) return;
		canvas.dataset.settled = "false";
		const next = fit(side, destination);
		const toOpening = openingFor(state.section, state.explode);
		const travel =
			Math.abs(toOpening.rear - opening.rear) +
			Math.abs(toOpening.front - opening.front);
		transition = {
			time: performance.now(),
			duration:
				instant || reducedMotion.matches ? 0 : Math.max(0.85, 2.4 * travel),
			opening: { ...opening },
			toOpening,
			target: controls.target.clone(),
			toTarget: next.target,
			orbit: next.current,
			toOrbit: next.orbit,
			camera: true,
		};
		callbacks.moving(travel > 0.000001 && transition.duration > 0);
		requestRender();
	}

	function visibleMeshes() {
		return meshes.filter((mesh) => mesh.visible);
	}

	function updateLabels() {
		const width = canvas.clientWidth,
			height = canvas.clientHeight;
		const placed: { x: number; y: number }[] = [];
		const visible = visibleMeshes();
		for (const id of PART_IDS) {
			const { button, line } = labels[id];
			getAnchor(id, world);
			projected.copy(world).project(camera);
			let show =
				PARTS[id].section === state.section &&
				!!root &&
				(state.section === "front" ? opening.front : opening.rear) > 0.6 &&
				(state.selection === "overview" || state.selection === id);
			show &&=
				projected.z > -1 &&
				projected.z < 1 &&
				Math.abs(projected.x) < 0.92 &&
				Math.abs(projected.y) < 0.85;
			if (show) {
				direction.copy(world).sub(camera.position);
				const distance = direction.length();
				raycaster.set(camera.position, direction.normalize());
				// Keep pins behind the casing when orbiting to the front. A label
				// must not suggest that the selected component is visible through it.
				const occluder = raycaster
					.intersectObjects(visible, false)
					.find(
						(hit) =>
							hit.distance < distance - 0.0015 &&
							ownership.get(hit.object) !== id,
					);
				show = !occluder;
			}
			button.hidden = !show;
			line.style.display = show ? "" : "none";
			if (!show) continue;
			const x = ((projected.x + 1) * width) / 2,
				y = ((1 - projected.y) * height) / 2;
			const lx = Math.min(
				width - 26,
				Math.max(26, x + (id === "brain" ? -50 : 50)),
			);
			let ly = Math.min(height - 66, Math.max(66, y - 36));
			for (const other of placed)
				if (Math.hypot(lx - other.x, ly - other.y) < 44)
					ly = Math.min(height - 50, other.y + 46);
			placed.push({ x: lx, y: ly });
			button.style.transform = `translate(${lx - 16}px, ${ly - 16}px)`;
			line.setAttribute(
				"d",
				`M${x},${y} L${lx},${ly} M${x - 2},${y} h4 M${x},${y - 2} v4`,
			);
		}
	}

	function render(now: number) {
		frame = 0;
		if (disposed || failed || document.hidden || !inView) return;
		if (transition) {
			const t = transition.duration
				? Math.min(1, (now - transition.time) / (transition.duration * 1000))
				: 1;
			const ease = smooth(t);
			opening = interpolateOpening(transition.opening, transition.toOpening, t);
			applyPose(opening);
			if (transition.camera) {
				controls.target.lerpVectors(
					transition.target,
					transition.toTarget,
					ease,
				);
				const orbit = new THREE.Spherical(
					Math.exp(
						THREE.MathUtils.lerp(
							Math.log(transition.orbit.radius),
							Math.log(transition.toOrbit.radius),
							ease,
						),
					),
					THREE.MathUtils.lerp(
						transition.orbit.phi,
						transition.toOrbit.phi,
						ease,
					),
					THREE.MathUtils.lerp(
						transition.orbit.theta,
						transition.toOrbit.theta,
						ease,
					),
				);
				camera.position
					.copy(controls.target)
					.add(offset.setFromSpherical(orbit));
				controls.update();
			}
			if (t === 1) {
				transition = undefined;
				callbacks.moving(false);
			}
		}
		// The photographed front cap sits only 18 micrometres above the board.
		// A fixed 0.2 mm near plane loses that separation at overview distances.
		// Follow the orbit radius to retain depth precision at every zoom level.
		const near = Math.max(
			0.0005,
			camera.position.distanceTo(controls.target) * 0.04,
		);
		if (camera.near !== near) {
			camera.near = near;
			camera.updateProjectionMatrix();
		}
		renderer.render(scene, camera);
		updateLabels();
		canvas.dataset.settled = transition ? "false" : "true";
		if (transition) requestRender();
	}
	function requestRender() {
		if (!frame && !disposed && !failed && inView && !document.hidden)
			frame = requestAnimationFrame(render);
	}
	function interruptCamera() {
		if (transition) transition.camera = false;
		requestRender();
	}
	controls.addEventListener("change", requestRender);
	controls.addEventListener("start", interruptCamera);

	function resize() {
		const width = canvas.clientWidth,
			height = canvas.clientHeight;
		if (!width || !height) return;
		renderer.setPixelRatio(Math.min(window.devicePixelRatio || 1, 1.75));
		renderer.setSize(width, height, false);
		camera.aspect = width / height;
		camera.updateProjectionMatrix();
		// A selection can change the inspector's height while the camera is
		// moving. Refit for the new aspect without discarding its destination.
		const destination = transition?.camera ? transition.toOrbit : undefined;
		reframe(undefined, !destination, destination);
		requestRender();
	}
	const resizeObserver = new ResizeObserver(resize);
	resizeObserver.observe(canvas);
	const intersectionObserver = new IntersectionObserver((entries) => {
		inView = entries[0].isIntersecting;
		if (inView) requestRender();
	});
	intersectionObserver.observe(canvas);
	document.addEventListener("visibilitychange", requestRender);
	const motionChanged = () => {
		if (reducedMotion.matches && transition) transition.duration = 0;
		requestRender();
	};
	reducedMotion.addEventListener("change", motionChanged);

	function down(event: PointerEvent) {
		if (event.button !== 0 || !event.isPrimary) {
			pointerDown = undefined;
			return;
		}
		pointerDown = { x: event.clientX, y: event.clientY, id: event.pointerId };
	}
	function up(event: PointerEvent) {
		const start = pointerDown;
		pointerDown = undefined;
		if (
			!start ||
			start.id !== event.pointerId ||
			Math.hypot(start.x - event.clientX, start.y - event.clientY) > 5
		)
			return;
		const rect = canvas.getBoundingClientRect();
		pointer.set(
			((event.clientX - rect.left) / rect.width) * 2 - 1,
			1 - ((event.clientY - rect.top) / rect.height) * 2,
		);
		raycaster.setFromCamera(pointer, camera);
		const hit = raycaster.intersectObjects(visibleMeshes(), false)[0];
		const part = hit && ownership.get(hit.object);
		if (part) callbacks.select(part);
	}
	function cancelPointer() {
		pointerDown = undefined;
	}
	function keyboard(event: KeyboardEvent) {
		const step = Math.PI / 18;
		if (
			![
				"ArrowLeft",
				"ArrowRight",
				"ArrowUp",
				"ArrowDown",
				"+",
				"=",
				"-",
				"0",
			].includes(event.key)
		)
			return;
		event.preventDefault();
		interruptCamera();
		if (event.key === "ArrowLeft") controls.rotateLeft(step);
		if (event.key === "ArrowRight") controls.rotateLeft(-step);
		if (event.key === "ArrowUp") controls.rotateUp(step);
		if (event.key === "ArrowDown") controls.rotateUp(-step);
		if (event.key === "+" || event.key === "=") controls.dollyIn(0.85);
		if (event.key === "-") controls.dollyOut(0.85);
		if (event.key === "0") reframe(preferredSide());
	}
	function contextLost(event: Event) {
		event.preventDefault();
		failed = true;
		cancelAnimationFrame(frame);
		for (const label of Object.values(labels)) {
			label.button.hidden = true;
			label.line.style.display = "none";
		}
		callbacks.error(
			"The 3D view lost its graphics connection. Reload the model to continue.",
		);
	}
	canvas.addEventListener("pointerdown", down);
	canvas.addEventListener("pointerup", up);
	canvas.addEventListener("pointercancel", cancelPointer);
	canvas.addEventListener("keydown", keyboard);
	canvas.addEventListener("webglcontextlost", contextLost);

	function releaseModel(object: THREE.Object3D) {
		const materials = new Set<THREE.Material>();
		const textures = new Set<THREE.Texture>();
		const geometries = new Set<THREE.BufferGeometry>();
		object.traverse((child) => {
			if (!(child instanceof THREE.Mesh)) return;
			geometries.add(child.geometry);
			for (const material of Array.isArray(child.material)
				? child.material
				: [child.material])
				materials.add(material);
		});
		for (const material of materials) {
			for (const value of Object.values(material))
				if (value instanceof THREE.Texture) textures.add(value);
			material.dispose();
		}
		const images = new Set<ImageBitmap>();
		for (const texture of textures) {
			if (
				typeof ImageBitmap !== "undefined" &&
				texture.source.data instanceof ImageBitmap
			)
				images.add(texture.source.data);
			texture.dispose();
		}
		for (const bitmap of images) bitmap.close();
		for (const geometry of geometries) geometry.dispose();
	}

	async function load() {
		try {
			const response = await fetch(MODEL_URL, { signal: abort.signal });
			if (!response.ok)
				throw new Error(`Model request failed (${response.status})`);
			const size = Number(response.headers.get("content-length"));
			const reader = response.body?.getReader();
			const chunks: Uint8Array[] = [];
			let loaded = 0;
			if (!reader) throw new Error("The model response could not be read");
			while (true) {
				const { value, done } = await reader.read();
				if (done) break;
				chunks.push(value);
				loaded += value.byteLength;
				if (!disposed)
					callbacks.progress(
						size > 0 ? Math.min(0.95, (loaded / size) * 0.95) : 0,
					);
			}
			const buffer = new Uint8Array(loaded);
			let cursor = 0;
			for (const chunk of chunks) {
				buffer.set(chunk, cursor);
				cursor += chunk.byteLength;
			}
			if (disposed) return;
			const gltf = await new GLTFLoader().parseAsync(
				buffer.buffer,
				"/models/tdeck-plus/",
			);
			if (disposed) {
				releaseModel(gltf.scene);
				return;
			}
			root = gltf.scene;
			anchors = JSON.parse(root.userData.anatomy_anchors);
			root.traverse((object) => {
				byName.set(nameOf(object), object);
				if (!(object instanceof THREE.Mesh)) return;
				const names: string[] = [];
				let parent: THREE.Object3D | null = object;
				while (parent) {
					names.push(nameOf(parent));
					parent = parent.parent;
				}
				ownership.set(object, partForNames(names));
				meshes.push(object);
				for (const material of Array.isArray(object.material)
					? object.material
					: [object.material]) {
					material.dithering = true;
					for (const value of Object.values(material))
						if (value instanceof THREE.Texture)
							value.anisotropy = Math.min(
								8,
								renderer.capabilities.getMaxAnisotropy(),
							);
				}
			});
			for (const name of [
				"board",
				"battery",
				"back_shell",
				"antenna",
				"front_controls",
				"display",
			])
				if (!byName.has(name))
					throw new Error(`Model assembly missing: ${name}`);
			for (const id of PART_IDS)
				if (
					!anchors[PARTS[id].anchor] ||
					!meshes.some((mesh) => ownership.get(mesh) === id)
				)
					throw new Error(`Model component missing: ${id}`);
			scene.add(root);
			applyPose(opening);
			updateVisibility();
			resize();
			reframe(preferredSide(), true);
			callbacks.ready();
		} catch (error) {
			if (disposed || abort.signal.aborted) return;
			failed = true;
			callbacks.error(
				error instanceof Error
					? error.message
					: "The model could not be loaded",
			);
		}
	}
	resize();
	void load();

	return {
		configure(next) {
			const changedSelection =
				next.selection !== state.selection || next.section !== state.section;
			const changedInspection =
				next.isolated !== state.isolated &&
				next.selection !== "overview" &&
				PARTS[next.selection].isolatedPitch !== undefined;
			state = { ...next };
			updateVisibility();
			reframe(
				changedSelection || changedInspection ? preferredSide() : undefined,
			);
		},
		view(side) {
			reframe(side);
		},
		zoom(inward) {
			interruptCamera();
			if (inward) controls.dollyIn(0.8);
			else controls.dollyOut(0.8);
		},
		dispose() {
			disposed = true;
			abort.abort();
			cancelAnimationFrame(frame);
			controls.dispose();
			resizeObserver.disconnect();
			intersectionObserver.disconnect();
			document.removeEventListener("visibilitychange", requestRender);
			reducedMotion.removeEventListener("change", motionChanged);
			canvas.removeEventListener("pointerdown", down);
			canvas.removeEventListener("pointerup", up);
			canvas.removeEventListener("pointercancel", cancelPointer);
			canvas.removeEventListener("keydown", keyboard);
			canvas.removeEventListener("webglcontextlost", contextLost);
			if (root) releaseModel(root);
			environment.dispose();
			renderer.dispose();
		},
	};
}
