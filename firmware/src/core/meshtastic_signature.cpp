#include "lilyshark/protocols/meshtastic_signature.h"

#include <cstring>

namespace lilyshark {
namespace {

constexpr std::uint8_t kSigningVersion = 0x01U;
constexpr std::uint8_t kFlagWantResponse = 0x01U;
constexpr std::uint8_t kFlagHasBitfield = 0x02U;
constexpr std::size_t kMaxSignedPayload = 255U;

void appendLe32(std::uint8_t *&cursor, std::uint32_t value) noexcept
{
    for (unsigned shift = 0; shift < 32U; shift += 8U) {
        *cursor++ = static_cast<std::uint8_t>(value >> shift);
    }
}

} // namespace

std::size_t meshtasticSignedBytes(const MeshtasticEnvelope &envelope,
                                  std::uint32_t from_node, std::uint32_t packet_id,
                                  std::uint32_t to_node, std::uint8_t *out,
                                  std::size_t capacity) noexcept
{
    const std::size_t total = kMeshtasticSignedHeaderSize + envelope.payload_length;
    if (out == nullptr || total > capacity) return 0;
    std::uint8_t *cursor = out;
    *cursor++ = kSigningVersion;
    appendLe32(cursor, from_node);
    appendLe32(cursor, packet_id);
    appendLe32(cursor, to_node);
    appendLe32(cursor, envelope.portnum);
    appendLe32(cursor, envelope.request_id);
    appendLe32(cursor, envelope.reply_id);
    appendLe32(cursor, envelope.emoji);
    // An absent bitfield signs as zero, with its absence recorded in the
    // flags, so removing the field is not the same as sending it empty.
    appendLe32(cursor, envelope.has_bitfield ? envelope.bitfield : 0U);
    *cursor++ = static_cast<std::uint8_t>(
        (envelope.want_response ? kFlagWantResponse : 0U) |
        (envelope.has_bitfield ? kFlagHasBitfield : 0U));
    if (envelope.payload_length != 0U) {
        std::memcpy(cursor, envelope.payload, envelope.payload_length);
    }
    return total;
}

crypto::Ed25519Check checkMeshtasticSignature(
    const MeshtasticEnvelope &envelope, std::uint32_t from_node,
    std::uint32_t packet_id, std::uint32_t to_node,
    const std::uint8_t signing_key[crypto::kEd25519PublicKeySize]) noexcept
{
    if (envelope.signature == nullptr ||
        envelope.signature_length != kMeshtasticSignatureSize) {
        return crypto::Ed25519Check::Invalid;
    }
    std::uint8_t message[kMeshtasticSignedHeaderSize + kMaxSignedPayload];
    const std::size_t length = meshtasticSignedBytes(envelope, from_node, packet_id, to_node,
                                                     message, sizeof(message));
    if (length == 0U) return crypto::Ed25519Check::Invalid;
    return crypto::ed25519CheckTrailer(envelope.signature, message, length, signing_key);
}

std::uint32_t meshtasticNodeNumForKey(const std::uint8_t public_key[32]) noexcept
{
    std::uint32_t crc = 0xffffffffU;
    for (std::size_t index = 0; index < 32U; ++index) {
        crc ^= public_key[index];
        for (int bit = 0; bit < 8; ++bit) {
            crc = (crc >> 1U) ^ ((crc & 1U) != 0U ? 0xedb88320U : 0U);
        }
    }
    return ~crc;
}

} // namespace lilyshark
