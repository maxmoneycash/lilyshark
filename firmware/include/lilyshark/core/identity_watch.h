#pragma once

// Watches a Meshtastic mesh for nodes that are not who they say they are.
//
// Listens only. It never transmits, and it needs no key beyond the ones the
// operator already holds.
//
// What it can say, and what it cannot, is set out in docs/security/identity-watch.md.
// The short version: a Meshtastic node number is a claim. The channel key
// proves a sender is in the channel and nothing about which member it is, so
// anyone who can read a channel can speak in it as anyone else. This class
// collects the evidence that somebody has.

#include "lilyshark/core/channel_key_provider.h"
#include "lilyshark/core/frame_store.h"
#include "lilyshark/protocols/meshtastic_payload.h"
#include "lilyshark/protocols/meshtastic_signature.h"

#include <array>
#include <cstddef>
#include <cstdint>

namespace lilyshark {

inline constexpr std::size_t kIdentityWatchNodes = 64U;
inline constexpr std::size_t kIdentityWatchRecent = 40U;
inline constexpr std::size_t kIdentityWatchAlerts = 12U;
inline constexpr std::size_t kIdentityWatchPins = 32U;
inline constexpr std::size_t kIdentityPinRecordSize = 8U + kIdentityWatchPins * 37U + 4U;

enum class IdentityFinding : std::uint8_t {
    /// Signed, but not by the key this node has been using, and not explained
    /// by radio damage to the signature.
    ForgedSignature = 0,
    /// A packet carrying this deck's own node number that this deck did not
    /// send.
    OwnNumberInUse,
    /// One packet id, two different messages.
    MessageRewritten,
    /// The node's number is derived from its key, and it now claims a key the
    /// number does not come from -- or signs one key while announcing another.
    KeyMismatch,
    /// A different public key from the one first heard.
    KeyChanged,
    /// An announcement with no key from a node that had one.
    KeyRemoved,
    /// A node with a key now claims to be a licensed station, which would
    /// switch its private messages off.
    LicenceClaimed,
    /// A node whose signatures have verified announced itself without one.
    UnsignedIdentity,
    /// Two node numbers announcing one key, neither derived from it.
    KeyShared,
    /// Direct transmissions under one number alternate between two carrier
    /// offsets.
    TwoTransmitters,
    /// Far more new node numbers than a mesh gains by itself.
    NodeFlood,
    Count,
};

/// How much a finding is worth.
enum class IdentityWeight : std::uint8_t {
    /// Has an innocent explanation worth ruling out first.
    Check = 0,
    /// No ordinary explanation is known.
    Alert,
};

struct IdentityAlert {
    std::uint64_t first_us = 0;
    std::uint64_t last_us = 0;
    /// Zero for NodeFlood, which is about the mesh rather than a node.
    std::uint32_t node = 0;
    std::uint32_t packet_id = 0;
    std::uint16_t count = 0;
    IdentityFinding finding = IdentityFinding::Count;
    IdentityWeight weight = IdentityWeight::Check;
    char label[8]{};
};

enum class IdentityTrust : std::uint8_t {
    /// Heard, but it has not announced a key.
    NoKey = 0,
    /// Holds to the first key heard from it. Trust on first use.
    KeyPinned,
    /// Has also signed something with that key.
    Signed,
};

struct IdentityNodeView {
    std::uint32_t node = 0;
    std::uint64_t last_seen_us = 0;
    IdentityTrust trust = IdentityTrust::NoKey;
    bool has_candidate_key = false;
    char label[8]{};
};

struct IdentityWatchStats {
    std::uint32_t frames = 0;
    std::uint32_t signatures_good = 0;
    /// Verified after undoing one or two flipped bits in the trailer.
    std::uint32_t signatures_damaged = 0;
    std::uint32_t signatures_bad = 0;
    /// Skipped because too many arrived at once. Never counted as good.
    std::uint32_t signatures_unchecked = 0;
    std::uint32_t copies_damaged = 0;
};

class IdentityWatch
{
  public:
    /// Feed every frame, including this deck's own transmissions, in the order
    /// they happened. Returns true when an alert was added or became more
    /// serious, which is when the operator should be told.
    bool observe(const FrameRecord &record, const ChannelKeyProvider *keys,
                 std::uint32_t local_node) noexcept;

    /// Newest first. Alert-weight findings sort ahead of Check.
    [[nodiscard]] std::size_t alertCount() const noexcept { return alert_count_; }
    [[nodiscard]] const IdentityAlert *alert(std::size_t index) const noexcept;
    /// The alert that made observe() return true.
    [[nodiscard]] const IdentityAlert *latest() const noexcept;
    void dismiss(std::size_t index) noexcept;

    [[nodiscard]] std::size_t nodeCount(IdentityTrust trust) const noexcept;
    [[nodiscard]] bool findNode(std::uint32_t node, IdentityNodeView &out) const noexcept;
    [[nodiscard]] const IdentityWatchStats &stats() const noexcept { return stats_; }

    /// The key to seal a private message to `node` with, or nullptr. This is
    /// the first key heard and stays so until acceptNewKey().
    [[nodiscard]] const std::uint8_t *keyFor(std::uint32_t node) const noexcept;
    /// The operator has confirmed, some way other than over the mesh, that the
    /// node's new key is genuine.
    bool acceptNewKey(std::uint32_t node) noexcept;

    /// Changes whenever the set worth saving changes.
    [[nodiscard]] std::uint32_t pinRevision() const noexcept { return pin_revision_; }
    bool encodePins(std::uint8_t *out, std::size_t size) const noexcept;
    bool decodePins(const std::uint8_t *in, std::size_t size) noexcept;

    void clear() noexcept;

  private:
    struct CarrierTrack {
        std::int32_t mean_a_ppb = 0;
        std::int32_t mean_b_ppb = 0;
        std::int32_t spread_ppb = 0;
        std::uint64_t window_us = 0;
        std::uint8_t samples_a = 0;
        std::uint8_t samples_b = 0;
        std::uint8_t switches = 0;
        bool last_was_b = false;
    };
    struct Node {
        std::uint32_t number = 0;
        std::uint64_t last_seen_us = 0;
        std::uint64_t bad_signature_us = 0;
        std::uint32_t bad_signature_packet = 0;
        std::uint8_t key[32]{};
        std::uint8_t signing_key[32]{};
        std::uint8_t candidate[32]{};
        CarrierTrack carrier{};
        bool has_key = false;
        bool has_candidate = false;
        bool has_signed = false;
        /// Heard twice, or vouched for by a signature, by the node number, or by
        /// the operator. Until then the key itself may be radio damage.
        bool key_confirmed = false;
        /// The key arrived over the internet bridge rather than this radio.
        bool key_from_net = false;
        char label[8]{};
    };
    struct Recent {
        std::uint64_t timestamp_us = 0;
        std::uint32_t source = 0;
        std::uint32_t destination = 0;
        std::uint32_t packet_id = 0;
        std::uint16_t length = 0;
        std::uint8_t channel = 0;
        bool bad_signature = false;
        std::uint8_t payload[kMaxFrameBytes]{};
    };
    enum class Copy : std::uint8_t { New, Same, Damaged, Rewritten };

    Node *find(std::uint32_t number) noexcept;
    const Node *find(std::uint32_t number) const noexcept;
    Node *findOrAdd(std::uint32_t number, std::uint64_t now_us) noexcept;
    Copy compareWithRecent(const FrameRecord &record, const ChannelKeyProvider *keys,
                           bool readable, const std::uint8_t *plain,
                           Recent *&match) noexcept;
    void remember(const FrameRecord &record, bool bad_signature) noexcept;
    bool trackCarrier(Node &node, const FrameRecord &record) noexcept;
    bool noteNewNumber(std::uint64_t now_us) noexcept;
    bool takeSignatureBudget(std::uint64_t now_us) noexcept;
    void pin(Node &node, const std::uint8_t key[32], bool from_net) noexcept;
    bool raise(const Node *node, IdentityFinding finding, IdentityWeight weight,
               const FrameRecord &record) noexcept;
    void withdraw(std::uint32_t node, IdentityFinding finding) noexcept;

    /// Working space for observe(), here rather than on the stack because the
    /// signature arithmetic underneath needs most of what the deck's loop task
    /// has. Holds decrypted text only until the next frame.
    struct Scratch {
        std::uint8_t plain[kMaxFrameBytes]{};
        std::uint8_t earlier_plain[kMaxFrameBytes]{};
        std::uint8_t now_bytes[kMeshtasticSignedHeaderSize + kMaxFrameBytes]{};
        std::uint8_t before_bytes[kMeshtasticSignedHeaderSize + kMaxFrameBytes]{};
        MeshtasticPayload payload{};
    };

    std::array<Node, kIdentityWatchNodes> nodes_{};
    Scratch scratch_{};
    std::array<Recent, kIdentityWatchRecent> recent_{};
    std::array<IdentityAlert, kIdentityWatchAlerts> alerts_{};
    std::array<std::uint32_t, 32> own_packets_{};
    std::array<std::uint64_t, 24> new_numbers_us_{};
    IdentityWatchStats stats_{};
    std::size_t recent_next_ = 0;
    std::size_t alert_count_ = 0;
    std::size_t latest_ = 0;
    std::size_t own_next_ = 0;
    std::size_t new_number_next_ = 0;
    std::uint64_t started_us_ = 0;
    std::uint64_t budget_us_ = 0;
    std::uint32_t pin_revision_ = 0;
    std::uint8_t budget_ = 0;
    bool started_ = false;
};

/// Two or three words for a list row.
/// Whether a finding should interrupt the operator with a banner and a chime.
/// A single bad signature should not: radio damage heavier than two bits
/// cannot be told from forgery, and a busy mesh produces one every day or two.
/// It interrupts once it repeats and becomes an alert. Nor should TWO RADIOS
/// while it is a check, because its thresholds come from a model. Both are
/// still listed on WATCH and written to Events.
[[nodiscard]] bool identityFindingInterrupts(const IdentityAlert &alert) noexcept;
[[nodiscard]] const char *identityFindingTitle(IdentityFinding finding) noexcept;
/// What was heard, and the innocent explanation when there is one.
[[nodiscard]] const char *identityFindingExplanation(IdentityFinding finding) noexcept;
/// What the operator should do about it.
[[nodiscard]] const char *identityFindingAdvice(IdentityFinding finding) noexcept;

} // namespace lilyshark
