# Resume a render from completed frames

`resume-render.sh` renders an existing packed, animated Cycles scene into a
separate directory. Each completed PNG gets an atomic ledger entry containing
its size and SHA-256. Restart the same command after a stopped process: intact
frames are reused, and missing or changed frames are rendered again.

The original `.blend`, existing clean footage and fourteen finished films are
never edited by this path. No full film needs rerendering now.

## Use it for the next expensive render

From the repository root, with one renderer running at a time:

```sh
sh video/tdeck-anatomy/resume-render.sh \
  video/tdeck-anatomy/out/front/front-16x9-render.blend \
  video/tdeck-anatomy/out/checkpoints/front-16x9 \
  > video/tdeck-anatomy/out/front-checkpoints.log 2>&1
```

Use the **animated per-format scene**, not the assembled model master. Repeat
the identical command to resume. `--limit 2` makes a bounded two-frame batch;
`--scale 0.125 --samples 4` is useful for a cheap proof in its own directory.

Changing the scene, scale, sample count, Blender build, rendering device or
recovery script causes a clear refusal to reuse the directory. Choose another
directory for the new configuration. A file lock rejects simultaneous writers.
The renderer checks for at least 2 GiB free before each frame; adjust the reserve
with `--min-free-gib`. PNG checkpoints take more disk space than MP4 footage.
Check power and other active work before launching a long GPU job.

`frames.json` is the checkpoint ledger. `recovery-report.json` records the last
completed batch and its reused/rendered frame numbers. A complete run also
creates `render.raw.mp4`: silent H.264, the scene's frame rate and dimensions,
BT.709 primaries/matrix, and the PNG's sRGB transfer function. Encoding writes a
temporary file and replaces that MP4 only after FFprobe decodes and verifies
every expected frame. A failed encoder preserves an existing completed file.

Keep the PNG sequence as the color-managed source for a new edit. This optional
recovery path does not automatically replace or recatalog reviewed films. Review
color, motion and the final annotated export before promoting a newly rendered
version. The older direct-to-MP4 scripts remain available unchanged.

## Verified on this Mac

The proof used twelve actual frames (112–123) from the front-board animation,
at 240 × 134, four Cycles samples and 30 fps. A first process saved two frames.
A second process was deliberately terminated with SIGTERM after frames 114 and
115 were committed. A third process reused all four hashes and rendered only
116–123. The resulting twelve-frame video passed the decoded-count check.

An actual failed FFmpeg command then preserved that completed video's hash.
Four focused tests also cover truncated and same-size-mutated PNGs, changed
scene/settings, concurrent writers, wrong dimensions and a crash between image
rename and ledger commit. Evidence is in `out/recovery-proof/`.

```sh
video/tdeck-anatomy/.venv/bin/python -m unittest discover \
  -s video/tdeck-anatomy -p test_frame_store.py
```

This path is for the packed Lilyshark Cycles scenes. It rejects linked libraries,
unpacked image/font assets, image sequences, tiled images and noninteger frame
rates. It does not claim resumability for arbitrary simulations or external
caches. Interrupted pending files are ignored; only committed hashes are trusted.
