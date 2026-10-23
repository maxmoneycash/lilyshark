# Recovering an interrupted front study

The 17 October render completed successfully at 00:42 PDT on 18 October, despite
two periods of clamshell sleep and low battery. Both final films are complete.
These instructions are for future interrupted runs; no recovery is currently
needed. Do not start a second render while an existing one is still running.

For future expensive renders, the new [frame checkpoint path](render-recovery.md)
can resume a packed animated scene without repeating completed frames. The
instructions below describe recovery of the original direct-to-MP4 pipeline.

Inspect the original task from the repository root:

```sh
ps -axo pid,etime,state,command | rg '[B]lender.*front_pipeline.py'
tail -n 4 video/tdeck-anatomy/out/front/day-render.log
```

Check the process command before treating a PID as the render. The expected
command runs `front_pipeline.py` in Blender. The shell finishes both MP4s and
rebuilds the gallery automatically
after portrait rendering completes.

If that process has exited before finishing, the completed landscape raw film
and early captioned film remain available. The portrait film can be rendered
again without rebuilding the model or repeating landscape. Run the following
only after confirming the original process is gone:

```sh
cd video/tdeck-anatomy
caffeinate -i "$HOME/.cache/lilyshark-tools/Blender-4.5.13-arm64.app/Contents/MacOS/Blender" \
  --factory-startup -noaudio -b -t 4 --python-exit-code 1 \
  --python front_pipeline.py -- \
  --skip-build --aspect 9x16 --engine cycles --samples 64 \
  > out/front/portrait-recovery.log 2>&1
```

Check that the command exited successfully before finishing. This restarts the
portrait render from frame one; the MP4 render stream is not a resumable image
sequence. It leaves the landscape raw film and packed model in place.

```sh
.venv/bin/python finish_front.py out/front/front-16x9-render.timeline.json
.venv/bin/python finish_front.py out/front/front-9x16-render.timeline.json
.venv/bin/python review.py --out out/front --shots front
.venv/bin/python catalog.py
.venv/bin/python verify_delivery.py --require front teardown
```

The finishers reject incomplete raw footage before encoding. Inspect the actual
portrait MP4's key frames, motion frames and playback before marking the study
complete. Compare the final landscape hash against
`out/front/early-landscape/validation.json` before reusing its earlier review.
The local library should then contain seven studies and fourteen final videos.

`caffeinate -i` prevents idle sleep while its command runs; it does not override
closed-lid sleep or battery exhaustion. No system power settings were changed.
