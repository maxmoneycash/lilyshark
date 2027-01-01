#pragma once

// Reading a Meshtastic payload under the public default key, then under the
// keys the operator entered on the device.
//
// Meshtastic ships every radio with the same well-known channel key, and the
// default LongFast channel uses it. Traffic on that channel is therefore
// readable by anyone within earshot — which is a fact worth showing plainly
// rather than a protection worth defeating. Nothing here attacks a cipher: it
// applies a published key, and gives up the moment the result fails to parse.
//
// After the default key, each stored channel key is tried in the order the
// operator listed them, mirroring webapp/src/lib/dissect/meshtastic.ts. The
// distinction matters and is preserved all the way to the screen: success
// under the default key proves the traffic was never private, while success
// under a stored key proves only that the operator knew the channel's secret.
//
// A channel with a real PSK that the operator has not entered stays opaque,
// exactly as it should.

#include "lilyshark/core/channel_key_provider.h"

#include <cstddef>
#include <cstdint>

namespace lilyshark {

/// The published default channel key, shipped in every Meshtastic device
/// (Channels.h `defaultpsk`; the shorthand "AQ==" selects index 1, which is
/// this key unmodified).
inline constexpr std::uint8_t kMeshtasticDefaultPsk[16] = {
    0xd4, 0xf1, 0xbb, 0x3a, 0x20, 0x29, 0x07, 0x59,
    0xf0, 0xbc, 0xff, 0xab, 0xcf, 0x4e, 0x69, 0x01,
};

/// Meshtastic port numbers this build names. The rest decode fine and are
/// reported numerically — an analyzer should not hide a port it cannot name.
enum class MeshtasticPort : std::uint16_t {
    Unknown = 0,
    TextMessage = 1,
    Position = 3,
    NodeInfo = 4,
    Routing = 5,
    Telemetry = 67,
    Traceroute = 70,
    Neighborinfo = 71,
};

inline constexpr std::size_t kMeshtasticMaxTextBytes = 200;

struct MeshtasticPayload {
    /// True only when the decrypted bytes parsed as a well-formed message.
    bool readable = false;
    std::uint16_t portnum = 0;
    /// Length of the application payload inside the message.
    std::uint16_t payload_length = 0;
    /// Present only for a text message whose bytes are printable.
    bool has_text = false;
    std::uint16_t text_length = 0;
    char text[kMeshtasticMaxTextBytes + 1]{};
    bool has_position = false;
    double latitude_degrees = 0.0;
    double longitude_degrees = 0.0;
    /// Position.precision_bits (field 23): how many leading bits of each
    /// coordinate the sender kept. 32 is exact; 13 is stock's public-channel
    /// default, a cell about 5.8 km tall whose centre is the point above.
    bool has_precision_bits = false;
    std::uint32_t precision_bits = 0;
    /// Telemetry a node reports about itself (port 67). Each flag says the
    /// field was actually present -- a peer that reports voltage but not
    /// battery percent is common, and showing 0% for it would be a lie.
    bool has_telemetry = false;
    bool has_battery_level = false;
    /// 0-100. Meshtastic sends values above 100 to mean externally powered.
    std::uint8_t battery_level = 0;
    bool has_voltage = false;
    float voltage = 0.0F;
    bool has_channel_utilization = false;
    float channel_utilization = 0.0F;
    bool has_air_util_tx = false;
    float air_util_tx = 0.0F;
    bool has_uptime = false;
    std::uint32_t uptime_seconds = 0;
    bool has_temperature = false;
    float temperature_c = 0.0F;
    bool has_relative_humidity = false;
    float relative_humidity = 0.0F;

    /// A Routing acknowledgement names the packet it confirms here.
    bool has_request_id = false;
    std::uint32_t request_id = 0;
    bool has_names = false;
    /// The sender's Curve25519 public key, when its NodeInfo carried one.
    /// This is what makes a private reply possible: without it, a direct
    /// message to this node can only go out under the channel key everybody
    /// already has.
    bool has_public_key = false;
    std::uint8_t public_key[32]{};
    /// A User record was present, whether or not it carried a name or a key.
    /// `has_user && !has_public_key` is a node announcing itself without a
    /// key, which is a different thing from no announcement at all.
    bool has_user = false;
    /// The node says it is a licensed amateur station. Such a node has no
    /// private messages, so a forged claim strips them (CVE-2025-55292).
    bool is_licensed = false;
    char long_name[40]{};
    char short_name[8]{};
};

/// Which key read a payload. Never the key itself: `slot` is an index into the
/// operator's key list, so nothing downstream — a capture record, a screen, a
/// log line — can learn key material from a decode result.
enum class MeshtasticKeySource : std::uint8_t {
    /// Nothing read it. The payload stays opaque.
    None = 0,
    /// The published default channel key. The traffic was never private.
    DefaultKey,
    /// A key the operator stored on the device, identified by `slot`.
    StoredKey,
};

struct MeshtasticKeyState {
    MeshtasticKeySource source = MeshtasticKeySource::None;
    /// Provider index of the key that worked. Meaningful only when `source`
    /// is StoredKey.
    std::uint8_t slot = 0;
};

/// Short label for a port number, or "PORT n" when this build has no name.
const char *meshtasticPortLabel(std::uint16_t portnum) noexcept;

/// The Data message with nothing interpreted: every field the wire carries,
/// with `payload` and `signature` pointing into the caller's plaintext.
///
/// Signature checking needs these exact values, so they come from the same
/// strict parser that produces MeshtasticPayload. A second parser that read
/// the same bytes slightly differently would verify one message and show
/// another.
struct MeshtasticEnvelope {
    std::uint16_t portnum = 0;
    const std::uint8_t *payload = nullptr;
    std::size_t payload_length = 0;
    bool want_response = false;
    bool has_request_id = false;
    std::uint32_t request_id = 0;
    std::uint32_t reply_id = 0;
    std::uint32_t emoji = 0;
    bool has_bitfield = false;
    std::uint32_t bitfield = 0;
    /// Data.xeddsa_signature (field 10), present on nodes that sign. Null
    /// when absent; `signature_length` is whatever the wire said, so a
    /// malformed one is visible rather than silently dropped.
    const std::uint8_t *signature = nullptr;
    std::size_t signature_length = 0;
};

bool parseMeshtasticEnvelope(const std::uint8_t *plain, std::size_t length,
                             MeshtasticEnvelope &out) noexcept;

/// Parse an already-decrypted Data message — the same strict parse the
/// default-key path uses, for a payload that arrived under another lock.
bool parseMeshtasticData(const std::uint8_t *plain, std::size_t length,
                         MeshtasticPayload &out) noexcept;

/// Try to read `length` ciphertext bytes taken from immediately after the
/// 16-byte outer header, under the published default key only.
///
/// The nonce is rebuilt the way the firmware does — packet id as a 64-bit
/// little-endian value, then the sender's node number — so the caller passes
/// the two header fields rather than a nonce. Returns false, leaving `out`
/// untouched, whenever the plaintext does not parse: a wrong key produces
/// noise, and noise must never be presented as a message.
bool readMeshtasticPayload(const std::uint8_t *ciphertext,
                           std::size_t length,
                           std::uint32_t from_node,
                           std::uint32_t packet_id,
                           MeshtasticPayload &out) noexcept;

/// The same read, extended with the operator's stored channel keys.
///
/// The published default key is tried first — so passing a null or empty
/// provider is byte-for-byte the keyless behaviour above — and then each
/// stored key in the provider's order. The first plaintext that parses as a
/// Data message wins and `key_state` names the key that produced it. Failure
/// leaves both outputs untouched and the payload opaque: failing closed to
/// ciphertext is the honest result for a key nobody has.
bool readMeshtasticPayloadWithKeys(const std::uint8_t *ciphertext,
                                   std::size_t length,
                                   std::uint32_t from_node,
                                   std::uint32_t packet_id,
                                   const ChannelKeyProvider *keys,
                                   MeshtasticPayload &out,
                                   MeshtasticKeyState &key_state) noexcept;

/// Decrypt only: the plaintext Data message and the key that opened it.
/// `plain` must hold at least `length` bytes. This is the decryption
/// readMeshtasticPayloadWithKeys performs, exposed for callers that need the
/// bytes themselves.
bool openMeshtasticData(const std::uint8_t *ciphertext,
                        std::size_t length,
                        std::uint32_t from_node,
                        std::uint32_t packet_id,
                        const ChannelKeyProvider *keys,
                        std::uint8_t *plain,
                        std::size_t plain_capacity,
                        MeshtasticKeyState &key_state) noexcept;

} // namespace lilyshark
