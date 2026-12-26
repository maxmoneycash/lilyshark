# WATCH: is that node who it says it is?

Press `W` on the deck. WATCH lists every sign that somebody on a Meshtastic
mesh is using another node's identity, and what to do about each one.

It only listens. It never transmits, and it uses no key you do not already
hold.

It is not in the published firmware image yet. Build the firmware from source to
get it.

![WATCH, listing a node that is using your number, a swapped key and a rewritten message](../../design/previews/firmware/watch.png)
![One finding opened: what was heard, and what to do](../../design/previews/firmware/watch-detail.png)

## The problem

A Meshtastic node number is a claim. The channel key proves that a sender is in
the channel. It says nothing about *which* member it is, so anyone who can read
a channel can speak in it as anyone else. On the default channel the key is
published, so that is everybody.

This is documented and it happens:

- [CVE-2025-55292](https://nvd.nist.gov/vuln/detail/CVE-2025-55292): a forged
  announcement claiming ham mode turned off a node's private messages.
- [CVE-2025-55293](https://nvd.nist.gov/vuln/detail/CVE-2025-55293): an
  announcement with an empty key, then another with a new one, replaced the key
  other nodes had stored.
- Meshtastic's own account of [the DEF CON mesh](https://meshtastic.org/blog/that-one-time-at-defcon/).

Lilyshark had the second one as well. Until this change it stored whichever key
it heard last, so one forged announcement was enough to redirect a private
message. It now holds to the first key and tells you.

## What it reports

An **alert** has no ordinary explanation we know of. A **check** has an innocent
one worth ruling out first.

| Screen | What was heard | Weight |
| --- | --- | --- |
| `USING YOUR NUMBER` | A packet under this deck's own number that this deck did not send | Alert |
| `WRONG KEY` | The node's number is derived from its key, and it now announces a key the number does not come from | Alert |
| `MESSAGE CHANGED` | One packet id, two different messages | Alert |
| `CLAIMS HAM MODE` | A node with a key says it is a licensed station, which would switch its private messages off | Check |
| `BAD SIGNATURE` | Signed, but not by this node's key, and radio damage does not explain it | Check, then Alert if it happens twice in ten minutes |
| `SHARED KEY` | Two node numbers announce the same key | Check |
| `NEW KEY` | Not the key first heard from this node | Check |
| `KEY WITHDRAWN` | A node that had a key announced itself without one | Check |
| `STOPPED SIGNING` | A node whose signatures have verified announced itself unsigned | Check |
| `TWO RADIOS` | Direct packets under one number alternate between two carrier frequencies | Check |
| `NODE FLOOD` | Far more new node numbers than a mesh gains by itself | Check |

Alerts raise the banner and play the chime. So do checks, except a single
`BAD SIGNATURE` and `TWO RADIOS`: those two are listed quietly, because a busy mesh
produces a damaged signature every day or two, and chime only once they become
alerts. Everything is written to Events as a `SECURITY` line.

`Enter` opens a finding. `X` clears it. On `NEW KEY` and `WRONG KEY`, pressing
`A` twice accepts the new key; until then private messages go on being sealed to
the first one. Confirm with the owner some way other than over the mesh first.

## The hard part: noise that looks like an attack

Any tool can compare two packets and shout. LoRa makes that useless, because the
radio's own checksum lets damaged packets through. One MeshCore operator
[measured it for a week](https://github.com/meshcore-dev/MeshCore/issues/4040):
of 36,833 packets, 392 also arrived in an altered copy with a valid checksum, and
377 of those were damaged only in the last two bytes.

Meshtastic puts the signature at the end of the packet. So a genuine packet with
one flipped bit looks exactly like a forged one.

Lilyshark separates them this way:

- **Damaged signatures are recognised, not guessed at.** When a signature fails,
  the deck asks whether flipping one or two bits in its last two bytes would make
  it valid. There are 136 ways to do that. Trying each would cost 136
  verifications. Instead the check is rearranged so all 136 share one, and a
  failed signature costs about 1.4 times a normal one. A forger gains nothing:
  passing still needs a signature that is right in all but two bits.
- **Two versions of a packet are compared by how they differ.** Meshtastic's
  channel cipher preserves bit flips, so a few flipped bits on the air are a few
  flipped bits in the message. Four or fewer counts as damage.
- **Honest differences are accounted for:** private messages re-encrypted on
  every retry, traceroutes that grow at each hop, and signatures that are made
  fresh when a packet is sent again.
- **A key is only settled once it has been heard twice**, or a signature or the
  node number vouches for it, because the damage does not care that it hit a key.
- **"Direct" means direct.** Newer routers can relay without spending a hop, so
  the relay byte has to agree before a carrier frequency is held against a node.

## What it costs the deck

The figures come from the firmware built with the T-Deck's own compiler (the
pinned Arduino ESP32 2.0.17 toolchain) and run on Espressif's ESP32-S3
emulator. Emulator timings are estimates, not measurements on a T-Deck.

| | |
| --- | --- |
| A packet with no signature | under 0.1 ms |
| A good signature | about 0.17 s |
| A bad or damaged signature | about 0.24 s |
| State | about 25 KB, in PSRAM |
| Stack | about 6 KB at its deepest; the loop task is raised from 8 to 16 KB |
| Firmware | about 16 KB more flash |

The deck checks at most four signatures at once and then one every two seconds,
so a flood of signed packets cannot take over the deck. Signatures skipped
for that reason are counted, never treated as good.

## What it cannot tell you

- **It has not run on a T-Deck yet.** It passes on the desk: Meshtastic's own
  signature test data, every attack above staged through the real radio path in a
  test harness, simulated days of ordinary traffic, and the same tests on the
  emulated ESP32-S3.
- **A signed packet stalls the screen for a moment.** About a sixth of a second
  each. Most nodes do not sign, so this is rare today; it would become noticeable
  if a mesh signed everything.
- **The first key heard wins.** If the impostor announced first, the genuine
  owner is the one reported. That is why the advice is to ask in person.
- **An occasional single `BAD SIGNATURE` check is noise.** Heavier damage than two
  bits cannot be told from a forgery, which is why one alone is never an alert.
- **Most nodes do not sign.** Meshtastic added signatures in firmware 2.8, and
  since 2.8.2 the default setting leaves them off. The other checks do not need
  them.
- **A small forgery can pass as damage.** If somebody changes four bits or fewer
  of an unsigned message, one digit for example, it is counted as radio damage.
- **`TWO RADIOS` is the weakest finding.** Two radios within about 1.5 parts per
  million look like one, and the thresholds come from a model rather than from
  measurements.
- **A matching node number is not proof of ownership.** Since 2.8 the number is
  a 32-bit digest of the key, and a determined person can find another key with
  the same one.
- **A replayed genuine packet is genuine.** It is not reported.
- **Meshtastic only.** MeshCore and Reticulum traffic is ignored here.
- The damage figures come from one MeshCore network in one place.

## Where it lives

| | |
| --- | --- |
| `firmware/include/lilyshark/core/identity_watch.h` | The detector. No allocation, about 25 KB of state, kept in PSRAM on the deck |
| `firmware/include/lilyshark/protocols/meshtastic_signature.h` | What Meshtastic signs, and the check |
| `firmware/include/lilyshark/crypto/ed25519.h` | `ed25519CheckTrailer`, the damage-aware verification |
| `firmware/test/identity_watch/` | Signature vectors, staged attacks, and ordinary traffic |

Run the ordinary-traffic test for longer with
`LILYSHARK_SOAK_DAYS=60`. It fails if honest traffic ever raises an alert.
