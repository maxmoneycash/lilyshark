#pragma once

#include "../chat/state.h"
#include "../chat/threads.h"
#include "../event_log.h"
#include "../layout.h"
#include "../state.h"

namespace {

// ── Channel keys ────────────────────────────────────────────────────────────
// A channel key is the one thing an operator brings to the deck that the deck
// cannot work out for itself: the shared secret of a channel somebody let them
// read. Without one the analyzer sees only the channel every radio ships with.
//
// The manager is a second page of the Settings screen rather than a route of
// its own. ShellRoute and SettingsItem belong to the shell model
// (firmware/include/lilyshark/ui/app_shell.h), and the seven-row menu already runs down
// to the BACK strip at y=204, so there is neither a spare route nor a spare
// row. The page is reached by the CHANNEL KEYS chip in that strip, or by
// pressing right on the menu.
//
// Nothing on these pages ever draws key bytes. A stored key is identified by
// its name and by the one-way fingerprint ChannelKeyStore computes, and the
// digits being typed are masked, so a screenshot of any of them is safe to
// hand to somebody. The reasoning is docs/security/channel-key-security.md.

enum class ChannelKeyPage : std::uint8_t {
    List,
    Actions,
    EnterKey,
    EnterName,
    ConfirmRemove,
};

constexpr lv_coord_t kChannelKeyRowH = 20;
constexpr lv_coord_t kChannelKeyChipX = 190;
constexpr lv_coord_t kChannelKeyChipW = 122;
constexpr lv_coord_t kChannelKeyActionsFirstY = 76;
constexpr lv_coord_t kChannelKeyConfirmFirstY = 84;
constexpr lv_coord_t kChannelKeyActionRowH = 26;
constexpr std::size_t kChannelKeyDigitCount = kChannelKeySize * 2U;

ChannelKeyStore channel_keys{};
bool channel_keys_open = false;
/// True once a key record is known to exist in flash, so a setup reset knows
/// whether there is anything to erase and never writes over a namespace that
/// has never held keys.
bool channel_keys_stored = false;
ChannelKeyPage channel_key_page = ChannelKeyPage::List;
std::size_t channel_key_selection = 0U;
std::size_t channel_key_action_slot = 0U;
std::size_t channel_key_action_selection = 0U;
bool channel_key_remove_confirmed = false;
bool channel_key_renaming = false;
char channel_key_digits[kChannelKeyDigitCount + 1U]{};
std::size_t channel_key_digit_count = 0U;
char channel_key_name[kChannelKeyNameCapacity]{};
std::size_t channel_key_name_length = 0U;
char channel_key_notice[40]{};

void set_channel_key_notice(const char *text) noexcept
{
    std::snprintf(channel_key_notice, sizeof(channel_key_notice), "%s", text);
}

/// The half-typed key is secret too. A volatile write is used because the
/// compiler is entitled to drop a plain store to a buffer nothing reads again.
void wipe_channel_key_digits() noexcept
{
    volatile char *target = channel_key_digits;
    for (std::size_t index = 0; index < sizeof(channel_key_digits); ++index) {
        target[index] = '\0';
    }
    channel_key_digit_count = 0U;
}

std::size_t channel_key_row_count() noexcept
{
    // One row per key, plus the row that adds another.
    return channel_keys.size() + 1U;
}

// ── The chat threads a key list implies ─────────────────────────────────────
// A stored key is a channel the operator was let into, and a channel with no
// conversation attached is a channel you can only overhear. These two calls
// are the whole bridge between the key store and Chat, and they are the only
// place either one reads the other.

bool channel_key_for_fingerprint(const char *fingerprint, const std::uint8_t *&key,
                                 const char *&name) noexcept
{
    key = nullptr;
    name = nullptr;
    if (fingerprint == nullptr || fingerprint[0] == '\0') return false;
    for (std::size_t slot = 0; slot < channel_keys.size(); ++slot) {
        char print[kChannelKeyFingerprintDigits + 1]{};
        if (!channel_keys.fingerprint(slot, print, sizeof(print))) continue;
        if (std::strcmp(print, fingerprint) != 0) continue;
        key = channel_keys.channelKeyBytes(slot);
        name = channel_keys.name(slot);
        return key != nullptr && name != nullptr;
    }
    return false;
}

/// The seal for a channel the PHONE selected, by index into the list the
/// config dump advertised.
///
/// Index 0 is the primary -- the default-PSK channel every Meshtastic radio
/// shares -- and is returned as an empty seal, which is how the transmit path
/// already spells "use the default". Indices above that are this deck's own
/// stored keys in slot order, matching writeApiChannelList.
///
/// The phone chooses by index and never holds a key. The deck has them and
/// the deck seals; a key that never leaves the radio cannot leak from a
/// phone, and the phone being the user's own does not make it a good place to
/// keep one.
///
/// An index past the end returns false rather than silently falling back to
/// the default channel. Sending a message in the clear because the channel
/// the operator picked no longer exists is the kind of quiet downgrade that
/// this file has had to be corrected for before.
/// `fingerprint_out` must outlive the seal: MeshtasticChannelSeal holds a
/// pointer, not a copy, and a buffer local to this function would dangle the
/// moment it returned.
bool channel_seal_for_api_index(std::uint32_t index, MeshtasticChannelSeal &seal,
                                char *fingerprint_out,
                                std::size_t fingerprint_capacity) noexcept
{
    seal = MeshtasticChannelSeal{};
    if (index == 0U) return true;
    const std::size_t slot = static_cast<std::size_t>(index - 1U);
    if (slot >= channel_keys.size()) return false;
    const std::uint8_t *key = channel_keys.channelKeyBytes(slot);
    const char *name = channel_keys.name(slot);
    if (key == nullptr || name == nullptr) return false;
    seal.key = key;
    seal.name = name;
    if (fingerprint_out != nullptr && fingerprint_capacity > 0U &&
        channel_keys.fingerprint(slot, fingerprint_out, fingerprint_capacity)) {
        seal.fingerprint = fingerprint_out;
    }
    return true;
}

/// Revision of the key list the thread tabs were last built from. Rebuilding
/// on every redraw would mean eight SHA-256 fingerprints per keystroke while a
/// message is being typed, and Chat redraws on every keystroke.
std::uint32_t chat_key_threads_revision = 0U;
bool chat_key_threads_built = false;

void chat_sync_key_threads() noexcept
{
    if (chat_key_threads_built && chat_key_threads_revision == channel_keys.revision()) {
        return;
    }
    chat_key_threads_revision = channel_keys.revision();
    chat_key_threads_built = true;

    // Remember which thread the operator was reading before the tabs move
    // under them, by identity rather than by index.
    const ChatPeer previous = chat_active_thread();

    static ChatPeer rebuilt[kChatPeerCapacity];
    for (ChatPeer &peer : rebuilt) peer = ChatPeer{};
    std::size_t count = 0U;
    rebuilt[count] = chat_peer_count > 0U ? chat_peers[0] : ChatPeer{};
    // Slot zero is EVERYONE and stays the public thread whatever else happens
    // to the key list. Nothing below can write a fingerprint into it.
    rebuilt[count].node = 0xffffffffU;
    rebuilt[count].key_fp[0] = '\0';
    std::snprintf(rebuilt[count].name, sizeof(rebuilt[count].name), "%s",
                  chat_public_name());
    ++count;

    for (std::size_t slot = 0; slot < channel_keys.size() && count < kChatPeerCapacity;
         ++slot) {
        char print[kChannelKeyFingerprintDigits + 1]{};
        const char *name = channel_keys.name(slot);
        if (name == nullptr || !channel_keys.fingerprint(slot, print, sizeof(print))) {
            continue;
        }
        ChatPeer &thread = rebuilt[count];
        thread = ChatPeer{};
        // A keyed thread addresses the channel, not a person: everyone holding
        // the key can already read anything sealed with it, so there is no
        // narrower audience for the deck to pretend to offer.
        thread.node = 0xffffffffU;
        std::snprintf(thread.name, sizeof(thread.name), "%s", name);
        std::snprintf(thread.key_fp, sizeof(thread.key_fp), "%s", print);
        // Carry the unread count across a rename or a reorder. Matched on the
        // fingerprint, so it follows the key material and not the label.
        for (std::size_t index = 0; index < chat_peer_count; ++index) {
            if (std::strcmp(chat_peers[index].key_fp, print) != 0) continue;
            thread.unread = chat_peers[index].unread;
            break;
        }
        ++count;
    }

    for (std::size_t index = 1; index < chat_peer_count && count < kChatPeerCapacity;
         ++index) {
        if (chat_peers[index].key_fp[0] != '\0') continue;
        rebuilt[count++] = chat_peers[index];
    }

    for (std::size_t index = 0; index < count; ++index) chat_peers[index] = rebuilt[index];
    for (std::size_t index = count; index < kChatPeerCapacity; ++index) {
        chat_peers[index] = ChatPeer{};
    }
    chat_peer_count = count;

    // Put the operator back on the thread they were reading, found by
    // identity. When it is gone -- its key was just removed -- they land on
    // EVERYONE rather than on whichever thread inherited its index. Landing
    // silently in a different conversation with a draft already typed is how a
    // message ends up on the wrong channel.
    chat_peer_index = 0U;
    for (std::size_t index = 0; index < chat_peer_count; ++index) {
        if (chat_peers[index].node != previous.node) continue;
        if (std::strcmp(chat_peers[index].key_fp, previous.key_fp) != 0) continue;
        chat_peer_index = index;
        break;
    }
    chat_sync_unread();
}

/// Show the conversations of the network the radio is on. The half-typed message
/// goes, because it was written to somebody else.
void chat_use_network(ChatNetwork network) noexcept
{
    if (network == chat_network) return;
    chat_network = network;
    for (ChatPeer &peer : chat_peers) peer = ChatPeer{};
    chat_peer_count = 1U;
    chat_peer_index = 0U;
    chat_draft[0] = '\0';
    chat_draft_len = 0U;
    chat_scroll_offset = 0U;
    chat_tx_failed = false;
    chat_key_threads_built = false;
    chat_sync_key_threads();
    chat_remember_peers_from_log();
}

#if defined(LILYSHARK_DEVICE)
// ── Reading a frame with the operator's keys ────────────────────────────────
// The frame store only exists on the device build, so these live behind the
// same guard as the ingest path they serve.

bool read_frame_payload(const FrameRecord &record, MeshtasticPayload &payload,
                        MeshtasticKeyState &key_state) noexcept
{
    if(record.decoded.protocol != ProtocolId::Meshtastic) return false;
    if(record.decoded.payload_length == 0U) return false;
    if(record.raw.captured_length <
       static_cast<std::uint16_t>(record.decoded.payload_offset +
                                  record.decoded.payload_length)) {
        return false;
    }
    // The decoder already tried the published default key on this frame, and
    // AttributeDefaultKeyReadable is the record of what happened. When it
    // failed and the operator has stored nothing, there is no key left to try,
    // so the frame stays opaque without spending a second decryption on a key
    // already known not to fit. With keys stored the answer is recomputed from
    // the frame every time rather than cached, because it is a function of the
    // key list and changes the instant a key is added or taken away -- a cache
    // would be a second copy of that fact, and a stale one.
    if(!record.decoded.hasAttribute(AttributeDefaultKeyReadable) && channel_keys.empty()) {
        return false;
    }
    return readMeshtasticPayloadWithKeys(
        record.raw.bytes + record.decoded.payload_offset, record.decoded.payload_length,
        record.decoded.source, record.decoded.packet_id, &channel_keys, payload, key_state);
}

bool read_frame_lxmf(const FrameRecord &record, LxmfMessage &message) noexcept
{
    const auto &packet = record.decoded;
    if(packet.protocol != ProtocolId::Reticulum || packet.state == DecodeState::Malformed ||
       packet.hasAttribute(AttributeEncrypted) || record.raw.wasTruncated() ||
       ReticulumDecoder::headerLength(packet) == 0U ||
       ReticulumDecoder::isRNodeSplitFrame(packet) || ReticulumDecoder::isIfacProtected(packet) ||
       ReticulumDecoder::packetType(packet) != ReticulumPacketType::Data ||
       ReticulumDecoder::destinationType(packet) != ReticulumDestinationType::Plain ||
       ReticulumDecoder::context(packet) != 0U ||
       static_cast<std::size_t>(packet.payload_offset) + packet.payload_length >
           record.raw.captured_length) {
        return false;
    }
    return readLxmfMessage(record.raw.bytes + packet.payload_offset, packet.payload_length,
                           message, LxmfFraming::Opportunistic);
}

/// The operator's name for the key that opened a payload, or nullptr when the
/// published default key did -- which is the answer every screen needs, since
/// a decode result carries a slot index and never key material. A slot whose
/// key has gone reads as REMOVED rather than as no key at all, because the
/// message did arrive under one.
const char *stored_key_name(const MeshtasticKeyState &key_state) noexcept
{
    if(key_state.source != MeshtasticKeySource::StoredKey) return nullptr;
    const char *name = channel_keys.name(key_state.slot);
    return name != nullptr ? name : "REMOVED";
}

/// The same fact as a phrase, for a screen with room to say it in full.
void format_key_provenance(char *out, std::size_t capacity,
                           const MeshtasticKeyState &key_state) noexcept
{
    if(out == nullptr || capacity == 0U) return;
    out[0] = '\0';
    const char *name = stored_key_name(key_state);
    if(name != nullptr) {
        std::snprintf(out, capacity, "KEY %s", name);
    } else if(key_state.source == MeshtasticKeySource::DefaultKey) {
        std::snprintf(out, capacity, "DEFAULT KEY");
    }
}

bool ensure_preferences_ready() noexcept;

bool write_channel_keys() noexcept
{
    if(!ensure_preferences_ready()) return false;
    std::uint8_t bytes[kChannelKeyStoreRecordSize]{};
    if(!channel_keys.encode(bytes, sizeof(bytes))) return false;
    const bool ok =
        profile_preferences.putBytes("keys", bytes, sizeof(bytes)) == sizeof(bytes);
    volatile std::uint8_t *scrub = bytes;
    for(std::size_t index = 0; index < sizeof(bytes); ++index) scrub[index] = 0U;
    if(ok) channel_keys_stored = true;
    return ok;
}

bool load_channel_keys() noexcept
{
    if(!ensure_preferences_ready()) return false;
    if(profile_preferences.getBytesLength("keys") != kChannelKeyStoreRecordSize) return false;
    std::uint8_t bytes[kChannelKeyStoreRecordSize]{};
    if(profile_preferences.getBytes("keys", bytes, sizeof(bytes)) != sizeof(bytes)) return false;
    const ChannelKeyDecodeResult result = channel_keys.decode(bytes, sizeof(bytes));
    volatile std::uint8_t *scrub = bytes;
    for(std::size_t index = 0; index < sizeof(bytes); ++index) scrub[index] = 0U;
    if(result != ChannelKeyDecodeResult::LoadedV1) {
        Serial.println("Lilyshark channel key record invalid; stored keys were not loaded");
        return false;
    }
    channel_keys_stored = true;
    return true;
}
#endif

/// Saves the key list. The simulator has no NVS, so it reports success and
/// keeps the list for the session -- the same shape the capture and display
/// settings already take there.
bool save_channel_keys() noexcept
{
#if defined(LILYSHARK_DEVICE)
    return write_channel_keys();
#else
    return true;
#endif
}

/// Setup reset. Unlike every other preference this does not roll back: if the
/// erase fails the in-memory keys stay gone, so nothing on this deck can use
/// them for the rest of the session, and the event says plainly that a copy
/// may still be in flash. Putting secrets back because a write failed would be
/// the wrong way round.
void reset_channel_keys() noexcept
{
    const bool had_keys = !channel_keys.empty() || channel_keys_stored;
    channel_keys.clear();
    channel_keys_open = false;
    channel_key_page = ChannelKeyPage::List;
    channel_key_selection = 0U;
    wipe_channel_key_digits();
    channel_key_notice[0] = '\0';
    if(!had_keys) return;
    const bool erased = save_channel_keys();
    if(erased) channel_keys_stored = false;
#if defined(LILYSHARK_DEVICE)
    record_runtime_event(erased ? RuntimeEventSeverity::Info : RuntimeEventSeverity::Error,
                         RuntimeEventType::System,
                         erased ? "Stored channel keys erased by setup reset"
                                : "Channel keys cleared but the erase failed; a copy may "
                                  "remain in flash");
#endif
}

void open_channel_keys() noexcept
{
    channel_keys_open = true;
    channel_key_page = ChannelKeyPage::List;
    channel_key_selection = 0U;
    channel_key_renaming = false;
    wipe_channel_key_digits();
    channel_key_name[0] = '\0';
    channel_key_name_length = 0U;
    channel_key_notice[0] = '\0';
    build_current_screen();
}

void close_channel_keys() noexcept
{
    channel_keys_open = false;
    channel_key_page = ChannelKeyPage::List;
    wipe_channel_key_digits();
    channel_key_notice[0] = '\0';
    build_current_screen();
}

} // namespace
