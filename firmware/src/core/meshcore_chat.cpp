#include "lilyshark/protocols/meshcore_chat.h"

#include "lilyshark/core/settings_checksum.h"
#include "lilyshark/crypto/aes128.h"
#include "lilyshark/crypto/curve25519.h"
#include "lilyshark/crypto/ed25519.h"
#include "lilyshark/crypto/sha256.h"
#include "lilyshark/protocols/meshcore_decoder.h"

#include <cstdio>
#include <cstring>

namespace lilyshark {

const std::uint8_t kMeshCorePublicChannelKey[16] = {0x8b, 0x33, 0x87, 0xe9, 0xc5, 0xcd,
                                                    0xea, 0x6a, 0xc9, 0xe5, 0xed, 0xba,
                                                    0xa1, 0x15, 0xcd, 0x72};

namespace {

constexpr std::size_t kMacBytes = 2;
constexpr std::uint8_t kRouteFlood = 1;
constexpr std::uint8_t kRouteDirect = 2;
constexpr std::uint32_t kReceiptDelayMs = 200;
constexpr std::uint32_t kPathReplyDelayMs = 500;
/// Checking an advert's signature holds the main loop for about a sixth of a
/// second, and anybody can send one. This is the most of the loop they get.
constexpr std::uint32_t kVerifySpacingMs = 700;
constexpr std::uint8_t kMaxAttempts = 3;

constexpr std::uint8_t type(MeshCorePayloadType value) noexcept
{
    return static_cast<std::uint8_t>(value);
}

std::uint32_t read32(const std::uint8_t *in) noexcept
{
    return static_cast<std::uint32_t>(in[0]) | (static_cast<std::uint32_t>(in[1]) << 8U) |
           (static_cast<std::uint32_t>(in[2]) << 16U) | (static_cast<std::uint32_t>(in[3]) << 24U);
}

void write32(std::uint8_t *out, std::uint32_t value) noexcept
{
    for (unsigned index = 0; index < 4U; ++index) {
        out[index] = static_cast<std::uint8_t>(value >> (8U * index));
    }
}

bool due(std::uint32_t now_ms, std::uint32_t when_ms) noexcept
{
    return static_cast<std::int32_t>(now_ms - when_ms) >= 0;
}

std::size_t pathBytes(std::uint8_t encoded) noexcept
{
    return static_cast<std::size_t>(encoded & 0x3fU) * ((encoded >> 6U) + 1U);
}

bool validPath(std::uint8_t encoded) noexcept
{
    return (encoded >> 6U) != 3U && pathBytes(encoded) <= MeshCoreDecoder::kMaxPathBytes;
}

void hmacSha256(const std::uint8_t key[32], const std::uint8_t *data, std::size_t length,
                std::uint8_t digest[32]) noexcept
{
    std::uint8_t pad[crypto::kSha256BlockSize];
    std::memset(pad, 0x36, sizeof(pad));
    for (std::size_t index = 0; index < 32U; ++index) pad[index] ^= key[index];
    crypto::Sha256 hash;
    hash.update(pad, sizeof(pad));
    hash.update(data, length);
    hash.finish(digest);
    std::memset(pad, 0x5c, sizeof(pad));
    for (std::size_t index = 0; index < 32U; ++index) pad[index] ^= key[index];
    hash.reset();
    hash.update(pad, sizeof(pad));
    hash.update(digest, 32U);
    hash.finish(digest);
}

/// Copy text a stranger chose. The deck's fonts are ASCII, so each character
/// outside it becomes one '?', and control bytes never reach the screen or a
/// history file. Returns false when the bytes are not text at all: a two-byte
/// HMAC lets one wrong key in 65,536 through, and this is what stops the noise
/// behind it from being shown as a message.
bool copyText(char *out, std::size_t capacity, const std::uint8_t *in,
              std::size_t length) noexcept
{
    std::size_t written = 0;
    std::size_t index = 0;
    while (index < length && in[index] != 0U) {
        const std::uint8_t byte = in[index];
        std::size_t width = 1;
        if (byte >= 0xc2U && byte <= 0xdfU) width = 2;
        else if (byte >= 0xe0U && byte <= 0xefU) width = 3;
        else if (byte >= 0xf0U && byte <= 0xf4U) width = 4;
        else if (byte >= 0x80U) return false;
        if (index + width > length) return false;
        for (std::size_t tail = 1; tail < width; ++tail) {
            if ((in[index + tail] & 0xc0U) != 0x80U) return false;
        }
        char shown = '?';
        if (width == 1) shown = byte >= 32U && byte < 127U ? static_cast<char>(byte) : ' ';
        if (written + 1U < capacity) out[written++] = shown;
        index += width;
    }
    out[written] = '\0';
    return true;
}

std::size_t textLength(const std::uint8_t *in, std::size_t length) noexcept
{
    std::size_t count = 0;
    while (count < length && in[count] != 0U) ++count;
    return count;
}

/// What the recipient of a message sends back to prove it was read.
void messageReceipt(const std::uint8_t *plain, std::size_t length,
                    const std::uint8_t sender_key[32], std::uint8_t digest[32]) noexcept
{
    crypto::Sha256 hash;
    hash.update(plain, length);
    hash.update(sender_key, 32U);
    hash.finish(digest);
}

bool validIdentity(const MeshCoreIdentity &self) noexcept
{
    return self.public_key != nullptr && self.private_key != nullptr;
}

} // namespace

void meshCoreHashtagKey(const char *name, std::uint8_t key[16]) noexcept
{
    std::uint8_t digest[32];
    crypto::sha256(reinterpret_cast<const std::uint8_t *>(name), std::strlen(name), digest);
    std::memcpy(key, digest, 16U);
}

void meshCoreSharedSecret(std::uint8_t secret[32], const std::uint8_t their_public_key[32],
                          const std::uint8_t our_private_key[64]) noexcept
{
    std::uint8_t point[32];
    crypto::x25519KeyFromEd25519(point, their_public_key);
    crypto::x25519(secret, our_private_key, point);
}

std::size_t meshCoreSeal(const std::uint8_t secret[32], const std::uint8_t *plain,
                         std::size_t length, std::uint8_t *out, std::size_t capacity) noexcept
{
    const std::size_t padded = (length + 15U) / 16U * 16U;
    if (length == 0U || kMacBytes + padded > capacity) return 0;
    const crypto::Aes128 cipher(secret);
    for (std::size_t offset = 0; offset < padded; offset += 16U) {
        std::uint8_t block[16]{};
        const std::size_t left = length - offset;
        std::memcpy(block, plain + offset, left < 16U ? left : 16U);
        cipher.encryptBlock(block, out + kMacBytes + offset);
    }
    std::uint8_t digest[32];
    hmacSha256(secret, out + kMacBytes, padded, digest);
    std::memcpy(out, digest, kMacBytes);
    return kMacBytes + padded;
}

std::size_t meshCoreOpen(const std::uint8_t secret[32], const std::uint8_t *sealed,
                         std::size_t length, std::uint8_t *out, std::size_t capacity) noexcept
{
    if (length <= kMacBytes) return 0;
    const std::size_t body = length - kMacBytes;
    if (body % 16U != 0U || body > capacity) return 0;
    std::uint8_t digest[32];
    hmacSha256(secret, sealed + kMacBytes, body, digest);
    if (std::memcmp(digest, sealed, kMacBytes) != 0) return 0;
    const crypto::Aes128 cipher(secret);
    for (std::size_t offset = 0; offset < body; offset += 16U) {
        cipher.decryptBlock(sealed + kMacBytes + offset, out + offset);
    }
    return body;
}

bool MeshCoreChat::parse(const std::uint8_t *frame, std::size_t length, Envelope &out) noexcept
{
    if (frame == nullptr || length < 2U || length > kMeshCoreMaxFrameBytes) return false;
    const std::uint8_t header = frame[0];
    if ((header >> 6U) != 0U) return false;  // a future payload version
    const std::uint8_t route = header & 3U;
    out.type = (header >> 2U) & 0x0fU;
    out.flood = route < 2U;
    std::size_t cursor = 1;
    if (route == 0U || route == 3U) cursor += 4U;  // transport codes
    if (cursor >= length) return false;
    out.path_length = frame[cursor++];
    if (!validPath(out.path_length)) return false;
    out.path = frame + cursor;
    cursor += pathBytes(out.path_length);
    if (cursor >= length) return false;
    out.payload = frame + cursor;
    out.payload_length = length - cursor;
    return out.payload_length <= kMeshCoreMaxPayloadBytes;
}

bool MeshCoreChat::alreadySeen(std::uint8_t frame_type, const std::uint8_t *payload,
                               std::size_t length) noexcept
{
    std::uint8_t digest[32];
    crypto::Sha256 hash;
    hash.update(&frame_type, 1U);
    hash.update(payload, length);
    hash.finish(digest);
    for (const auto &entry : seen_) {
        if (std::memcmp(entry, digest, sizeof(entry)) == 0) return true;
    }
    std::memcpy(seen_[seen_next_], digest, sizeof(seen_[0]));
    seen_next_ = (seen_next_ + 1U) % (sizeof(seen_) / sizeof(seen_[0]));
    return false;
}

MeshCoreEvent MeshCoreChat::receive(const std::uint8_t *frame, std::size_t length,
                                    const MeshCoreIdentity &self, const ChannelKeyProvider *keys,
                                    std::uint32_t now_ms) noexcept
{
    Envelope envelope{};
    if (!validIdentity(self) || !parse(frame, length, envelope)) return {};

    // A receipt counts wherever along its path it is overheard.
    if (envelope.type == type(MeshCorePayloadType::Acknowledgement)) {
        return envelope.payload_length >= 4U ? takeReceipt(read32(envelope.payload))
                                             : MeshCoreEvent{};
    }
    if (envelope.type == type(MeshCorePayloadType::Multipart)) {
        const bool receipt = envelope.payload_length >= 5U &&
                             (envelope.payload[0] & 0x0fU) ==
                                 type(MeshCorePayloadType::Acknowledgement);
        return receipt ? takeReceipt(read32(envelope.payload + 1)) : MeshCoreEvent{};
    }
    // A routed frame with hops left is on its way to a repeater, not to us.
    if (!envelope.flood && (envelope.path_length & 0x3fU) != 0U) return {};

    if (envelope.type == type(MeshCorePayloadType::Advertisement)) {
        return receiveAdvert(envelope, self, now_ms);
    }
    if (envelope.type == type(MeshCorePayloadType::TextMessage) ||
        envelope.type == type(MeshCorePayloadType::ReturnedPath)) {
        return receiveSealed(envelope, self, now_ms);
    }
    if (envelope.type == type(MeshCorePayloadType::GroupText)) {
        return receiveChannel(envelope, keys);
    }
    return {};
}

MeshCoreEvent MeshCoreChat::receiveAdvert(const Envelope &envelope, const MeshCoreIdentity &self,
                                          std::uint32_t now_ms) noexcept
{
    const std::uint8_t *payload = envelope.payload;
    if (envelope.payload_length <= kMeshCoreAdvertFixedPayloadBytes) return {};
    const std::size_t app_length = envelope.payload_length - kMeshCoreAdvertFixedPayloadBytes;
    if (app_length > kMeshCoreMaxAdvertAppDataBytes) return {};
    if (payload[0] == 0x00U || payload[0] == 0xffU) return {};
    if (std::memcmp(payload, self.public_key, 32U) == 0) return {};

    const std::uint32_t timestamp = read32(payload + 32);
    const std::uint8_t *app = payload + kMeshCoreAdvertFixedPayloadBytes;
    // Only people. A repeater cannot be written to, and a city has enough of
    // them to push everybody else out of the list.
    const std::uint8_t flags = app[0];
    if ((flags & 0x0fU) != static_cast<std::uint8_t>(MeshCoreNodeType::Chat) ||
        (flags & 0x80U) == 0U) {
        return {};
    }
    std::size_t cursor = 1;
    const bool has_location = (flags & 0x10U) != 0U;
    const std::size_t location_at = cursor;
    if (has_location) cursor += 8U;
    if ((flags & 0x20U) != 0U) cursor += 2U;
    if ((flags & 0x40U) != 0U) cursor += 2U;
    if (cursor >= app_length) return {};
    char name[kMeshCoreNameCapacity];
    if (!copyText(name, sizeof(name), app + cursor, app_length - cursor) || name[0] == '\0') {
        return {};
    }

    // The cheap questions come first, because the signature is not cheap.
    MeshCoreContact *contact = findKey(payload);
    if (contact != nullptr && timestamp <= contact->last_advert_timestamp) return {};
    if (verified_once_ && !due(now_ms, last_verify_ms_ + kVerifySpacingMs)) return {};
    if (alreadySeen(envelope.type, payload, envelope.payload_length)) return {};
    verified_once_ = true;
    last_verify_ms_ = now_ms;
    std::uint8_t message[kMeshCoreAdvertSignedMessageBytes];
    const std::size_t message_length = encodeMeshCoreAdvertSignedMessage(
        payload, timestamp, app, app_length, message, sizeof(message));
    if (message_length == 0U ||
        !crypto::ed25519Verify(payload + 36, message, message_length, payload)) {
        return {};
    }

    MeshCoreEvent event{};
    event.kind = MeshCoreEventKind::ContactUpdated;
    if (contact == nullptr) {
        contact = slotForNewContact();
        *contact = MeshCoreContact{};
        std::memcpy(contact->public_key, payload, 32U);
        contact->used = true;
        event.kind = MeshCoreEventKind::ContactNew;
    }
    contact->last_advert_timestamp = timestamp;
    contact->last_heard_ms = now_ms;
    contact->heard_this_run = true;
    contact->hops = envelope.path_length & 0x3fU;
    std::memcpy(contact->name, name, sizeof(name));
    if (has_location) {
        contact->latitude_micros = static_cast<std::int32_t>(read32(app + location_at));
        contact->longitude_micros = static_cast<std::int32_t>(read32(app + location_at + 4U));
        contact->has_location = contact->latitude_micros >= -90000000 &&
                                contact->latitude_micros <= 90000000 &&
                                contact->longitude_micros >= -180000000 &&
                                contact->longitude_micros <= 180000000 &&
                                (contact->latitude_micros != 0 || contact->longitude_micros != 0);
    }
    ++revision_;
    event.contact = contact;
    event.timestamp = timestamp;
    event.hops = envelope.path_length & 0x3fU;
    return event;
}

MeshCoreEvent MeshCoreChat::receiveSealed(const Envelope &envelope, const MeshCoreIdentity &self,
                                          std::uint32_t now_ms) noexcept
{
    const std::uint8_t *payload = envelope.payload;
    if (envelope.payload_length < 2U + kMacBytes + 16U || payload[0] != self.public_key[0]) {
        return {};
    }
    if (alreadySeen(envelope.type, payload, envelope.payload_length)) return {};

    // One byte names the sender, so several people can match it. The HMAC says
    // which of them it was.
    std::uint8_t plain[kMeshCoreMaxPayloadBytes];
    std::size_t length = 0;
    MeshCoreContact *contact = nullptr;
    for (MeshCoreContact &candidate : contacts_) {
        if (!candidate.used || candidate.public_key[0] != payload[1]) continue;
        ensureSecret(candidate, self);
        length = meshCoreOpen(candidate.secret, payload + 2, envelope.payload_length - 2U, plain,
                              sizeof(plain));
        if (length == 0U) continue;
        contact = &candidate;
        break;
    }
    if (contact == nullptr) return {};
    contact->last_heard_ms = now_ms;
    contact->heard_this_run = true;

    if (envelope.type == type(MeshCorePayloadType::ReturnedPath)) {
        const std::uint8_t path_length = plain[0];
        if (!validPath(path_length)) return {};
        const std::size_t extra_at = 1U + pathBytes(path_length);
        if (extra_at >= length) return {};
        contact->out_path_length = path_length;
        std::memcpy(contact->out_path, plain + 1, pathBytes(path_length));
        if (envelope.flood) {
            (void)sendPathReturn(*contact, envelope, nullptr, self, now_ms + kPathReplyDelayMs);
        }
        const bool receipt = (plain[extra_at] & 0x0fU) ==
                                 type(MeshCorePayloadType::Acknowledgement) &&
                             extra_at + 5U <= length;
        return receipt ? takeReceipt(read32(plain + extra_at + 1U)) : MeshCoreEvent{};
    }

    // Plain text only. Room posts and remote commands are other features.
    if ((plain[4] >> 2U) != 0U) return {};
    MeshCoreEvent event{};
    if (!copyText(event.text, sizeof(event.text), plain + 5, length - 5U)) return {};
    const std::size_t text_length = textLength(plain + 5, length - 5U);
    if (text_length == 0U) return {};

    std::uint8_t digest[32];
    messageReceipt(plain, 5U + text_length, contact->public_key, digest);
    std::uint8_t receipt[6];
    std::memcpy(receipt, digest, 4U);
    const std::size_t attempt_at = 5U + text_length + 1U;
    receipt[4] = attempt_at < length ? plain[attempt_at] : 0U;
    receipt[5] = randomByte();
    sendReceipt(*contact, envelope, receipt, self, now_ms);

    // The attempt number is left out of this digest, so a retry of a message we
    // already have is confirmed again and shown once.
    plain[4] = 0U;
    messageReceipt(plain, 5U + text_length, contact->public_key, digest);
    const std::uint32_t message = read32(digest);
    const bool repeat = message == contact->last_message;
    if (!contact->talked_to || !repeat) ++revision_;
    contact->last_message = message;
    contact->talked_to = true;
    if (repeat) return {};

    event.kind = MeshCoreEventKind::DirectText;
    event.contact = contact;
    event.timestamp = read32(plain);
    event.hops = envelope.flood ? (envelope.path_length & 0x3fU) : 0U;
    std::memcpy(event.sender, contact->name, sizeof(event.sender));
    return event;
}

MeshCoreEvent MeshCoreChat::receiveChannel(const Envelope &envelope,
                                           const ChannelKeyProvider *keys) noexcept
{
    if (envelope.payload_length < 1U + kMacBytes + 16U) return {};
    if (alreadySeen(envelope.type, envelope.payload, envelope.payload_length)) return {};
    const int stored = keys != nullptr ? static_cast<int>(keys->channelKeyCount()) : 0;
    for (int slot = -1; slot < stored; ++slot) {
        const std::uint8_t *key = slot < 0
            ? kMeshCorePublicChannelKey
            : keys->channelKeyBytes(static_cast<std::size_t>(slot));
        if (key == nullptr) continue;
        std::uint8_t digest[32];
        crypto::sha256(key, 16U, digest);
        if (digest[0] != envelope.payload[0]) continue;
        std::uint8_t secret[32]{};
        std::memcpy(secret, key, 16U);
        std::uint8_t plain[kMeshCoreMaxPayloadBytes];
        const std::size_t length = meshCoreOpen(secret, envelope.payload + 1,
                                                envelope.payload_length - 1U, plain,
                                                sizeof(plain));
        if (length == 0U) continue;
        if ((plain[4] >> 2U) != 0U) return {};

        char line[kMeshCoreMaxPayloadBytes + 1];
        if (!copyText(line, sizeof(line), plain + 5, length - 5U) || line[0] == '\0') return {};
        MeshCoreEvent event{};
        event.kind = MeshCoreEventKind::ChannelText;
        event.channel_slot = slot;
        event.timestamp = read32(plain);
        event.hops = envelope.path_length & 0x3fU;
        const char *text = line;
        const char *colon = std::strstr(line, ": ");
        if (colon != nullptr && colon != line &&
            static_cast<std::size_t>(colon - line) < sizeof(event.sender)) {
            std::memcpy(event.sender, line, static_cast<std::size_t>(colon - line));
            text = colon + 2;
        }
        std::snprintf(event.text, sizeof(event.text), "%.160s", text);
        return event;
    }
    return {};
}

MeshCoreEvent MeshCoreChat::takeReceipt(std::uint32_t receipt) noexcept
{
    for (Pending &pending : pending_) {
        if (!pending.used) continue;
        for (std::uint8_t index = 0; index < pending.attempts; ++index) {
            if (pending.receipts[index] != receipt) continue;
            pending.used = false;
            MeshCoreEvent event{};
            event.kind = MeshCoreEventKind::Delivered;
            event.message_id = pending.id;
            event.contact = findKey(pending.contact_key);
            return event;
        }
    }
    return {};
}

void MeshCoreChat::sendReceipt(MeshCoreContact &contact, const Envelope &envelope,
                               const std::uint8_t receipt[6], const MeshCoreIdentity &self,
                               std::uint32_t now_ms) noexcept
{
    // Whoever flooded has no route to us yet. Give them one, with the receipt
    // inside it.
    if (envelope.flood) {
        (void)sendPathReturn(contact, envelope, receipt, self, now_ms + kReceiptDelayMs);
        return;
    }
    const bool routed = contact.out_path_length != kMeshCorePathUnknown;
    (void)queue(type(MeshCorePayloadType::Acknowledgement), routed ? &contact : nullptr, receipt,
                6U, now_ms + kReceiptDelayMs);
}

bool MeshCoreChat::sendPathReturn(const MeshCoreContact &contact, const Envelope &envelope,
                                  const std::uint8_t *receipt, const MeshCoreIdentity &self,
                                  std::uint32_t due_ms) noexcept
{
    std::uint8_t plain[1 + MeshCoreDecoder::kMaxPathBytes + 7];
    std::size_t length = 0;
    plain[length++] = envelope.path_length;
    std::memcpy(plain + length, envelope.path, pathBytes(envelope.path_length));
    length += pathBytes(envelope.path_length);
    if (receipt != nullptr) {
        plain[length++] = type(MeshCorePayloadType::Acknowledgement);
        std::memcpy(plain + length, receipt, 6U);
        length += 6U;
    } else {
        plain[length++] = 0xffU;
        for (unsigned index = 0; index < 4U; ++index) plain[length++] = randomByte();
    }
    std::uint8_t payload[kMeshCoreMaxPayloadBytes];
    payload[0] = contact.public_key[0];
    payload[1] = self.public_key[0];
    const std::size_t sealed =
        meshCoreSeal(contact.secret, plain, length, payload + 2, sizeof(payload) - 2U);
    // A receipt floods, because the sender flooded to find us. The answer to a
    // path goes back along it.
    return sealed != 0U && queue(type(MeshCorePayloadType::ReturnedPath),
                                 receipt != nullptr ? nullptr : &contact, payload, 2U + sealed,
                                 due_ms);
}

bool MeshCoreChat::queue(std::uint8_t frame_type, const MeshCoreContact *contact,
                         const std::uint8_t *payload, std::size_t length,
                         std::uint32_t due_ms) noexcept
{
    const std::uint8_t path_length = contact != nullptr ? contact->out_path_length : 0U;
    const std::size_t path = pathBytes(path_length);
    const std::size_t total = 2U + path + length;
    if (!validPath(path_length) || total > kMeshCoreMaxFrameBytes) return false;
    for (Outgoing &slot : outgoing_) {
        if (slot.length != 0U) continue;
        slot.bytes[0] = static_cast<std::uint8_t>((frame_type << 2U) |
                                                  (contact != nullptr ? kRouteDirect : kRouteFlood));
        slot.bytes[1] = path_length;
        if (path != 0U) std::memcpy(slot.bytes + 2, contact->out_path, path);
        std::memcpy(slot.bytes + 2U + path, payload, length);
        slot.length = static_cast<std::uint16_t>(total);
        slot.due_ms = due_ms;
        // A repeater will play this back at us.
        (void)alreadySeen(frame_type, payload, length);
        return true;
    }
    return false;
}

std::size_t MeshCoreChat::nextFrame(std::uint32_t now_ms, std::uint8_t *out,
                                    std::size_t capacity) noexcept
{
    Outgoing *first = nullptr;
    for (Outgoing &slot : outgoing_) {
        if (slot.length == 0U || !due(now_ms, slot.due_ms)) continue;
        if (first == nullptr || static_cast<std::int32_t>(slot.due_ms - first->due_ms) < 0) {
            first = &slot;
        }
    }
    if (first == nullptr || out == nullptr || first->length > capacity) return 0;
    const std::size_t length = first->length;
    std::memcpy(out, first->bytes, length);
    first->length = 0U;
    return length;
}

std::uint32_t MeshCoreChat::sendDirect(std::uint32_t contact_id, const char *text,
                                       std::uint32_t timestamp, const MeshCoreIdentity &self,
                                       std::uint32_t now_ms) noexcept
{
    if (!validIdentity(self) || text == nullptr || text[0] == '\0' || timestamp == 0U) return 0;
    if (std::strlen(text) > kMeshCoreMaxTextBytes) return 0;
    MeshCoreContact *contact = nullptr;
    for (MeshCoreContact &candidate : contacts_) {
        if (candidate.used && candidate.id() == contact_id) contact = &candidate;
    }
    if (contact == nullptr) return 0;
    for (Pending &pending : pending_) {
        if (pending.used) continue;
        pending = Pending{};
        std::memcpy(pending.contact_key, contact->public_key, 32U);
        pending.id = timestamp;
        std::snprintf(pending.text, sizeof(pending.text), "%s", text);
        if (!attempt(pending, self, now_ms)) return 0;
        pending.used = true;
        if (!contact->talked_to) ++revision_;
        contact->talked_to = true;
        return pending.id;
    }
    return 0;
}

bool MeshCoreChat::attempt(Pending &pending, const MeshCoreIdentity &self,
                           std::uint32_t now_ms) noexcept
{
    MeshCoreContact *contact = findKey(pending.contact_key);
    if (contact == nullptr || pending.attempts >= kMaxAttempts) return false;
    ensureSecret(*contact, self);
    // The last try floods. A route that stopped answering may be the problem.
    if (pending.attempts + 1U == kMaxAttempts) contact->out_path_length = kMeshCorePathUnknown;
    const bool routed = contact->out_path_length != kMeshCorePathUnknown;

    std::uint8_t plain[5 + kMeshCoreMaxTextBytes];
    const std::size_t length = 5U + std::strlen(pending.text);
    write32(plain, pending.id);
    plain[4] = pending.attempts;
    std::memcpy(plain + 5, pending.text, length - 5U);
    std::uint8_t digest[32];
    messageReceipt(plain, length, self.public_key, digest);

    std::uint8_t payload[kMeshCoreMaxPayloadBytes];
    payload[0] = contact->public_key[0];
    payload[1] = self.public_key[0];
    const std::size_t sealed =
        meshCoreSeal(contact->secret, plain, length, payload + 2, sizeof(payload) - 2U);
    if (sealed == 0U || !queue(type(MeshCorePayloadType::TextMessage),
                               routed ? contact : nullptr, payload, 2U + sealed, now_ms)) {
        return false;
    }
    pending.receipts[pending.attempts++] = read32(digest);
    // MeshCore's own patience: sixteen airtimes for a flood, six and a quarter
    // second per hop along a route.
    const std::uint32_t air = airtime_ != nullptr ? airtime_(4U + sealed) : 300U;
    const std::uint32_t hops = (contact->out_path_length & 0x3fU) + 1U;
    pending.deadline_ms = now_ms + 500U + (routed ? (air * 6U + 250U) * hops : air * 16U);
    return true;
}

bool MeshCoreChat::sendChannel(const std::uint8_t key[16], const char *sender, const char *text,
                               std::uint32_t timestamp, std::uint32_t now_ms) noexcept
{
    if (key == nullptr || sender == nullptr || text == nullptr || text[0] == '\0') return false;
    char line[kMeshCoreMaxTextBytes + 1];
    const int wanted = std::snprintf(line, sizeof(line), "%s: %s", sender, text);
    // Refused rather than cut short: the sender would not know what was lost.
    if (wanted < 0 || static_cast<std::size_t>(wanted) >= sizeof(line)) return false;
    std::uint8_t plain[5 + kMeshCoreMaxTextBytes];
    write32(plain, timestamp);
    plain[4] = 0U;
    std::memcpy(plain + 5, line, static_cast<std::size_t>(wanted));
    std::uint8_t secret[32]{};
    std::memcpy(secret, key, 16U);
    std::uint8_t digest[32];
    crypto::sha256(key, 16U, digest);
    std::uint8_t payload[kMeshCoreMaxPayloadBytes];
    payload[0] = digest[0];
    const std::size_t sealed = meshCoreSeal(secret, plain, 5U + static_cast<std::size_t>(wanted),
                                            payload + 1, sizeof(payload) - 1U);
    return sealed != 0U && queue(type(MeshCorePayloadType::GroupText), nullptr, payload,
                                 1U + sealed, now_ms);
}

MeshCoreEvent MeshCoreChat::service(const MeshCoreIdentity &self, std::uint32_t now_ms) noexcept
{
    if (!validIdentity(self)) return {};
    for (Pending &pending : pending_) {
        if (!pending.used || !due(now_ms, pending.deadline_ms)) continue;
        if (attempt(pending, self, now_ms)) return {};
        pending.used = false;
        MeshCoreEvent event{};
        event.kind = MeshCoreEventKind::Unconfirmed;
        event.message_id = pending.id;
        event.contact = findKey(pending.contact_key);
        return event;
    }
    return {};
}

void MeshCoreChat::abandonTraffic() noexcept
{
    for (Outgoing &slot : outgoing_) slot.length = 0U;
    for (Pending &pending : pending_) pending.used = false;
}

void MeshCoreChat::clear() noexcept
{
    abandonTraffic();
    for (MeshCoreContact &contact : contacts_) contact = MeshCoreContact{};
    ++revision_;
}

void MeshCoreChat::ensureSecret(MeshCoreContact &contact, const MeshCoreIdentity &self) noexcept
{
    if (contact.has_secret) return;
    meshCoreSharedSecret(contact.secret, contact.public_key, self.private_key);
    contact.has_secret = true;
}

MeshCoreContact *MeshCoreChat::findKey(const std::uint8_t public_key[32]) noexcept
{
    for (MeshCoreContact &contact : contacts_) {
        if (contact.used && std::memcmp(contact.public_key, public_key, 32U) == 0) return &contact;
    }
    return nullptr;
}

MeshCoreContact *MeshCoreChat::slotForNewContact() noexcept
{
    MeshCoreContact *oldest = nullptr;
    for (MeshCoreContact &contact : contacts_) {
        if (!contact.used) return &contact;
        if (oldest == nullptr) {
            oldest = &contact;
            continue;
        }
        if (contact.talked_to != oldest->talked_to) {
            if (oldest->talked_to) oldest = &contact;
            continue;
        }
        if (contact.last_advert_timestamp < oldest->last_advert_timestamp) oldest = &contact;
    }
    return oldest;
}

const MeshCoreContact *MeshCoreChat::contact(std::uint32_t id) const noexcept
{
    for (const MeshCoreContact &contact : contacts_) {
        if (contact.used && contact.id() == id) return &contact;
    }
    return nullptr;
}

void MeshCoreChat::noteSignal(std::uint32_t id, std::int16_t snr_db_x10,
                              std::int16_t rssi_dbm_x10) noexcept
{
    for (MeshCoreContact &contact : contacts_) {
        if (!contact.used || contact.id() != id) continue;
        contact.has_signal = true;
        contact.snr_db_x10 = snr_db_x10;
        contact.rssi_dbm_x10 = rssi_dbm_x10;
    }
}

const MeshCoreContact *MeshCoreChat::contactAt(std::size_t index) const noexcept
{
    return index < kMeshCoreContactCapacity && contacts_[index].used ? &contacts_[index] : nullptr;
}

// Record: "LSMC", version, count, two zero bytes, 24 entries, CRC-32. An entry is
// the public key, 31 bytes of name, a flags byte, the last advert timestamp and
// the last message digest.
bool MeshCoreChat::encodeContacts(std::uint8_t *out, std::size_t size) const noexcept
{
    if (out == nullptr || size != kMeshCoreContactRecordSize) return false;
    std::memset(out, 0, size);
    std::memcpy(out, "LSMC", 4U);
    out[4] = 1U;
    bool taken[kMeshCoreContactCapacity]{};
    std::size_t count = 0;
    for (; count < kMeshCoreSavedContacts; ++count) {
        std::size_t best = kMeshCoreContactCapacity;
        for (std::size_t index = 0; index < kMeshCoreContactCapacity; ++index) {
            const MeshCoreContact &candidate = contacts_[index];
            if (!candidate.used || taken[index]) continue;
            if (best == kMeshCoreContactCapacity) {
                best = index;
                continue;
            }
            const MeshCoreContact &current = contacts_[best];
            if (candidate.talked_to != current.talked_to) {
                if (candidate.talked_to) best = index;
            } else if (candidate.last_advert_timestamp > current.last_advert_timestamp) {
                best = index;
            }
        }
        if (best == kMeshCoreContactCapacity) break;
        taken[best] = true;
        std::uint8_t *entry = out + 8U + count * 72U;
        std::memcpy(entry, contacts_[best].public_key, 32U);
        std::memcpy(entry + 32, contacts_[best].name, 31U);
        entry[63] = contacts_[best].talked_to ? 1U : 0U;
        write32(entry + 64, contacts_[best].last_advert_timestamp);
        write32(entry + 68, contacts_[best].last_message);
    }
    out[5] = static_cast<std::uint8_t>(count);
    write32(out + size - 4U, settingsCrc32(out, size - 4U));
    return true;
}

bool MeshCoreChat::decodeContacts(const std::uint8_t *in, std::size_t size) noexcept
{
    if (in == nullptr || size != kMeshCoreContactRecordSize || std::memcmp(in, "LSMC", 4U) != 0 ||
        in[4] != 1U || in[5] > kMeshCoreSavedContacts ||
        read32(in + size - 4U) != settingsCrc32(in, size - 4U)) {
        return false;
    }
    clear();
    for (std::size_t index = 0; index < in[5]; ++index) {
        const std::uint8_t *entry = in + 8U + index * 72U;
        MeshCoreContact &contact = contacts_[index];
        std::memcpy(contact.public_key, entry, 32U);
        std::memcpy(contact.name, entry + 32, 31U);
        contact.name[31] = '\0';
        contact.talked_to = entry[63] != 0U;
        contact.last_advert_timestamp = read32(entry + 64);
        contact.last_message = read32(entry + 68);
        contact.used = true;
    }
    return true;
}

} // namespace lilyshark
