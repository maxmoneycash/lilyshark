#pragma once

// Sending: Meshtastic messages, positions and acknowledgements, and MeshCore
// adverts.

#if defined(LILYSHARK_DEVICE)

#include "../chat/log.h"
#include "../event_log.h"
#include "../radio_labels.h"
#include "../state.h"
#include "ingest.h"
#include "storage.h"

std::uint32_t next_meshtastic_packet_id() noexcept
{
    static std::uint32_t packet_id = 0;
    if (packet_id == 0U) {
        packet_id = localMeshtasticNodeNum() ^ 0x9e3779b9U;
        if (packet_id == 0U) packet_id = 1U;
    }
    return packet_id++;
}

void announce_local_mesh_identity() noexcept
{
    char short_name[8]{};
    formatLocalMeshtasticShortName(short_name, sizeof(short_name));
    Serial.printf("Lilyshark mesh identity: !%08lX (%s)\n",
                  static_cast<unsigned long>(localMeshtasticNodeNum()), short_name);
    if (!app_settings.simulate_mode && radio_service.status().initialized) {
        (void)send_nodeinfo_beacon(millis());
    }
}

/// Every automatic NodeInfo goes through here, and at most one goes out per
/// kNodeInfoMinimumSpacingMs. Stamping the shared clock is what makes the
/// boot announcement count as the scheduler's first beacon instead of being
/// followed by a second one on the first pass of loop().
///
/// The attempt is stamped whether or not the radio took it, as the MeshCore
/// advert's is: a deck that cannot transmit must not retry every loop.
bool send_nodeinfo_beacon(std::uint32_t now_ms) noexcept
{
    // Not on a MeshCore or RNode profile, and not stamped there either: a
    // refused attempt must not hold back the announcement owed when the
    // operator tunes to a Meshtastic profile.
    if (radio_service.activeProfile().protocol_hint != ProtocolId::Meshtastic) return false;
    if (mesh_beacon_last_nodeinfo_ms != 0U &&
        static_cast<std::uint32_t>(now_ms - mesh_beacon_last_nodeinfo_ms) <
            kNodeInfoMinimumSpacingMs) {
        return false;
    }
    mesh_beacon_last_nodeinfo_ms = now_ms == 0U ? 1U : now_ms;
    return transmit_meshtastic(MeshtasticPort::NodeInfo, nullptr);
}

/// The position this deck may put on the air right now: the deck's own fix,
/// else (where `allow_phone`) a fresh phone fix, and only with SHARE POSITION
/// on. See core/position_sharing.h for the rule and its tests.
::lilyshark::SharedPosition current_shared_position(std::uint32_t now_ms,
                                                    bool allow_phone = true) noexcept
{
    ::lilyshark::PositionSharingInputs inputs{};
    inputs.share_enabled = app_settings.share_position;
    const GpsStatus &gps = hardware_status.snapshot().gps;
    inputs.gps_fix = app_settings.gps_enabled && gps.state == GpsState::Fix &&
                     gps.position_valid;
    inputs.gps_latitude_degrees = gps.latitude_degrees;
    inputs.gps_longitude_degrees = gps.longitude_degrees;
    inputs.phone_fix = allow_phone && phone_fix_usable(now_ms);
    inputs.phone_latitude_degrees = phone_fix.latitude_degrees;
    inputs.phone_longitude_degrees = phone_fix.longitude_degrees;
    return ::lilyshark::selectSharedPosition(inputs);
}

/// Ingest bytes this deck just put on the air, so traffic, captures and the
/// packet inspector show them like anything else that crossed this radio. Every
/// protocol's transmit path goes through here: a capture that omitted our own
/// frames would be a dishonest record of the channel.
///
/// Our own frames used to arrive here with no timestamp and no airtime, and
/// that was not cosmetic. Three things followed. build_utilization() skips
/// anything older than its sixty-second window, and an unset timestamp is
/// zero, so after a minute of uptime the airtime screen silently excluded
/// every frame this deck sent -- the one contributor it is directly
/// responsible for, and the one that was fifteen times over budget three
/// commits ago. Both capture writers serialise the timestamp verbatim, so
/// every .pcap and .lscap recorded our beacons at 1970-01-01, decades before
/// the traffic around them. And the rolling diagnostics refuse a record with
/// no timestamp outright, so our transmissions never reached those either.
void ingest_own_transmission(const std::uint8_t *frame, std::size_t length) noexcept
{
    RawFrame raw{};
    (void)raw.assignPayload(frame, length);
    const RadioProfile &profile = radio_service.activeProfile();
    raw.rf.direction = FrameDirection::Transmit;
    raw.rf.origin = FrameOrigin::Radio;
    raw.rf.modulation = profile.modulation;
    raw.rf.center_frequency_hz = profile.center_frequency_hz;
    raw.rf.bandwidth_hz = profile.bandwidth_hz;
    raw.rf.spreading_factor = profile.spreading_factor;
    raw.rf.coding_rate_denominator = profile.coding_rate_denominator;
    raw.rf.sync_word = profile.sync_word;
    raw.rf.preamble_symbols = profile.preamble_symbols;
    raw.rf.tx_power_dbm = profile.tx_power_dbm;
    raw.rf.profile_id = profile.id;
    raw.rf.crc = CrcStatus::Valid;
    raw.rf.timestamp_us = static_cast<std::uint64_t>(esp_timer_get_time());
    raw.rf.present_fields = RfFieldTimestamp | RfFieldFrequency | RfFieldBandwidth |
                            RfFieldSpreadingFactor | RfFieldCodingRate | RfFieldSyncWord |
                            RfFieldPreamble | RfFieldProfile;
    // Zero means the profile cannot support the calculation -- FSK, or an
    // uninitialised modem. Leave the field absent in that case instead of
    // recording no airtime for a frame that plainly occupied the channel.
    raw.rf.airtime_us = radio_service.airtimeUsFor(length);
    if (raw.rf.airtime_us != 0U) {
        raw.rf.present_fields |= RfFieldAirtime;
    }
    ingest_analyzer_frame(raw, profile, true);
    live_data_dirty = true;
}

/// Encode and send one request, and ingest the transmitted frame so it shows
/// in traffic and captures like anything else on the air. Shared by messages,
/// beacons, and Routing acknowledgements.
bool transmit_meshtastic_request(const MeshtasticEncodeRequest &request) noexcept
{
    // Startup, USB-link beacons and explicit sends share this path. A
    // Meshtastic packet must never be sent using a MeshCore or RNode profile.
    if (radio_service.activeProfile().protocol_hint != ProtocolId::Meshtastic) return false;
    std::uint8_t frame[kMaxFrameBytes]{};
    const std::size_t n = encodeMeshtasticFrame(request, frame, sizeof(frame));
    if (n == 0) return false;
    if (!radio_service.transmit(frame, n)) return false;
    ingest_own_transmission(frame, n);
    return true;
}

/// Why a MeshCore advert cannot go out right now, or nullptr when it can. The
/// strings are what the USB link reports, so a failed send says which of the
/// preconditions was missing instead of going quiet.
const char *meshcore_advert_blocker() noexcept
{
    if (app_settings.simulate_mode) return "simulate-mode";
    if (!radio_service.status().initialized) return "radio-unavailable";
    // The frame is only meaningful under a MeshCore profile. Sent under any
    // other one it is a well-formed MeshCore packet on a band where no
    // MeshCore node is listening, so this is gated on the tuned profile rather
    // than on the operator remembering.
    if (radio_service.activeProfile().protocol_hint != ProtocolId::MeshCore) {
        return "not-meshcore-profile";
    }
    if (!meshcore_identity_ready) return "no-identity";
    return nullptr;
}

/// Build, sign and transmit one advert. Returns nullptr when the frame went
/// out, or the short reason it did not.
///
/// Zero-hop is the ordinary reach: only nodes that hear us directly learn
/// about us and nobody repeats it, which is what stock companion firmware
/// sends by default. Flood costs the whole mesh airtime and is reserved for a
/// deliberate request.
const char *transmit_meshcore_advert(MeshCoreAdvertReach reach) noexcept
{
    const char *blocked = meshcore_advert_blocker();
    if (blocked != nullptr) return blocked;

    std::uint32_t timestamp = 0;
    if (!reserve_meshcore_advert_timestamp(timestamp)) return "clock-not-stored";

    MeshCoreAdvertAppData app_data{};
    app_data.node_type = MeshCoreNodeType::Chat;
    // One name for this deck on every network it speaks. The helper is named
    // for Meshtastic because that is where it first appeared, but what it
    // returns is the deck's own long name, and a node listed under two
    // different names is a node nobody can correlate.
    char name[24]{};
    formatLocalMeshtasticLongName(name, sizeof(name));
    app_data.name = name;
    // An advert's location is a position on the air like any other, so it
    // obeys the same rule: absent unless SHARE POSITION is on, and then the
    // centre of the same 13-bit cell a Meshtastic position would carry, not
    // the exact fix it used to carry every fifteen minutes. The deck's own
    // GPS only, as before: the phone fallback has never reached MeshCore.
    const ::lilyshark::SharedPosition shared =
        current_shared_position(millis(), /*allow_phone=*/false);
    if (shared.source != ::lilyshark::SharedPositionSource::None) {
        app_data.has_location = true;
        app_data.latitude_micros =
            ::lilyshark::meshtasticFixedToMeshCoreMicros(shared.wire_latitude_i);
        app_data.longitude_micros =
            ::lilyshark::meshtasticFixedToMeshCoreMicros(shared.wire_longitude_i);
    }

    std::uint8_t frame[kMeshCoreMaxFrameBytes]{};
    const std::size_t n = encodeMeshCoreAdvert(app_data, timestamp, reach, meshcore_public_key,
                                               meshcore_private_key, frame, sizeof(frame));
    if (n == 0) return "encode-failed";
    if (!radio_service.transmit(frame, n)) return "radio-error";
    ingest_own_transmission(frame, n);
    return nullptr;
}

const char *transmit_meshcore_text(const char *text, std::uint32_t to_contact,
                                   const MeshtasticChannelSeal &seal) noexcept
{
    const char *blocked = meshcore_advert_blocker();
    if (blocked != nullptr) return blocked;
    ::lilyshark::MeshCoreChat *chat = meshcore_chat();
    if (chat == nullptr) return "no-memory";
    if (text == nullptr || text[0] == '\0') return "empty";

    if (to_contact != 0xffffffffU) {
        const ::lilyshark::MeshCoreContact *contact = chat->contact(to_contact);
        if (contact == nullptr) return "unknown-contact";
        // Nobody can read a message from a stranger: MeshCore names the sender
        // by one byte and expects the reader to hold the key already. Our own
        // announcements reach only direct neighbours, so writing to somebody
        // further off for the first time introduces the deck to the mesh first.
        const std::uint32_t now = millis();
        if (!contact->talked_to && contact->hops > 0U &&
            (meshcore_last_introduction_ms == 0U ||
             now - meshcore_last_introduction_ms >= 600000U)) {
            const char *failure = transmit_meshcore_advert(MeshCoreAdvertReach::Flood);
            if (failure != nullptr) return failure;
            meshcore_last_introduction_ms = now == 0U ? 1U : now;
        }
    }
    std::uint32_t timestamp = 0;
    if (!reserve_meshcore_advert_timestamp(timestamp)) return "clock-not-stored";
    std::uint32_t receipt = 0;
    if (to_contact != 0xffffffffU) {
        receipt = chat->sendDirect(to_contact, text, timestamp, meshcore_identity(), millis());
        if (receipt == 0U) return "busy";
    } else {
        char name[24]{};
        formatLocalMeshtasticLongName(name, sizeof(name));
        const std::uint8_t *key =
            seal.key != nullptr ? seal.key : ::lilyshark::kMeshCorePublicChannelKey;
        if (!chat->sendChannel(key, name, text, timestamp, millis())) return "too-long-or-busy";
    }
    chat_push("ME", text, true, to_contact, nullptr, receipt, false, seal.name, seal.fingerprint);
    return nullptr;
}

/// Keep Chat on the radio's network, and send what the MeshCore side has due.
/// At most one frame per pass, so the screen and keyboard keep up.
void service_meshcore(std::uint32_t now) noexcept
{
    const bool tuned = radio_service.activeProfile().protocol_hint == ProtocolId::MeshCore;
    const ChatNetwork network = tuned ? ChatNetwork::MeshCore : ChatNetwork::Meshtastic;
    ::lilyshark::MeshCoreChat *chat = meshcore_chat();
    if (network != chat_network) {
        if (chat != nullptr) chat->abandonTraffic();
        chat_use_network(network);
        if (tuned && chat != nullptr) {
            for (std::size_t index = 0; index < ::lilyshark::kMeshCoreContactCapacity; ++index) {
                const ::lilyshark::MeshCoreContact *contact = chat->contactAt(index);
                if (contact != nullptr) chat_remember_peer(contact->id(), contact->name);
            }
        }
        live_data_dirty = true;
    }
    if (chat == nullptr || meshcore_advert_blocker() != nullptr) return;
    handle_meshcore_event(chat->service(meshcore_identity(), now));
    std::uint8_t frame[kMeshCoreMaxFrameBytes];
    const std::size_t length = chat->nextFrame(now, frame, sizeof(frame));
    if (length == 0U) return;
    if (radio_service.transmit(frame, length)) {
        ingest_own_transmission(frame, length);
    } else {
        record_runtime_event(RuntimeEventSeverity::Error, RuntimeEventType::Radio,
                             "MeshCore frame could not be sent");
    }
}

bool transmit_meshtastic(MeshtasticPort port, const char *text, std::uint32_t to_node,
                         const MeshtasticChannelSeal &seal) noexcept
{
    char short_name[8]{};
    char long_name[24]{};
    formatLocalMeshtasticShortName(short_name, sizeof(short_name));
    formatLocalMeshtasticLongName(long_name, sizeof(long_name));
    MeshtasticEncodeRequest request{};
    request.from_node = localMeshtasticNodeNum();
    request.to_node = to_node;
    request.packet_id = next_meshtastic_packet_id();
    request.port = port;
    request.text = text;
    request.short_name = short_name;
    request.long_name = long_name;
    // The header's channel hash names the preset in use. Stamping LongFast
    // while tuned to the Bay Area's MediumFast slot would make every stock
    // node in earshot drop us on arrival.
    request.channel_name = meshtasticDefaultChannelName(
        shell_active_profile().spreading_factor, shell_active_profile().bandwidth_hz);
    // A stored key replaces both halves of that: the body is sealed with it
    // instead of the published PSK, and the header hash is taken over the
    // key's name, because on a keyed channel the name IS the channel's name.
    // Which is why the naming screen says to type the channel's own name --
    // a key named anything else still seals correctly and still reaches
    // nobody, because every stock node drops the frame on the hash.
    if (seal.key != nullptr && seal.name != nullptr) {
        request.channel_key = seal.key;
        request.channel_name = seal.name;
    }
    // Seal it to the recipient when both halves exist: our identity, and a
    // key they published. Otherwise this stays a channel-key message that
    // everyone on the channel can read -- the honest fallback, and what the
    // whole mesh did before public keys existed. A message written in a keyed
    // channel's conversation is never redirected this way; the encoder refuses
    // it, so a channel the operator chose cannot be swapped for a person.
    if (pkc_identity_ready) {
        request.identity = &pkc_identity;
        const std::uint8_t *peer = peer_public_key_for(to_node);
        if (peer != nullptr) {
            request.peer_public_key = peer;
            request.extra_nonce = next_meshtastic_packet_id();
        }
    }
    // A direct text asks the peer's radio to confirm receipt; official
    // firmware answers a want-ack packet with a Routing acknowledgement, and
    // so do we. Broadcasts stay fire-and-forget like the rest of the channel.
    request.want_ack =
        port == MeshtasticPort::TextMessage && to_node != 0xffffffffU && to_node != 0U;
    if (port == MeshtasticPort::Position) {
        // Every position this deck sends passes through here, whoever asked
        // for it, so this is where the opt-in is enforced: no SHARE POSITION,
        // no plausible fix -> no packet. The encoder then refuses again on
        // its own if the precision is zero or the fix is not a place, so a
        // future caller that skips this block still cannot leak one.
        const ::lilyshark::SharedPosition shared = current_shared_position(millis());
        if (shared.source == ::lilyshark::SharedPositionSource::None) return false;
        request.latitude_degrees = shared.latitude_degrees;
        request.longitude_degrees = shared.longitude_degrees;
        request.position_precision_bits = shared.precision_bits;
    }
    if (!transmit_meshtastic_request(request)) return false;
    if (text != nullptr && text[0] != '\0') {
        std::snprintf(shell_notice, sizeof(shell_notice), "TX  %.40s", text);
        char event[80]{};
        std::snprintf(event, sizeof(event), "TX %s  %.44s", request.channel_name, text);
        record_runtime_event(RuntimeEventSeverity::Success, RuntimeEventType::Radio, event);
        chat_push("ME", text, true, to_node, nullptr,
                  request.want_ack ? request.packet_id : 0U, false, seal.name,
                  seal.fingerprint);
    }
    return true;
}

/// Send this deck's position now, on request, and record it with the beacon
/// so the schedule does not repeat it. Returns nullptr when it went out, or
/// the reason it did not: "sharing-off" (SHARE POSITION is off, the default),
/// "no-fix" (neither the GPS nor a phone offers a plausible position), or
/// "radio-error". Not paced -- an operator asked -- but never more precise
/// than the beacon, because it goes through the same transmit gate.
const char *transmit_shared_position(std::uint32_t now_ms) noexcept
{
    if (!app_settings.share_position) return "sharing-off";
    const ::lilyshark::SharedPosition shared = current_shared_position(now_ms);
    if (shared.source == ::lilyshark::SharedPositionSource::None) return "no-fix";
    if (!transmit_meshtastic(MeshtasticPort::Position, nullptr)) return "radio-error";
    ::lilyshark::notePositionBeaconSent(position_beacon, shared, now_ms);
    return nullptr;
}

/// Confirm a received want-ack packet the way official firmware does: an
/// empty Routing message whose request_id names the packet being confirmed.
///
/// With a seal, the acknowledgement goes out on the same keyed channel the
/// packet arrived on. The caller is responsible for having checked that the
/// seal really names that channel -- see the ingest path, which compares the
/// hash it would stamp against the hash the frame carried and stays silent
/// when they differ.
void transmit_meshtastic_ack(std::uint32_t to_node, std::uint32_t packet_id,
                             const MeshtasticChannelSeal &seal) noexcept
{
    MeshtasticEncodeRequest request{};
    request.from_node = localMeshtasticNodeNum();
    request.to_node = to_node;
    request.packet_id = next_meshtastic_packet_id();
    request.port = MeshtasticPort::Routing;
    request.request_id = packet_id;
    request.channel_name = meshtasticDefaultChannelName(
        shell_active_profile().spreading_factor, shell_active_profile().bandwidth_hz);
    if (seal.key != nullptr && seal.name != nullptr) {
        request.channel_key = seal.key;
        request.channel_name = seal.name;
    }
    (void)transmit_meshtastic_request(request);
}

#endif // LILYSHARK_DEVICE
