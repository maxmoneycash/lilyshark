#pragma once

// Talking on a MeshCore network: people, direct messages, channels, receipts.
//
// This is the part of a MeshCore companion that sits above single frames. It
// remembers who has announced themselves, opens what is addressed to this deck,
// confirms it, retries what was not confirmed, and hands back frames for the
// radio with the moment each is due.
//
// The rules come from MeshCore's own sources (Mesh.cpp, BaseChatMesh.cpp and
// Utils.cpp at 0ec90837) and are exercised in firmware/test/meshcore_chat. The
// deck is a leaf: like a stock companion, it never repeats other people's
// traffic.
//
// No radio, no clock, no storage and no allocation in here. Time and randomness
// come in as arguments, which is what lets two of these talk to each other in a
// test.

#include "lilyshark/core/channel_key_provider.h"
#include "lilyshark/protocols/meshcore_encode.h"

#include <cstddef>
#include <cstdint>

namespace lilyshark {

/// MeshCore's MAX_TEXT_LEN. On a channel it includes the sender's name.
inline constexpr std::size_t kMeshCoreMaxTextBytes = 160;
inline constexpr std::size_t kMeshCoreNameCapacity = 32;
inline constexpr std::size_t kMeshCoreContactCapacity = 96;
/// Contacts kept across a restart: people talked to first, then most recent.
inline constexpr std::size_t kMeshCoreSavedContacts = 24;
inline constexpr std::size_t kMeshCoreContactRecordSize = 8 + kMeshCoreSavedContacts * 72 + 4;
inline constexpr std::uint8_t kMeshCorePathUnknown = 0xff;

/// The key of MeshCore's Public channel. It is published, so Public is exactly
/// that: everybody can read it.
extern const std::uint8_t kMeshCorePublicChannelKey[16];

/// The key of a hashtag channel, which is a digest of its name. Anybody who
/// knows the name can read the channel. `name` includes the '#'.
void meshCoreHashtagKey(const char *name, std::uint8_t key[16]) noexcept;

/// The secret two nodes share, from one's private key and the other's public.
void meshCoreSharedSecret(std::uint8_t secret[32], const std::uint8_t their_public_key[32],
                          const std::uint8_t our_private_key[64]) noexcept;

/// AES-128-ECB with zero padding, then a two-byte HMAC in front of it. Returns
/// the bytes written, or 0 when they do not fit.
std::size_t meshCoreSeal(const std::uint8_t secret[32], const std::uint8_t *plain,
                         std::size_t length, std::uint8_t *out, std::size_t capacity) noexcept;

/// Undo meshCoreSeal. Returns the padded plaintext length, or 0 when the HMAC
/// does not match.
std::size_t meshCoreOpen(const std::uint8_t secret[32], const std::uint8_t *sealed,
                         std::size_t length, std::uint8_t *out, std::size_t capacity) noexcept;

struct MeshCoreIdentity {
    const std::uint8_t *public_key = nullptr;
    const std::uint8_t *private_key = nullptr;
};

struct MeshCoreContact {
    std::uint8_t public_key[32]{};
    std::uint8_t secret[32]{};
    char name[kMeshCoreNameCapacity]{};
    std::int32_t latitude_micros = 0;
    std::int32_t longitude_micros = 0;
    std::uint32_t last_advert_timestamp = 0;
    std::uint32_t last_heard_ms = 0;
    /// Digest of the last message shown, so a retry is confirmed and not
    /// printed twice.
    std::uint32_t last_message = 0;
    std::uint8_t out_path[64]{};
    std::uint8_t out_path_length = kMeshCorePathUnknown;
    bool used = false;
    bool has_secret = false;
    bool has_location = false;
    /// Somebody this deck has exchanged messages with. Strangers' adverts never
    /// push them out of the list.
    bool talked_to = false;
    /// Heard since the deck started, so `last_heard_ms` means something.
    bool heard_this_run = false;
    /// Repeaters its last announcement came through. Above zero, a direct
    /// announcement from here does not reach it.
    std::uint8_t hops = 0;
    bool has_signal = false;
    std::int16_t snr_db_x10 = 0;
    std::int16_t rssi_dbm_x10 = 0;

    /// A short number for screens and threads: the first four key bytes.
    std::uint32_t id() const noexcept
    {
        return (static_cast<std::uint32_t>(public_key[0]) << 24U) |
               (static_cast<std::uint32_t>(public_key[1]) << 16U) |
               (static_cast<std::uint32_t>(public_key[2]) << 8U) |
               static_cast<std::uint32_t>(public_key[3]);
    }
};

enum class MeshCoreEventKind : std::uint8_t {
    None,
    ContactNew,
    ContactUpdated,
    ChannelText,
    DirectText,
    /// The other end confirmed `message_id`.
    Delivered,
    /// Every attempt at `message_id` went unanswered. It may still have arrived.
    Unconfirmed,
};

struct MeshCoreEvent {
    MeshCoreEventKind kind = MeshCoreEventKind::None;
    const MeshCoreContact *contact = nullptr;
    /// For ChannelText: which stored key opened it, or -1 for Public.
    int channel_slot = -1;
    std::uint32_t message_id = 0;
    std::uint32_t timestamp = 0;
    std::uint8_t hops = 0;
    /// On a channel this is whatever the sender typed. Nothing proves it.
    char sender[kMeshCoreNameCapacity]{};
    char text[kMeshCoreMaxTextBytes + 1]{};
};

class MeshCoreChat
{
  public:
    using RandomByte = std::uint8_t (*)() noexcept;
    using AirtimeMs = std::uint32_t (*)(std::size_t frame_length) noexcept;

    /// `airtime` paces retries. Either may be null, which only tests should do.
    void configure(RandomByte random, AirtimeMs airtime) noexcept
    {
        random_ = random;
        airtime_ = airtime;
    }

    /// Take one frame off the air. At most one thing happens per frame. Any
    /// reply it calls for is queued for nextFrame().
    MeshCoreEvent receive(const std::uint8_t *frame, std::size_t length,
                          const MeshCoreIdentity &self, const ChannelKeyProvider *keys,
                          std::uint32_t now_ms) noexcept;

    /// Queue a direct message. Returns its id, which Delivered will carry, or 0.
    /// `timestamp` must be new for every message.
    std::uint32_t sendDirect(std::uint32_t contact_id, const char *text,
                             std::uint32_t timestamp, const MeshCoreIdentity &self,
                             std::uint32_t now_ms) noexcept;

    /// Queue a message to a channel. `key` is its 16 bytes.
    bool sendChannel(const std::uint8_t key[16], const char *sender, const char *text,
                     std::uint32_t timestamp, std::uint32_t now_ms) noexcept;

    /// The next frame that is due, or 0.
    std::size_t nextFrame(std::uint32_t now_ms, std::uint8_t *out,
                          std::size_t capacity) noexcept;

    /// Retry what is overdue. Reports Unconfirmed once a message runs out of
    /// attempts.
    MeshCoreEvent service(const MeshCoreIdentity &self, std::uint32_t now_ms) noexcept;

    /// Drop frames and receipts in flight, as when the radio leaves MeshCore.
    /// People stay.
    void abandonTraffic() noexcept;
    void clear() noexcept;

    const MeshCoreContact *contact(std::uint32_t id) const noexcept;
    /// How well the frame that carried a contact's last event was heard.
    void noteSignal(std::uint32_t id, std::int16_t snr_db_x10,
                    std::int16_t rssi_dbm_x10) noexcept;
    const MeshCoreContact *contactAt(std::size_t index) const noexcept;

    /// Changes whenever something worth saving does.
    std::uint32_t contactRevision() const noexcept { return revision_; }
    bool encodeContacts(std::uint8_t *out, std::size_t size) const noexcept;
    bool decodeContacts(const std::uint8_t *in, std::size_t size) noexcept;

  private:
    struct Envelope {
        std::uint8_t type = 0;
        bool flood = false;
        const std::uint8_t *path = nullptr;
        std::uint8_t path_length = 0;
        const std::uint8_t *payload = nullptr;
        std::size_t payload_length = 0;
    };
    struct Outgoing {
        std::uint32_t due_ms = 0;
        std::uint16_t length = 0;
        std::uint8_t bytes[kMeshCoreMaxFrameBytes]{};
    };
    struct Pending {
        bool used = false;
        std::uint8_t attempts = 0;
        std::uint8_t contact_key[32]{};
        std::uint32_t id = 0;
        std::uint32_t deadline_ms = 0;
        std::uint32_t receipts[3]{};
        char text[kMeshCoreMaxTextBytes + 1]{};
    };

    static bool parse(const std::uint8_t *frame, std::size_t length, Envelope &out) noexcept;
    bool alreadySeen(std::uint8_t type, const std::uint8_t *payload,
                     std::size_t length) noexcept;
    MeshCoreEvent receiveAdvert(const Envelope &envelope, const MeshCoreIdentity &self,
                                std::uint32_t now_ms) noexcept;
    MeshCoreEvent receiveSealed(const Envelope &envelope, const MeshCoreIdentity &self,
                                std::uint32_t now_ms) noexcept;
    MeshCoreEvent receiveChannel(const Envelope &envelope,
                                 const ChannelKeyProvider *keys) noexcept;
    MeshCoreEvent takeReceipt(std::uint32_t receipt) noexcept;
    void sendReceipt(MeshCoreContact &contact, const Envelope &envelope,
                     const std::uint8_t receipt[6], const MeshCoreIdentity &self,
                     std::uint32_t now_ms) noexcept;
    bool sendPathReturn(const MeshCoreContact &contact, const Envelope &envelope,
                        const std::uint8_t *receipt, const MeshCoreIdentity &self,
                        std::uint32_t due_ms) noexcept;
    bool attempt(Pending &pending, const MeshCoreIdentity &self, std::uint32_t now_ms) noexcept;
    /// `contact` null floods; otherwise the frame follows its known path.
    bool queue(std::uint8_t type, const MeshCoreContact *contact, const std::uint8_t *payload,
               std::size_t length, std::uint32_t due_ms) noexcept;
    MeshCoreContact *findKey(const std::uint8_t public_key[32]) noexcept;
    MeshCoreContact *slotForNewContact() noexcept;
    void ensureSecret(MeshCoreContact &contact, const MeshCoreIdentity &self) noexcept;
    std::uint8_t randomByte() noexcept { return random_ != nullptr ? random_() : 0U; }

    MeshCoreContact contacts_[kMeshCoreContactCapacity]{};
    Outgoing outgoing_[8]{};
    Pending pending_[4]{};
    std::uint8_t seen_[64][8]{};
    std::size_t seen_next_ = 0;
    std::uint32_t revision_ = 0;
    std::uint32_t last_verify_ms_ = 0;
    bool verified_once_ = false;
    RandomByte random_ = nullptr;
    AirtimeMs airtime_ = nullptr;
};

} // namespace lilyshark
