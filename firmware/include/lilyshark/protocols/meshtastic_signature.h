#pragma once

// Meshtastic packet signatures (firmware 2.8 and later).
//
// A signing node appends a 64-byte XEdDSA signature, made with the same
// Curve25519 identity it uses for private messages, as field 10 of the Data
// message. It covers the sender, packet id, recipient and every envelope field
// as well as the payload, in the fixed layout firmware 2.8.1 settled on.
//
// The layout is checked against signatures produced by Meshtastic's own
// signing code; see firmware/test/identity_watch.

#include "lilyshark/crypto/ed25519.h"
#include "lilyshark/protocols/meshtastic_payload.h"

#include <cstddef>
#include <cstdint>

namespace lilyshark {

inline constexpr std::size_t kMeshtasticSignatureSize = crypto::kEd25519SignatureSize;
/// version | from | id | to | portnum | request_id | reply_id | emoji |
/// bitfield | flags, ahead of the payload.
inline constexpr std::size_t kMeshtasticSignedHeaderSize = 34U;

/// Write the bytes a signature covers. Returns their length, or 0 when they
/// do not fit.
///
/// Also the canonical form of a message: two frames that say the same thing
/// produce the same bytes here even when their signatures differ, which they
/// do every time a node signs, because the signature is randomised.
std::size_t meshtasticSignedBytes(const MeshtasticEnvelope &envelope,
                                  std::uint32_t from_node, std::uint32_t packet_id,
                                  std::uint32_t to_node, std::uint8_t *out,
                                  std::size_t capacity) noexcept;

/// Check the signature in `envelope` against the sender's signing key, as
/// produced by crypto::ed25519KeyFromX25519. Invalid when there is none.
crypto::Ed25519Check checkMeshtasticSignature(
    const MeshtasticEnvelope &envelope, std::uint32_t from_node,
    std::uint32_t packet_id, std::uint32_t to_node,
    const std::uint8_t signing_key[crypto::kEd25519PublicKeySize]) noexcept;

/// The node number firmware 2.8 derives from a public key: its CRC-32.
///
/// A match shows a node is using a key-derived identity. It does not show who
/// owns the number, because anyone can search for a key with a chosen CRC.
std::uint32_t meshtasticNodeNumForKey(const std::uint8_t public_key[32]) noexcept;

} // namespace lilyshark
