# Shelby off-grid: blobs over a 200-byte pipe

This is the design that ties the two halves of Lilyshark together, and the
reason the project exists on Shelby at all.

## The constraint, measured

A LoRa mesh moves ~200 usable bytes per frame. That is far too small for
media — and far larger than a blob reference.

This is not a style preference; it is measured. Against Meshtastic's own
discrete-event simulator, a flooded mesh spends **R = 7.36 transmissions per
delivered message** at realistic density (the literature assumed 3–5), and
delivery reach falls from 68.6% to 25.8% as nodes are added, because every
relay consumes shared channel time. Airtime is the scarce resource. Pushing
payloads through the pipe is how you get the two oldest complaints about
mesh radio — no photos, and messages that die when you are offline.

The design rule follows directly: **send a reference, let a connected node
carry the bytes.** The scaling math behind that rule — pointer capacity at
each architecture step, capture accumulation on Shelby, and the
reference-vs-payload airtime gap — is modeled with tested invariants in
`research/` (`research/results.md`), the failure-mode counterfactuals are in
`research/results_counterfactuals.md`, and the measured case from the live
network is in `research/results_evidence.md`. For the alternatives question —
why not the card, S3, IPFS, or Arweave — see `docs/shelby/why-shelby.md`.

## The pointer

`docs/reference/shelby-pointer-format.md` specifies the 82-byte record (magic `SHLB`):
blob commitment, owner account, size, expiry, and chunk position. Two
properties make it work in the real mesh:

- **It is an application payload convention, not a link layer.** It rides
  inside Meshtastic, MeshCore, or Reticulum payloads behind their own
  headers, so one encoding serves all three networks and a node running
  stock firmware relays it untouched.
- **Decoding rejects inconsistent chunk state.** A receiver can never
  mistake one part of a split blob for a complete one.

The firmware encodes and detects it; the web app and the Python tooling read
the identical bytes. All three implementations are pinned to the same golden
test vector.

## The lifecycle

```
off-grid node                mesh                gateway (connected)              Shelby
     │                        │                       │                              │
     │  SHLB pointer (82 B)   │                       │                              │
     │───────────────────────▶│── relay, untouched ──▶│                              │
     │                        │                       │  resolve: fetch blob by      │
     │                        │                       │  owner + name, then VERIFY   │
     │                        │                       │  commitment + size + expiry ─▶│
     │                        │                       │                              │
     │                        │                       │  serve / re-upload / analyze │
```

1. **Emit.** A node (or the gateway itself, for content it holds) announces a
   blob with `scripts/shelby_pointer.py emit`. The commitment is SHA-256 of
   the bytes, so any holder of the blob can prove it is what the pointer
   claims. Large blobs are announced as a set of chunk pointers.
2. **Carry.** The pointer travels the mesh inside whatever protocol is
   already running. Lilyshark firmware records it like any other frame.
3. **Detect.** The firmware's pointer decoder surfaces it (registered after
   the protocol decoders), and `shelby_pointer.py scan` finds it in any
   `.lscap` capture — the demo capture in `samples/` carries one at
   sequence 9.
4. **Resolve and verify.** A connected node fetches the blob and checks it
   against the pointer before trusting it: `shelby_pointer.py verify`.
   Bytes that fail verification are discarded, never served.
5. **Use.** Captures themselves are blobs: the web analyzer opens a `.lscap`
   straight from Shelby by blob name.

## Recipes

Announce a capture you will upload to Shelby, chunked at 800 bytes:

```sh
python3 scripts/shelby_pointer.py emit field.lscap \
  --owner 0x<32-byte account> --capture --days 60 --chunk-size 800
```

Find every pointer heard during a field session:

```sh
python3 scripts/shelby_pointer.py scan captures/field-day.lscap
```

Verify a blob you resolved before serving it onward:

```sh
python3 scripts/shelby_pointer.py verify blob.shlb downloaded-bytes.bin
```

## Security properties

- **The firmware never holds channel keys.** The `encrypted` flag is a claim
  it reports, nothing more; decryption happens where the key lives.
- **Verification is mandatory, not optional.** A pointer is a claim about
  remote bytes; `verify` enforces the commitment, the size, and the expiry
  before those bytes are used.
- **Chunk consistency is structural.** `chunked` ⇔ `chunk count > 1` is
  enforced by every implementation, so partial content cannot pass as whole.

## Running on shelbynet

The loop is live, not planned. A field capture is stored on shelbynet right now —
object `captures/field-capture-0846.lscap`, owner
`0x34946d19fb18115046c807b8f48845a515efe107892bb9cc49c6f197a6998728`, commitment
`0x6ab9566563ba70a73965f89a46edf3d49978c5091b8da8786e8cb58a449a32c9` — uploaded with
`webapp/scripts/shelby-put.ts` through the official Shelby SDK (commitment
generation, on-chain registration, chunkset upload, commit ack). The bundled
sample's frame 9 carries that blob's real coordinates, and the analyzer's
**RESOLVE** button walks the whole path in the browser with no Lilyshark server in
between: commitment → object name on the shelbynet indexer → bytes from the Shelby
RPC → the capture opens — or click <https://lilyshark.com/#resolve> to watch it
run: the link opens the analyzer, loads the sample, and resolves the pointer by
itself. Fetch it yourself:

```
curl https://shelby.shelbynet.shelby.xyz/shelby/v1/blobs/0x34946d19fb18115046c807b8f48845a515efe107892bb9cc49c6f197a6998728/captures/field-capture-0846.lscap
```

### On-chain anchor: the capture registry

The blob and the pointer answer *where the bytes are*; a Move contract on the same
network answers *who vouched for them and when*. `contracts/capture-registry/`
publishes `lilyshark::capture_registry`, deployed at

```
0x34946d19fb18115046c807b8f48845a515efe107892bb9cc49c6f197a6998728::capture_registry
```

Registering a capture records the publisher, the 32-byte blob commitment, the
claimed size, and the lease expiry, and emits a `CaptureRegistered` event. The
field capture above is anchored as entry 0 — same commitment on the radio, in the
blob store, and on the chain — so the chain of custody reads RF capture → Shelby
blob → on-chain anchor, each step checkable against the last. Query it against the
live network:

```
aptos move view \
  --url https://api.shelbynet.aptoslabs.com/v1 \
  --function-id 0x34946d19fb18115046c807b8f48845a515efe107892bb9cc49c6f197a6998728::capture_registry::capture_at \
  --args address:0x34946d19fb18115046c807b8f48845a515efe107892bb9cc49c6f197a6998728 u64:0
```

Deployment tx `0x09dab1e8f99df0feed757503c8e89179d80db2bd861ce8d81348c137b81ec904`,
anchor tx `0x5c56d7bfce7c45a7d16c242a45e9d7f9711511fd4b3fd8f1f152dfaac1a73aee`.

> **Status:** the pointer codec, the cross-protocol decoder, the capture format,
> upload via the Shelby SDK, in-browser resolution, and the on-chain registry are
> built, tested (ASan/UBSan on the C++ side), and running against shelbynet. The
> remaining piece is on-device: firmware invoking the upload directly from the
> T-Deck's companion gateway.

The code behind it:

```
firmware/include/lilyshark/shelby/shelby_pointer.h    82-byte wire format, magic "SHLB"
firmware/src/shelby/shelby_pointer.cpp                encode / decode / locate
firmware/src/shelby/shelby_pointer_decoder.cpp        finds pointers inside captured frames
webapp/src/lib/lscap.ts                      the same format, read in TypeScript
```

![ShelbyPointer 82-byte wire format: magic SHLB, version, flags, 32-byte blob commitment, 32-byte owner account address, blob size, expiry, chunk index, and chunk count, all little-endian](../../design/diagrams/shelby-pointer-format.svg)

![Open stack from LILYGO T-Deck hardware through open radio protocols, Lilyshark firmware, the Shelby pointer convention, and Shelby storage on Aptos to the Lilyshark webapp](../../design/diagrams/stack.svg)

An interactive 3D walkthrough of this flow — the T-Deck, the mesh, the pointer in flight, and the Shelby resolution — ships with the webapp and is served at `/demo` on its deployment, from [webapp/public/demo](../../webapp/public/demo). It includes a scripted record mode; [DEMO.md](../development/demo.md) is the matching video production guide.

## Status

Built and tested: the pointer codec (C++/TypeScript/Python, cross-checked
byte for byte), the cross-protocol decoder, the capture format, the
analyzer, and the local half of the gateway (emit/scan/verify).

Next, not yet shipped: the always-on gateway service that watches for
pointers and resolves them against Shelby over IP unattended. The pieces it
will be assembled from — fetch by blob name, verification, upload — each
exist and are exercised above.
