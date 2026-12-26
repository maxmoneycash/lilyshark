#pragma once

// What survives a restart: identities, settings, pinned nodes, the chat log and
// the radio profile.

#if defined(LILYSHARK_DEVICE)

#include "../chat/log.h"
#include "../chat/state.h"
#include "../chat/threads.h"
#include "../event_log.h"
#include "../state.h"

namespace {

bool ensure_preferences_ready() noexcept
{
    if(profile_preferences_ready) return true;
    profile_preferences_ready = profile_preferences.begin("lilyshark", false);
    return profile_preferences_ready;
}

/// Our Curve25519 identity: loaded from NVS, or minted once from hardware
/// randomness and kept forever after. The key IS the identity -- regenerating
/// it every boot would mean every peer's stored copy goes stale and private
/// replies silently stop arriving, so a failure to persist is a failure to
/// have an identity at all.
bool load_or_create_pkc_identity() noexcept
{
    if(!ensure_preferences_ready()) return false;
    if(profile_preferences.getBytesLength("pkc") == sizeof(pkc_identity) &&
       profile_preferences.getBytes("pkc", &pkc_identity, sizeof(pkc_identity)) ==
           sizeof(pkc_identity)) {
        pkc_identity_ready = true;
        return true;
    }
    std::uint8_t entropy[32]{};
#if defined(ESP_PLATFORM)
    // esp_random is the hardware RNG; it is only properly seeded once the RF
    // subsystem is up, which it is by the time settings load.
    for(std::size_t index = 0; index < sizeof(entropy); index += 4U) {
        const std::uint32_t word = esp_random();
        entropy[index] = static_cast<std::uint8_t>(word);
        entropy[index + 1U] = static_cast<std::uint8_t>(word >> 8U);
        entropy[index + 2U] = static_cast<std::uint8_t>(word >> 16U);
        entropy[index + 3U] = static_cast<std::uint8_t>(word >> 24U);
    }
#else
    return false;
#endif
    if(!::lilyshark::meshtasticPkcGenerateKeypair(entropy, pkc_identity)) return false;
    if(profile_preferences.putBytes("pkc", &pkc_identity, sizeof(pkc_identity)) !=
       sizeof(pkc_identity)) {
        // An identity that cannot be stored must not be used: peers would
        // cache a key this deck forgets at the next power cycle.
        pkc_identity = ::lilyshark::MeshtasticPkcKeypair{};
        return false;
    }
    pkc_identity_ready = true;
    return true;
}

/// MeshCore's own rule, from LocalIdentity::validatePrivateKey: a public key
/// whose first byte is 0x00 or 0xff is unusable, because that byte is the
/// node's path hash on the wire and both values are reserved there.
bool usable_meshcore_public_key(const std::uint8_t *key) noexcept
{
    return key[0] != 0x00U && key[0] != 0xffU;
}

/// Our MeshCore identity: loaded from NVS, or minted once from hardware
/// randomness and kept forever after. Same contract as the Curve25519 identity
/// above — an identity that cannot be stored must not be used, because peers
/// file us under the key they first heard and a key this deck forgets at the
/// next power cycle turns every reconnection into a new stranger.
bool load_or_create_meshcore_identity() noexcept
{
    if(!ensure_preferences_ready()) return false;
    if(profile_preferences.getBytesLength("mcid") == sizeof(meshcore_private_key) &&
       profile_preferences.getBytes("mcid", meshcore_private_key,
                                    sizeof(meshcore_private_key)) ==
           sizeof(meshcore_private_key)) {
        ::lilyshark::crypto::ed25519DerivePublicKey(meshcore_public_key, meshcore_private_key);
        if(usable_meshcore_public_key(meshcore_public_key)) {
            meshcore_identity_ready = true;
            return true;
        }
        // A stored key that derives a reserved path hash was never usable on
        // the air, so it is not an identity worth keeping. Fall through and
        // mint a replacement rather than advertising something stock nodes
        // refuse to file.
    }
#if defined(ESP_PLATFORM)
    // esp_random is the hardware RNG, properly seeded once the RF subsystem is
    // up, which it is by the time settings load. Retry rather than accept a
    // reserved first byte; two values out of 256 are excluded, so this
    // effectively never runs twice.
    for(int attempt = 0; attempt < 8; ++attempt) {
        std::uint8_t seed[::lilyshark::crypto::kEd25519SeedSize]{};
        for(std::size_t index = 0; index < sizeof(seed); index += 4U) {
            const std::uint32_t word = esp_random();
            seed[index] = static_cast<std::uint8_t>(word);
            seed[index + 1U] = static_cast<std::uint8_t>(word >> 8U);
            seed[index + 2U] = static_cast<std::uint8_t>(word >> 16U);
            seed[index + 3U] = static_cast<std::uint8_t>(word >> 24U);
        }
        ::lilyshark::crypto::ed25519CreateKeypair(meshcore_public_key, meshcore_private_key, seed);
        if(usable_meshcore_public_key(meshcore_public_key)) break;
    }
    if(!usable_meshcore_public_key(meshcore_public_key)) {
        std::memset(meshcore_public_key, 0, sizeof(meshcore_public_key));
        std::memset(meshcore_private_key, 0, sizeof(meshcore_private_key));
        return false;
    }
#else
    return false;
#endif
    if(profile_preferences.putBytes("mcid", meshcore_private_key,
                                    sizeof(meshcore_private_key)) !=
       sizeof(meshcore_private_key)) {
        std::memset(meshcore_public_key, 0, sizeof(meshcore_public_key));
        std::memset(meshcore_private_key, 0, sizeof(meshcore_private_key));
        return false;
    }
    meshcore_identity_ready = true;
    return true;
}

/// Read the persisted advert-clock floor. A deck that has never advertised
/// starts at the constant floor; anything shorter or longer than four bytes is
/// treated as absent rather than guessed at.
void load_meshcore_advert_clock() noexcept
{
    std::uint32_t stored = kMeshCoreAdvertEpochFloor;
    std::uint8_t bytes[4]{};
    if(ensure_preferences_ready() &&
       profile_preferences.getBytesLength("mcclock") == sizeof(bytes) &&
       profile_preferences.getBytes("mcclock", bytes, sizeof(bytes)) == sizeof(bytes)) {
        const std::uint32_t value = static_cast<std::uint32_t>(bytes[0]) |
                                    (static_cast<std::uint32_t>(bytes[1]) << 8U) |
                                    (static_cast<std::uint32_t>(bytes[2]) << 16U) |
                                    (static_cast<std::uint32_t>(bytes[3]) << 24U);
        // A stored floor below the built-in one can only come from a much
        // older record; taking the later of the two keeps the clock moving
        // forward, which is the whole contract.
        if(value > stored) stored = value;
    }
    meshcore_clock_floor = stored;
    meshcore_clock_reserved_through = stored;
    meshcore_last_advert_timestamp = stored;
}

bool store_meshcore_advert_clock(std::uint32_t reserved_through) noexcept
{
    if(!ensure_preferences_ready()) return false;
    const std::uint8_t bytes[4] = {
        static_cast<std::uint8_t>(reserved_through & 0xffU),
        static_cast<std::uint8_t>((reserved_through >> 8U) & 0xffU),
        static_cast<std::uint8_t>((reserved_through >> 16U) & 0xffU),
        static_cast<std::uint8_t>((reserved_through >> 24U) & 0xffU),
    };
    return profile_preferences.putBytes("mcclock", bytes, sizeof(bytes)) == sizeof(bytes);
}

/// Claim the next advert timestamp, extending the persisted reservation when
/// this one would reach it. Returns false when the reservation could not be
/// written, and the advert must then not be sent: a timestamp we cannot
/// promise to stay below after a reboot is a timestamp that can make every
/// future advert from this key look like a replay.
bool reserve_meshcore_advert_timestamp(std::uint32_t &timestamp) noexcept
{
    const std::uint32_t seconds_since_boot = static_cast<std::uint32_t>(millis() / 1000UL);
    const std::uint32_t candidate = ::lilyshark::meshCoreNextAdvertTimestamp(
        meshcore_clock_floor, seconds_since_boot, meshcore_last_advert_timestamp);
    if(candidate >= meshcore_clock_reserved_through) {
        const std::uint32_t reserved = candidate > 0xffffffffU - kMeshCoreClockReserveSeconds
                                           ? 0xffffffffU
                                           : candidate + kMeshCoreClockReserveSeconds;
        if(!store_meshcore_advert_clock(reserved)) return false;
        meshcore_clock_reserved_through = reserved;
    }
    meshcore_last_advert_timestamp = candidate;
    timestamp = candidate;
    return true;
}

bool write_app_settings() noexcept
{
    if(!ensure_preferences_ready()) return false;
    std::uint8_t bytes[kAppSettingsV1Size]{};
    return encodeAppSettingsV1(app_settings, bytes, sizeof(bytes)) &&
           profile_preferences.putBytes("app", bytes, sizeof(bytes)) == sizeof(bytes);
}

bool load_app_settings() noexcept
{
    app_settings = defaultAppSettings();
    if(!ensure_preferences_ready()) return false;
    const std::size_t stored_size = profile_preferences.getBytesLength("app");
    if(stored_size != kAppSettingsV1Size) return false;
    std::uint8_t bytes[kAppSettingsV1Size]{};
    if(profile_preferences.getBytes("app", bytes, sizeof(bytes)) != sizeof(bytes)) return false;
    AppSettings candidate{};
    if(decodeAppSettings(bytes, sizeof(bytes), candidate) != AppSettingsDecodeResult::LoadedV1) {
        Serial.println("Lilyshark app settings invalid; first-run setup required");
        return false;
    }
    app_settings = candidate;
    return true;
}

// ── Peer keys across a reboot ───────────────────────────────────────────────
// Trust on first use is only as long as the memory of the first use. Without
// this, switching the deck off and on would be all an impostor needed.

std::uint32_t identity_pins_saved_revision = 0U;
std::uint32_t identity_pins_next_save_ms = 0U;
/// Anybody can announce a key, so anybody can change what is worth saving.
/// This is what stands between them and the flash.
constexpr std::uint32_t kIdentityPinSaveMs = 600000U;

bool write_identity_pins() noexcept
{
    const IdentityWatch *watch = identity_watch();
    if(watch == nullptr || !ensure_preferences_ready()) return false;
    static std::uint8_t bytes[kIdentityPinRecordSize]{};
    if(!watch->encodePins(bytes, sizeof(bytes))) return false;
    if(profile_preferences.putBytes("pins", bytes, sizeof(bytes)) != sizeof(bytes)) return false;
    identity_pins_saved_revision = watch->pinRevision();
    return true;
}

bool load_identity_pins() noexcept
{
    IdentityWatch *watch = identity_watch();
    if(watch == nullptr || !ensure_preferences_ready()) return false;
    if(profile_preferences.getBytesLength("pins") != kIdentityPinRecordSize) return false;
    static std::uint8_t bytes[kIdentityPinRecordSize]{};
    if(profile_preferences.getBytes("pins", bytes, sizeof(bytes)) != sizeof(bytes) ||
       !watch->decodePins(bytes, sizeof(bytes))) {
        return false;
    }
    identity_pins_saved_revision = watch->pinRevision();
    return true;
}

void service_identity_pins(std::uint32_t now_ms) noexcept
{
    const IdentityWatch *watch = identity_watch();
    if(watch == nullptr || watch->pinRevision() == identity_pins_saved_revision ||
       static_cast<std::int32_t>(now_ms - identity_pins_next_save_ms) < 0) {
        return;
    }
    identity_pins_next_save_ms = now_ms + kIdentityPinSaveMs;
    (void)write_identity_pins();
}

/// Forget everybody, here and in flash. Part of handing the deck on.
void reset_identity_watch() noexcept
{
    if(identity_watch() == nullptr) return;
    identity_watch()->clear();
    identity_detail_open = false;
    identity_accept_armed = false;
    if(!write_identity_pins()) {
        record_runtime_event(RuntimeEventSeverity::Error, RuntimeEventType::Security,
                             "Peer keys cleared but not erased from flash");
    }
}

bool write_chat_log() noexcept
{
    if(!ensure_preferences_ready()) return false;
    // Static rather than automatic: two and a half kilobytes is more stack
    // than the loop task has to spare.
    static std::uint8_t bytes[kChatArchiveSize]{};
    if(encode_chat_archive(bytes, sizeof(bytes)) != sizeof(bytes)) return false;
    return profile_preferences.putBytes("chat", bytes, sizeof(bytes)) == sizeof(bytes);
}

bool load_chat_log() noexcept
{
    if(!ensure_preferences_ready()) return false;
    if(profile_preferences.getBytesLength("chat") != kChatArchiveSize) return false;
    static std::uint8_t bytes[kChatArchiveSize]{};
    if(profile_preferences.getBytes("chat", bytes, sizeof(bytes)) != sizeof(bytes)) return false;
    if(!decode_chat_archive(bytes, sizeof(bytes))) return false;
    // The thread list is rebuilt from the lines rather than stored twice, so
    // there is no second copy to fall out of step with them.
    for(std::size_t index = 0; index < chat_log_count; ++index) {
        const ChatLine &line = chat_log[(chat_log_start + index) % kChatLogCapacity];
        if(!line.mine && line.peer != 0U && line.peer != 0xffffffffU) {
            chat_remember_peer(line.peer, line.from);
        }
    }
    chat_log_dirty = false;
    return true;
}

bool write_saved_profile(const RadioProfile &profile) noexcept
{
    if(!ensure_preferences_ready()) return false;
    std::uint8_t bytes[kSavedProfileV2Size]{};
    return encodeSavedProfileV2(profile, bytes, sizeof(bytes)) &&
           profile_preferences.putBytes("profile", bytes, sizeof(bytes)) == sizeof(bytes);
}

bool load_saved_profile(RadioProfile &profile) noexcept
{
    if(!ensure_preferences_ready()) return false;

    const std::size_t stored_size = profile_preferences.getBytesLength("profile");
    if(stored_size != kSavedProfileV1Size && stored_size != kSavedProfileV2Size) {
        return false;
    }

    std::uint8_t bytes[kSavedProfileV2Size]{};
    if(profile_preferences.getBytes("profile", bytes, stored_size) != stored_size) return false;
    RadioProfile candidate{};
    const SavedProfileDecodeResult result = decodeSavedProfile(bytes, stored_size, candidate);
    if(result == SavedProfileDecodeResult::Invalid) return false;
    if(result == SavedProfileDecodeResult::MigratedV1 && !write_saved_profile(candidate)) {
        Serial.println("Lilyshark saved profile loaded but v2 migration was not saved");
    }

    for(std::size_t index = 0; index < builtinProfileCount(); ++index) {
        if(builtinProfiles()[index].id == candidate.id) {
            active_profile_index = index;
            break;
        }
    }
    profile = candidate;
    return true;
}

bool save_active_profile() noexcept
{
    return write_saved_profile(radio_service.activeProfile());
}

} // namespace

#endif // LILYSHARK_DEVICE
