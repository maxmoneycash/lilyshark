#include "lilyshark/core/identity_watch.h"

#include "lilyshark/crypto/ed25519.h"

#include <cstdio>
#include <cstring>

namespace lilyshark {
namespace {

constexpr std::uint64_t kMinuteUs = 60ULL * 1000000ULL;

/// Echoes of what this deck sent before it rebooted.
constexpr std::uint64_t kOwnNumberGraceUs = 2ULL * kMinuteUs;
/// How long a packet id is expected to stay unique.
constexpr std::uint64_t kRecentWindowUs = 15ULL * kMinuteUs;
/// Two unexplained bad signatures this close together are an alert. One is
/// not: a small share of radio damage falls outside what the checker can undo.
constexpr std::uint64_t kBadSignatureWindowUs = 10ULL * kMinuteUs;

/// A signature check takes a large fraction of a second on the deck, so a
/// flood of signed rubbish must not be able to buy unlimited time.
constexpr std::uint8_t kSignatureBurst = 4U;
constexpr std::uint64_t kSignatureRefillUs = 2ULL * 1000000ULL;

constexpr std::uint64_t kFloodWindowUs = 10ULL * kMinuteUs;

/// Carrier offsets are compared in parts per billion of the carrier. The
/// reference oscillators in these radios are good to a few parts per million
/// and drift slowly, so 1.5 ppm between consecutive packets is a different
/// radio rather than a warmer one.
constexpr std::int32_t kCarrierSplitPpb = 1500;
constexpr std::uint8_t kCarrierMinSamples = 4U;
constexpr std::uint8_t kCarrierMinSwitches = 6U;
/// A move with no return is a repaired or replaced node, not two of them.
constexpr std::uint8_t kCarrierAdoptSamples = 8U;
constexpr std::uint64_t kCarrierWindowUs = 60ULL * kMinuteUs;

constexpr std::uint16_t kTraceroutePort = 70U;
constexpr unsigned kDamageBits = 4U;

bool sameKey(const std::uint8_t *a, const std::uint8_t *b) noexcept
{
    return std::memcmp(a, b, 32U) == 0;
}

unsigned bitCount(std::uint32_t value) noexcept;

/// Two keys a few bits apart are one key and a bad reception. Unrelated keys
/// differ in about 128 bits, and nobody can make a key pair whose public half
/// lands this close to somebody else's.
bool sameKeyDamaged(const std::uint8_t *a, const std::uint8_t *b) noexcept
{
    unsigned bits = 0;
    for (std::size_t index = 0; index < 32U; ++index) {
        bits += bitCount(static_cast<std::uint32_t>(a[index] ^ b[index]));
    }
    return bits != 0U && bits <= kDamageBits;
}

unsigned bitCount(std::uint32_t value) noexcept
{
    unsigned count = 0;
    for (; value != 0U; value &= value - 1U) ++count;
    return count;
}

const std::uint8_t *payloadOf(const FrameRecord &record) noexcept
{
    return record.raw.bytes + record.decoded.payload_offset;
}

/// The frame came straight from the node it names, with no relay in between.
///
/// Equal hop counts are not enough: firmware 2.7 lets favourite routers pass a
/// packet on without spending a hop. The relay byte settles it, because every
/// transmitter writes its own number's low byte there.
bool heardDirectly(const DecodedPacket &packet) noexcept
{
    return packet.hasField(FieldHopStart) && packet.hasField(FieldHopLimit) &&
           packet.hop_start != 0U && packet.hop_start == packet.hop_limit &&
           !packet.hasAttribute(AttributeViaMqtt) && packet.relay_node != 0U &&
           packet.relay_node == static_cast<std::uint8_t>(packet.source & 0xffU);
}

std::uint32_t crc32(const std::uint8_t *bytes, std::size_t length) noexcept
{
    std::uint32_t crc = 0xffffffffU;
    for (std::size_t index = 0; index < length; ++index) {
        crc ^= bytes[index];
        for (int bit = 0; bit < 8; ++bit) {
            crc = (crc >> 1U) ^ ((crc & 1U) != 0U ? 0xedb88320U : 0U);
        }
    }
    return ~crc;
}

void putLe32(std::uint8_t *out, std::uint32_t value) noexcept
{
    for (unsigned index = 0; index < 4U; ++index) {
        out[index] = static_cast<std::uint8_t>(value >> (8U * index));
    }
}

std::uint32_t getLe32(const std::uint8_t *in) noexcept
{
    std::uint32_t value = 0;
    for (unsigned index = 0; index < 4U; ++index) {
        value |= static_cast<std::uint32_t>(in[index]) << (8U * index);
    }
    return value;
}

} // namespace

// ── Nodes ───────────────────────────────────────────────────────────────────

const IdentityWatch::Node *IdentityWatch::find(std::uint32_t number) const noexcept
{
    if (number == 0U) return nullptr;
    for (const Node &node : nodes_) {
        if (node.number == number) return &node;
    }
    return nullptr;
}

IdentityWatch::Node *IdentityWatch::find(std::uint32_t number) noexcept
{
    return const_cast<Node *>(static_cast<const IdentityWatch *>(this)->find(number));
}

IdentityWatch::Node *IdentityWatch::findOrAdd(std::uint32_t number, std::uint64_t now_us) noexcept
{
    if (Node *known = find(number)) return known;

    // Making room must not be something an attacker can use. Inventing node
    // numbers is free, so a stranger may only push out another stranger: first
    // the oldest with no key, then the oldest whose key never signed anything.
    // A node that has proved its key is never evicted, even if that means the
    // newcomer is not tracked.
    Node *slot = nullptr;
    auto rank = [](const Node &node) noexcept {
        if (node.number == 0U) return 0;
        return node.has_signed ? 3 : (node.has_key ? 2 : 1);
    };
    for (Node &node : nodes_) {
        if (slot == nullptr || rank(node) < rank(*slot) ||
            (rank(node) == rank(*slot) && node.last_seen_us < slot->last_seen_us)) {
            slot = &node;
        }
    }
    if (slot->has_signed) return nullptr;
    if (slot->has_key) ++pin_revision_;
    *slot = Node{};
    slot->number = number;
    slot->last_seen_us = now_us;
    return slot;
}

bool IdentityWatch::noteNewNumber(std::uint64_t now_us) noexcept
{
    const std::uint64_t oldest = new_numbers_us_[new_number_next_];
    new_numbers_us_[new_number_next_] = now_us;
    new_number_next_ = (new_number_next_ + 1U) % new_numbers_us_.size();
    // Everybody is new to a deck that has just been switched on.
    if (now_us - started_us_ < kFloodWindowUs || oldest == 0U) return false;
    return now_us - oldest < kFloodWindowUs && oldest - started_us_ >= kFloodWindowUs;
}

void IdentityWatch::pin(Node &node, const std::uint8_t key[32], bool from_net) noexcept
{
    std::memcpy(node.key, key, sizeof(node.key));
    crypto::ed25519KeyFromX25519(node.signing_key, key);
    node.has_key = true;
    node.has_candidate = false;
    node.has_signed = false;
    node.key_confirmed = meshtasticNodeNumForKey(key) == node.number;
    node.key_from_net = from_net;
    ++pin_revision_;
}

const std::uint8_t *IdentityWatch::keyFor(std::uint32_t number) const noexcept
{
    const Node *node = find(number);
    return node != nullptr && node->has_key ? node->key : nullptr;
}

bool IdentityWatch::acceptNewKey(std::uint32_t number) noexcept
{
    Node *node = find(number);
    if (node == nullptr || !node->has_candidate) return false;
    std::uint8_t key[32];
    std::memcpy(key, node->candidate, sizeof(key));
    pin(*node, key, false);
    node->key_confirmed = true;
    withdraw(number, IdentityFinding::KeyChanged);
    withdraw(number, IdentityFinding::KeyMismatch);
    withdraw(number, IdentityFinding::KeyRemoved);
    withdraw(number, IdentityFinding::ForgedSignature);
    return true;
}

std::size_t IdentityWatch::nodeCount(IdentityTrust trust) const noexcept
{
    std::size_t count = 0;
    for (const Node &node : nodes_) {
        if (node.number == 0U) continue;
        const IdentityTrust actual = node.has_signed ? IdentityTrust::Signed
                                     : node.has_key  ? IdentityTrust::KeyPinned
                                                     : IdentityTrust::NoKey;
        if (actual == trust) ++count;
    }
    return count;
}

bool IdentityWatch::findNode(std::uint32_t number, IdentityNodeView &out) const noexcept
{
    const Node *node = find(number);
    if (node == nullptr) return false;
    out = IdentityNodeView{};
    out.node = node->number;
    out.last_seen_us = node->last_seen_us;
    out.trust = node->has_signed ? IdentityTrust::Signed
                : node->has_key  ? IdentityTrust::KeyPinned
                                 : IdentityTrust::NoKey;
    out.has_candidate_key = node->has_candidate;
    std::memcpy(out.label, node->label, sizeof(out.label));
    return true;
}

// ── Alerts ──────────────────────────────────────────────────────────────────

const IdentityAlert *IdentityWatch::alert(std::size_t index) const noexcept
{
    return index < alert_count_ ? &alerts_[index] : nullptr;
}

const IdentityAlert *IdentityWatch::latest() const noexcept
{
    return latest_ < alert_count_ ? &alerts_[latest_] : nullptr;
}

void IdentityWatch::dismiss(std::size_t index) noexcept
{
    if (index >= alert_count_) return;
    for (std::size_t next = index + 1U; next < alert_count_; ++next) {
        alerts_[next - 1U] = alerts_[next];
    }
    alerts_[--alert_count_] = IdentityAlert{};
    latest_ = 0;
}

void IdentityWatch::withdraw(std::uint32_t node, IdentityFinding finding) noexcept
{
    for (std::size_t index = 0; index < alert_count_; ++index) {
        if (alerts_[index].node == node && alerts_[index].finding == finding) {
            dismiss(index);
            return;
        }
    }
}

bool IdentityWatch::raise(const Node *node, IdentityFinding finding, IdentityWeight weight,
                          const FrameRecord &record) noexcept
{
    const std::uint32_t number = finding == IdentityFinding::NodeFlood ? 0U
                                                                       : record.decoded.source;
    IdentityAlert entry{};
    entry.first_us = record.raw.rf.timestamp_us;
    entry.node = number;
    entry.finding = finding;
    entry.weight = weight;
    bool worth_saying = true;
    for (std::size_t index = 0; index < alert_count_; ++index) {
        if (alerts_[index].node != number || alerts_[index].finding != finding) continue;
        entry = alerts_[index];
        worth_saying = weight > entry.weight;
        if (worth_saying) entry.weight = weight;
        dismiss(index);
        break;
    }
    entry.last_us = record.raw.rf.timestamp_us;
    entry.packet_id = record.decoded.packet_id;
    if (entry.count != UINT16_MAX) ++entry.count;
    if (node != nullptr) std::memcpy(entry.label, node->label, sizeof(entry.label));

    // Alerts first, newest first within each weight.
    std::size_t position = 0;
    while (position < alert_count_ && alerts_[position].weight > entry.weight) ++position;
    if (alert_count_ == alerts_.size()) {
        if (position == alerts_.size()) return false;
        --alert_count_;
    }
    for (std::size_t index = alert_count_; index > position; --index) {
        alerts_[index] = alerts_[index - 1U];
    }
    alerts_[position] = entry;
    ++alert_count_;
    latest_ = position;
    return worth_saying;
}

// ── Evidence ────────────────────────────────────────────────────────────────

bool IdentityWatch::takeSignatureBudget(std::uint64_t now_us) noexcept
{
    while (budget_ < kSignatureBurst && now_us - budget_us_ >= kSignatureRefillUs) {
        ++budget_;
        budget_us_ += kSignatureRefillUs;
    }
    if (budget_ == kSignatureBurst) budget_us_ = now_us;
    if (budget_ == 0U) return false;
    --budget_;
    return true;
}

void IdentityWatch::remember(const FrameRecord &record, bool bad_signature) noexcept
{
    Recent &entry = recent_[recent_next_];
    recent_next_ = (recent_next_ + 1U) % recent_.size();
    entry.timestamp_us = record.raw.rf.timestamp_us;
    entry.source = record.decoded.source;
    entry.destination = record.decoded.destination;
    entry.packet_id = record.decoded.packet_id;
    entry.channel = static_cast<std::uint8_t>(record.decoded.channel);
    entry.length = record.decoded.payload_length;
    entry.bad_signature = bad_signature;
    std::memcpy(entry.payload, payloadOf(record), entry.length);
}

/// Has this packet id been heard before, and did it say the same thing?
///
/// Relays repeat a packet byte for byte, so a second copy that differs is
/// either damaged or a different message wearing the first one's id. The
/// cipher helps: both copies use the same keystream, so differing ciphertext
/// bits are exactly the differing plaintext bits.
IdentityWatch::Copy IdentityWatch::compareWithRecent(
    const FrameRecord &record, const ChannelKeyProvider *keys, bool readable,
    const std::uint8_t *plain, Recent *&match) noexcept
{
    const DecodedPacket &packet = record.decoded;
    const std::uint8_t *payload = payloadOf(record);
    match = nullptr;
    for (Recent &entry : recent_) {
        if (entry.source != packet.source || entry.packet_id != packet.packet_id ||
            entry.channel != static_cast<std::uint8_t>(packet.channel) ||
            record.raw.rf.timestamp_us - entry.timestamp_us > kRecentWindowUs) {
            continue;
        }
        match = &entry;
        break;
    }
    if (match == nullptr) return Copy::New;

    const unsigned header_bits = bitCount(match->destination ^ packet.destination);
    const bool same_length = match->length == packet.payload_length;
    if (header_bits == 0U && same_length &&
        std::memcmp(match->payload, payload, match->length) == 0) {
        return Copy::Same;
    }

    if (same_length) {
        unsigned bits = header_bits;
        bool only_trailer = header_bits == 0U;
        for (std::size_t index = 0; index < match->length; ++index) {
            const unsigned changed = bitCount(
                static_cast<std::uint32_t>(match->payload[index] ^ payload[index]));
            if (changed != 0U && index + 2U < match->length) only_trailer = false;
            bits += changed;
        }
        if (only_trailer || bits <= kDamageBits) return Copy::Damaged;
    }

    // Three ordinary things give one packet id two ciphertexts: a private
    // message is re-sealed with a fresh nonce each time it is retried, a
    // traceroute grows at every hop, and a signature is randomised each time
    // it is made. Telling them from tampering needs the plaintext, so a frame
    // nobody here can read is given the benefit of the doubt.
    if (!readable) return Copy::Same;
    std::uint8_t *const earlier_plain = scratch_.earlier_plain;
    MeshtasticKeyState ignored{};
    MeshtasticEnvelope now{};
    MeshtasticEnvelope before{};
    if (!openMeshtasticData(match->payload, match->length, match->source, match->packet_id,
                            keys, earlier_plain, sizeof(scratch_.earlier_plain), ignored) ||
        !parseMeshtasticEnvelope(earlier_plain, match->length, before) ||
        !parseMeshtasticEnvelope(plain, packet.payload_length, now)) {
        return Copy::Same;
    }
    if (now.portnum == kTraceroutePort || before.portnum == kTraceroutePort) return Copy::Same;

    std::uint8_t *const now_bytes = scratch_.now_bytes;
    std::uint8_t *const before_bytes = scratch_.before_bytes;
    const std::size_t now_length =
        meshtasticSignedBytes(now, packet.source, packet.packet_id, packet.destination,
                              now_bytes, sizeof(scratch_.now_bytes));
    const std::size_t before_length =
        meshtasticSignedBytes(before, match->source, match->packet_id, match->destination,
                              before_bytes, sizeof(scratch_.before_bytes));
    if (now_length != before_length) return Copy::Rewritten;
    // Counted again here, on what the messages say. When a sender retries a
    // signed packet every signature byte changes, which hides from the count
    // above that one of the two copies was merely damaged.
    unsigned bits = 0;
    for (std::size_t index = 0; index < now_length; ++index) {
        bits += bitCount(static_cast<std::uint32_t>(now_bytes[index] ^ before_bytes[index]));
    }
    if (bits == 0U) return Copy::Same;
    return bits <= kDamageBits ? Copy::Damaged : Copy::Rewritten;
}

/// Two radios taking turns under one number.
///
/// Every radio's oscillator is slightly off, by its own amount, and the
/// receiver measures that offset on each packet. The absolute value proves
/// nothing, since it moves with temperature. What one radio cannot do is hop
/// back and forth between two values.
bool IdentityWatch::trackCarrier(Node &node, const FrameRecord &record) noexcept
{
    const RfMetadata &rf = record.raw.rf;
    if (!heardDirectly(record.decoded) || !rf.hasField(RfFieldFrequencyError) ||
        rf.center_frequency_hz == 0U) {
        return false;
    }
    const std::int32_t offset = static_cast<std::int32_t>(
        static_cast<std::int64_t>(rf.frequency_error_hz) * 1000000000LL /
        static_cast<std::int64_t>(rf.center_frequency_hz));
    CarrierTrack &track = node.carrier;
    if (track.samples_a == 0U) {
        track.mean_a_ppb = offset;
        track.samples_a = 1U;
        track.window_us = rf.timestamp_us;
        return false;
    }
    if (rf.timestamp_us - track.window_us > kCarrierWindowUs) {
        track.window_us = rf.timestamp_us;
        track.samples_b = 0U;
        track.switches = 0U;
        track.last_was_b = false;
    }
    auto distance = [](std::int32_t a, std::int32_t b) noexcept {
        return a > b ? a - b : b - a;
    };
    const std::int32_t threshold =
        track.spread_ppb * 8 > kCarrierSplitPpb ? track.spread_ppb * 8 : kCarrierSplitPpb;
    const std::int32_t from_a = distance(offset, track.mean_a_ppb);
    bool is_b = false;
    if (from_a <= threshold) {
        if (track.samples_a < 16U) ++track.samples_a;
        track.mean_a_ppb += (offset - track.mean_a_ppb) / track.samples_a;
        track.spread_ppb += (from_a - track.spread_ppb) / track.samples_a;
    } else if (track.samples_b == 0U || distance(offset, track.mean_b_ppb) > threshold) {
        // Neither value: start a new second value rather than average them.
        track.mean_b_ppb = offset;
        track.samples_b = 1U;
        track.switches = 0U;
        is_b = true;
    } else {
        if (track.samples_b < 16U) ++track.samples_b;
        track.mean_b_ppb += (offset - track.mean_b_ppb) / track.samples_b;
        is_b = true;
    }
    if (is_b != track.last_was_b && track.switches < UINT8_MAX) ++track.switches;
    track.last_was_b = is_b;

    if (track.switches <= 1U && track.samples_b >= kCarrierAdoptSamples) {
        const std::int32_t moved_to = track.mean_b_ppb;
        track = CarrierTrack{};
        track.mean_a_ppb = moved_to;
        track.samples_a = kCarrierAdoptSamples;
        track.window_us = rf.timestamp_us;
        return false;
    }
    return track.samples_a >= kCarrierMinSamples && track.samples_b >= kCarrierMinSamples &&
           track.switches >= kCarrierMinSwitches;
}

bool IdentityWatch::observe(const FrameRecord &record, const ChannelKeyProvider *keys,
                            std::uint32_t local_node) noexcept
{
    const DecodedPacket &packet = record.decoded;
    const RfMetadata &rf = record.raw.rf;
    if (packet.protocol != ProtocolId::Meshtastic || packet.state == DecodeState::Malformed ||
        !packet.hasField(FieldSource) || !packet.hasField(FieldPacketId) ||
        packet.source == 0U || packet.source == 0xffffffffU || record.raw.wasTruncated() ||
        static_cast<std::size_t>(packet.payload_offset) + packet.payload_length >
            record.raw.captured_length) {
        return false;
    }
    const std::uint64_t now = rf.timestamp_us;
    if (!started_) {
        started_ = true;
        started_us_ = now;
        budget_us_ = now;
        budget_ = kSignatureBurst;
    }
    if (rf.direction == FrameDirection::Transmit) {
        own_packets_[own_next_] = packet.packet_id;
        own_next_ = (own_next_ + 1U) % own_packets_.size();
        return false;
    }
    const bool from_net = rf.origin == FrameOrigin::Net;
    if (rf.origin != FrameOrigin::Radio && !from_net) return false;
    if (!from_net && rf.crc != CrcStatus::Valid) return false;

    std::uint8_t *const plain = scratch_.plain;
    MeshtasticPayload &payload = scratch_.payload;
    payload = MeshtasticPayload{};
    MeshtasticKeyState key_state{};
    MeshtasticEnvelope envelope{};
    const bool readable =
        openMeshtasticData(payloadOf(record), packet.payload_length, packet.source,
                           packet.packet_id, keys, plain, sizeof(scratch_.plain), key_state) &&
        parseMeshtasticEnvelope(plain, packet.payload_length, envelope) &&
        parseMeshtasticData(plain, packet.payload_length, payload);

    if (from_net) {
        // Relayed by a linked analyzer. Good enough to seal a message to
        // somebody this radio has never heard, and evidence of nothing else.
        if (readable && payload.has_public_key && packet.source != local_node &&
            keyFor(packet.source) == nullptr) {
            Node *node = findOrAdd(packet.source, now);
            if (node != nullptr) pin(*node, payload.public_key, true);
        }
        return false;
    }
    ++stats_.frames;

    if (packet.source == local_node) {
        for (const std::uint32_t sent : own_packets_) {
            if (sent == packet.packet_id) return false;
        }
        if (now - started_us_ < kOwnNumberGraceUs) return false;
        return raise(nullptr, IdentityFinding::OwnNumberInUse, IdentityWeight::Alert, record);
    }

    bool news = false;
    const bool first_hearing = find(packet.source) == nullptr;
    Node *node = findOrAdd(packet.source, now);
    if (first_hearing && noteNewNumber(now)) {
        news |= raise(nullptr, IdentityFinding::NodeFlood, IdentityWeight::Check, record);
    }
    if (node == nullptr) return news;
    node->last_seen_us = now;

    Recent *earlier = nullptr;
    const Copy copy = compareWithRecent(record, keys, readable, plain, earlier);
    if (copy == Copy::Damaged) ++stats_.copies_damaged;
    const bool recheck = copy == Copy::Damaged && earlier->bad_signature;
    if ((copy == Copy::Same || copy == Copy::Damaged) && !recheck) return news;
    if (trackCarrier(*node, record)) {
        news |= raise(node, IdentityFinding::TwoTransmitters, IdentityWeight::Check, record);
    }
    if (copy == Copy::Rewritten) {
        news |= raise(node, IdentityFinding::MessageRewritten, IdentityWeight::Alert, record);
    }

    // Is there a signature, and is it this node's?
    bool signature_good = false;
    bool signature_bad = false;
    if (readable && envelope.portnum != kTraceroutePort &&
        envelope.signature_length == kMeshtasticSignatureSize) {
        std::uint8_t signing_key[32];
        bool have_key = node->has_key;
        if (have_key) {
            std::memcpy(signing_key, node->signing_key, sizeof(signing_key));
        } else if (payload.has_public_key &&
                   meshtasticNodeNumForKey(payload.public_key) == packet.source) {
            // First contact: the announcement carries the key that signed it.
            crypto::ed25519KeyFromX25519(signing_key, payload.public_key);
            have_key = true;
        }
        if (have_key && takeSignatureBudget(now)) {
            switch (checkMeshtasticSignature(envelope, packet.source, packet.packet_id,
                                             packet.destination, signing_key)) {
            case crypto::Ed25519Check::Valid:
                ++stats_.signatures_good;
                signature_good = true;
                break;
            case crypto::Ed25519Check::DamagedTrailer:
                ++stats_.signatures_damaged;
                signature_good = true;
                break;
            case crypto::Ed25519Check::Invalid:
                ++stats_.signatures_bad;
                signature_bad = true;
                break;
            }
        } else if (have_key) {
            ++stats_.signatures_unchecked;
        }
    }
    if (recheck) {
        // An earlier copy of this packet failed. If a cleaner copy passes, the
        // failure was the radio's, and the accusation is taken back.
        if (signature_good) {
            earlier->bad_signature = false;
            if (node->bad_signature_packet == packet.packet_id) {
                node->bad_signature_us = 0U;
                for (std::size_t index = 0; index < alert_count_; ++index) {
                    if (alerts_[index].node == node->number && alerts_[index].count == 1U &&
                        alerts_[index].finding == IdentityFinding::ForgedSignature) {
                        dismiss(index);
                        break;
                    }
                }
            }
            node->has_signed = node->key_confirmed = true;
        }
        return news;
    }
    remember(record, signature_bad);

    if (signature_bad) {
        const bool second = node->key_confirmed && node->bad_signature_us != 0U &&
                            node->bad_signature_packet != packet.packet_id &&
                            now - node->bad_signature_us <= kBadSignatureWindowUs;
        node->bad_signature_us = now;
        node->bad_signature_packet = packet.packet_id;
        news |= raise(node, IdentityFinding::ForgedSignature,
                      second ? IdentityWeight::Alert : IdentityWeight::Check, record);
        // Nothing else in this packet deserves belief.
        return news;
    }

    if (!readable || !payload.has_user) {
        if (signature_good) node->has_signed = node->key_confirmed = true;
        return news;
    }

    // An announcement: who it says it is, and which key it says is its own.
    const bool was_signing = node->has_signed;
    if (payload.has_public_key) {
        if (!node->has_key || (node->key_from_net && !sameKey(node->key, payload.public_key))) {
            const bool derived = meshtasticNodeNumForKey(payload.public_key) == packet.source;
            for (const Node &other : nodes_) {
                // Moving to firmware 2.8 gives a node a new number and leaves
                // its key alone, so one of the two being derived is normal.
                if (other.number == 0U || other.number == packet.source || !other.has_key ||
                    !sameKey(other.key, payload.public_key) || derived ||
                    meshtasticNodeNumForKey(other.key) == other.number) {
                    continue;
                }
                news |= raise(node, IdentityFinding::KeyShared, IdentityWeight::Check, record);
                break;
            }
            pin(*node, payload.public_key, false);
        } else if (sameKeyDamaged(node->key, payload.public_key)) {
            // One of the two was damaged on the way here. Keep the one the
            // node number vouches for, or failing that the one heard twice.
            const bool vouched = meshtasticNodeNumForKey(payload.public_key) == node->number;
            const bool repeated = node->has_candidate &&
                                  sameKey(node->candidate, payload.public_key);
            if (!node->key_confirmed && (vouched || repeated)) {
                pin(*node, payload.public_key, false);
                node->key_confirmed = true;
                withdraw(node->number, IdentityFinding::ForgedSignature);
            } else if (!node->key_confirmed) {
                std::memcpy(node->candidate, payload.public_key, sizeof(node->candidate));
                node->has_candidate = true;
            }
            return news;
        } else if (!sameKey(node->key, payload.public_key)) {
            std::memcpy(node->candidate, payload.public_key, sizeof(node->candidate));
            node->has_candidate = true;
            const bool derived = meshtasticNodeNumForKey(node->key) == node->number;
            news |= derived || signature_good
                        ? raise(node, IdentityFinding::KeyMismatch, IdentityWeight::Alert, record)
                        : raise(node, IdentityFinding::KeyChanged, IdentityWeight::Check, record);
            return news;
        } else {
            node->key_from_net = false;
            node->key_confirmed = true;
        }
    } else if (node->has_key && !payload.is_licensed) {
        news |= raise(node, IdentityFinding::KeyRemoved, IdentityWeight::Check, record);
    }
    if (payload.is_licensed && node->has_key) {
        news |= raise(node, IdentityFinding::LicenceClaimed, IdentityWeight::Check, record);
    }
    if (signature_good) node->has_signed = node->key_confirmed = true;
    if (was_signing && envelope.signature == nullptr && packet.destination == 0xffffffffU) {
        news |= raise(node, IdentityFinding::UnsignedIdentity, IdentityWeight::Check, record);
    }
    // A node that signs keeps the name it signed for.
    if (payload.short_name[0] != '\0' && (signature_good || !was_signing)) {
        std::snprintf(node->label, sizeof(node->label), "%.7s", payload.short_name);
    }
    return news;
}

// ── Saved pins ──────────────────────────────────────────────────────────────
// "LSID" | version | count | 0 | 0 | 32 x (number, key, flags) | CRC-32

bool IdentityWatch::encodePins(std::uint8_t *out, std::size_t size) const noexcept
{
    if (out == nullptr || size != kIdentityPinRecordSize) return false;
    std::memset(out, 0, size);
    std::memcpy(out, "LSID", 4U);
    out[4] = 1U;
    std::array<bool, kIdentityWatchNodes> taken{};
    std::size_t count = 0;
    for (; count < kIdentityWatchPins; ++count) {
        std::size_t best = nodes_.size();
        for (std::size_t index = 0; index < nodes_.size(); ++index) {
            const Node &node = nodes_[index];
            if (taken[index] || node.number == 0U || !node.has_key || node.key_from_net ||
                !node.key_confirmed) {
                continue;
            }
            if (best == nodes_.size() || node.has_signed > nodes_[best].has_signed ||
                (node.has_signed == nodes_[best].has_signed &&
                 node.last_seen_us > nodes_[best].last_seen_us)) {
                best = index;
            }
        }
        if (best == nodes_.size()) break;
        taken[best] = true;
        std::uint8_t *entry = out + 8U + count * 37U;
        putLe32(entry, nodes_[best].number);
        std::memcpy(entry + 4U, nodes_[best].key, 32U);
        entry[36] = nodes_[best].has_signed ? 1U : 0U;
    }
    out[5] = static_cast<std::uint8_t>(count);
    putLe32(out + size - 4U, crc32(out, size - 4U));
    return true;
}

bool IdentityWatch::decodePins(const std::uint8_t *in, std::size_t size) noexcept
{
    if (in == nullptr || size != kIdentityPinRecordSize || std::memcmp(in, "LSID", 4U) != 0 ||
        in[4] != 1U || in[5] > kIdentityWatchPins ||
        getLe32(in + size - 4U) != crc32(in, size - 4U)) {
        return false;
    }
    for (std::size_t index = 0; index < in[5]; ++index) {
        const std::uint8_t *entry = in + 8U + index * 37U;
        const std::uint32_t number = getLe32(entry);
        if (number == 0U || number == 0xffffffffU) continue;
        Node *node = findOrAdd(number, 0U);
        if (node == nullptr) continue;
        pin(*node, entry + 4U, false);
        node->has_signed = (entry[36] & 1U) != 0U;
        node->key_confirmed = true;
    }
    return true;
}

void IdentityWatch::clear() noexcept
{
    const std::uint32_t revision = pin_revision_;
    // Member by member: a temporary of this size would not fit on the deck's
    // loop stack.
    for (Node &node : nodes_) node = Node{};
    for (Recent &entry : recent_) entry = Recent{};
    for (IdentityAlert &entry : alerts_) entry = IdentityAlert{};
    own_packets_.fill(0U);
    new_numbers_us_.fill(0U);
    stats_ = IdentityWatchStats{};
    recent_next_ = alert_count_ = latest_ = own_next_ = new_number_next_ = 0U;
    started_us_ = budget_us_ = 0U;
    budget_ = 0U;
    started_ = false;
    pin_revision_ = revision + 1U;
}

// ── Words ───────────────────────────────────────────────────────────────────

bool identityFindingInterrupts(const IdentityAlert &alert) noexcept
{
    if (alert.weight == IdentityWeight::Alert) return true;
    return alert.finding != IdentityFinding::ForgedSignature &&
           alert.finding != IdentityFinding::TwoTransmitters;
}

const char *identityFindingTitle(IdentityFinding finding) noexcept
{
    switch (finding) {
    case IdentityFinding::ForgedSignature: return "BAD SIGNATURE";
    case IdentityFinding::OwnNumberInUse: return "USING YOUR NUMBER";
    case IdentityFinding::MessageRewritten: return "MESSAGE CHANGED";
    case IdentityFinding::KeyMismatch: return "WRONG KEY";
    case IdentityFinding::KeyChanged: return "NEW KEY";
    case IdentityFinding::KeyRemoved: return "KEY WITHDRAWN";
    case IdentityFinding::LicenceClaimed: return "CLAIMS HAM MODE";
    case IdentityFinding::UnsignedIdentity: return "STOPPED SIGNING";
    case IdentityFinding::KeyShared: return "SHARED KEY";
    case IdentityFinding::TwoTransmitters: return "TWO RADIOS";
    case IdentityFinding::NodeFlood: return "NODE FLOOD";
    case IdentityFinding::Count: break;
    }
    return "UNKNOWN";
}

const char *identityFindingExplanation(IdentityFinding finding) noexcept
{
    switch (finding) {
    case IdentityFinding::ForgedSignature:
        return "Signed, but not with this node's key, and not explained by radio damage. "
               "One can be a bad reception. Two are not.";
    case IdentityFinding::OwnNumberInUse:
        return "A radio sent a packet under your node number, and it was not this deck.";
    case IdentityFinding::MessageRewritten:
        return "One packet id arrived with two different messages. Relays repeat packets "
               "exactly, so one of them was written by somebody else.";
    case IdentityFinding::KeyMismatch:
        return "This node's number comes from its key. It is now announcing a key that "
               "number does not come from.";
    case IdentityFinding::KeyChanged:
        return "Not the key first heard from this node. A factory reset does this. So does "
               "an impostor.";
    case IdentityFinding::KeyRemoved:
        return "This node had a key and announced itself without one. Old firmware could be "
               "tricked into dropping keys this way (CVE-2025-55293).";
    case IdentityFinding::LicenceClaimed:
        return "Ham mode turns off private messages, so a forged claim makes them readable "
               "(CVE-2025-55292). The owner may also have switched it on.";
    case IdentityFinding::UnsignedIdentity:
        return "This node has signed before and announced itself unsigned. Firmware 2.8.2 "
               "stopped signing by default, which also looks like this.";
    case IdentityFinding::KeyShared:
        return "Two nodes announce one key, so each can read the other's private messages. "
               "Some boards shipped with copied keys (CVE-2025-52464).";
    case IdentityFinding::TwoTransmitters:
        return "Packets under this number alternate between two carrier offsets, as two "
               "radios taking turns would.";
    case IdentityFinding::NodeFlood:
        return "Many new node numbers in ten minutes. Radios remember a limited number of "
               "nodes, and invented ones push out the real ones.";
    case IdentityFinding::Count: break;
    }
    return "";
}

const char *identityFindingAdvice(IdentityFinding finding) noexcept
{
    switch (finding) {
    case IdentityFinding::ForgedSignature:
    case IdentityFinding::MessageRewritten:
        return "Do not act on messages from this node until you have checked with its owner.";
    case IdentityFinding::OwnNumberInUse:
        return "Tell your contacts another way. Anything from you may not be.";
    case IdentityFinding::KeyMismatch:
    case IdentityFinding::KeyChanged:
        return "Your messages still go to the first key. Ask the owner in person or by phone, "
               "then press A to accept the new one.";
    case IdentityFinding::KeyRemoved:
    case IdentityFinding::LicenceClaimed:
        return "The key is kept. Ask the owner before trusting it.";
    case IdentityFinding::UnsignedIdentity:
        return "Ask the owner whether they updated.";
    case IdentityFinding::KeyShared:
        return "Both owners should update their firmware and generate new keys.";
    case IdentityFinding::TwoTransmitters:
        return "Ask the owner whether they run two radios under one number.";
    case IdentityFinding::NodeFlood:
        return "Nodes that have signed are never pushed out of this list.";
    case IdentityFinding::Count: break;
    }
    return "";
}

} // namespace lilyshark
