# Anatomy inserts for the ten-episode series

The [local edit guide](http://127.0.0.1:3016/out/episodes/index.html) maps the
completed hardware films to [the episode plan](series-plan-v2.md). It has ten
episode entries, eight useful detail windows, both video orientations, sixteen
reference stills and a CSV of 30 fps edit markers.

Choose an episode, preview its suggested moment, and download the captioned
or clean source. The controls also let you browse the display, touch, trackball,
battery and GNSS details for future hardware explanations. Marker out-points are
exclusive; the CSV includes both timecode and frame numbers. It is a reference
table, not an application-specific timeline import.

The films are illustrations of the reconstructed hardware. They can introduce
the handset, locate its processor or locate the radio before the real screen
demonstration. Keep the real bytes, signal readings, source excerpt or physical
comparison on screen while making that episode's technical claim. Episode 8
still needs the stock-node relay test; the model does not remove that dependency.

The short windows identify fully revealed details, not a required speaking
speed. Keep your voice at 1×. If the thought needs longer, use the full film,
extend a settled clean still or return to your explanation. The
[editing preferences](editing-preferences.md) still apply. No new speech, face
footage, music, radio captures or field-test results were created in this pass.

Start the server from the repository root:

```sh
python3 video/tdeck-anatomy/serve.py
```

Rebuild the guide from the checked local library:

```sh
video/tdeck-anatomy/.venv/bin/python video/tdeck-anatomy/build_edit_guide.py
video/tdeck-anatomy/.venv/bin/python video/tdeck-anatomy/catalog.py
```

The editable placement data is
[`episode-inserts.json`](../../video/tdeck-anatomy/episode-inserts.json).
The guide reflects the 6 October plan; its protocol claims and outstanding
hardware tests have not been reverified by generating this editorial map.
