# Security

## Reporting

Please report vulnerabilities through
[GitHub's private vulnerability reporting](../../security/advisories/new) on
this repository rather than in a public issue. Include the capture, pointer,
or input that triggers the problem when you can — every parser in this repo
has a host-side test harness, so a reproducing artifact is the fastest path
to a fix.

## Security model, in brief

Things this project deliberately does and does not do:

- **The firmware holds keys, in plaintext flash.** Its own private key for direct
  messages, any channel keys you add, and the public keys of nodes it has heard.
  Anyone holding the deck can read them. See
  [channel key security](docs/security/channel-key-security.md).
- **A node's first key is kept.** A different one is reported on WATCH and is not
  used until the operator accepts it. See
  [identity watch](docs/security/identity-watch.md).
- **The analyzer holds no Shelby keys.** The Shelby pointer's `encrypted` flag is
  a claim the radio heard; decryption happens where the key lives.
- **Untrusted bytes are verified before use.** A Shelby pointer is a claim
  about remote content. `scripts/shelby_pointer.py verify` enforces the
  commitment, size, and expiry before resolved bytes are served or analyzed.
- **Parsers reject rather than repair.** Both wire formats (`.lscap`,
  `SHLB`) are decoded with explicit length and consistency checks, and the
  C++ implementations are tested under AddressSanitizer and
  UndefinedBehaviorSanitizer with malformed-input cases.
- **Unknown frames stay raw.** Decoders add only the meaning they can prove;
  unknown or encrypted payloads are preserved as bytes, never guessed at.
- **The deck's location is opt-in, and coarse when shared.** SHARE POSITION is off
  by default and after a setup reset. While it is off the firmware sends no
  Meshtastic position and no MeshCore location, from its own GPS or a paired phone.
  On, every position is cut to 13 bits, the centre of a cell about 5.8 km tall, and
  the encoder itself refuses an invalid one. A paired phone and a linked analyzer
  still receive the exact fix over Bluetooth or USB. Versions up to
  `v0.1.0-alpha.8` broadcast the exact position by default.
- **Web API is read-mostly.** The deployed app proxies to a network indexer;
  it does not custody keys or sign transactions. Wallet interactions happen
  client-side through the standard Aptos wallet adapter.
