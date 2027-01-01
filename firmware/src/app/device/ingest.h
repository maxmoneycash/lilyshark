#pragma once

// A frame arrives: decode it, remember it, record it and report it.

#if defined(LILYSHARK_DEVICE)

#include "../chat/log.h"
#include "../chat/state.h"
#include "../chat/threads.h"
#include "../event_log.h"
#include "../screens/watch.h"
#include "../shell/capture_status.h"
#include "../shell/channel_keys.h"
#include "../state.h"
#include "link_output.h"

namespace {

/// True the first time a given node is heard. Someone arriving on the mesh is
/// the event an operator is waiting for, and it was only ever visible by
/// happening to be on the Nodes screen when it landed.
bool announce_new_node(std::uint32_t id, const char *name) noexcept
{
    if (id == 0U || id == 0xffffffffU || id == localMeshtasticNodeNum()) return false;
    for (std::size_t index = 0; index < announced_node_count; ++index) {
        if (announced_nodes[index] == id) return false;
    }
    if (announced_node_count < announced_nodes.size()) {
        announced_nodes[announced_node_count++] = id;
    } else {
        // Oldest out. Sixteen neighbours is far past what one channel carries.
        for (std::size_t index = 1; index < announced_nodes.size(); ++index) {
            announced_nodes[index - 1] = announced_nodes[index];
        }
        announced_nodes[announced_nodes.size() - 1] = id;
    }
    if (name != nullptr && name[0] != '\0') {
        std::snprintf(shell_notice, sizeof(shell_notice), "%s IS ON THE MESH", name);
    } else {
        std::snprintf(shell_notice, sizeof(shell_notice), "NODE !%08lx IS ON THE MESH",
                      static_cast<unsigned long>(id));
    }
    chat_notice_until_ms = millis() + 12000U;
    live_data_dirty = true;
    ::lilyshark::playNodeChime();
    record_runtime_event(RuntimeEventSeverity::Success, RuntimeEventType::System,
                         "New node heard");
    return true;
}

/// Tell the operator, once per finding and again if it becomes certain.
void report_identity_alert() noexcept
{
    const IdentityAlert *alert = identity_watch() == nullptr ? nullptr : identity_watch()->latest();
    if (alert == nullptr) return;
    char who[24]{};
    format_identity_node(who, sizeof(who), *alert);
    if(identityFindingInterrupts(*alert)) {
        std::snprintf(shell_notice, sizeof(shell_notice), "%s: %s  W TO SEE", who,
                      identityFindingTitle(alert->finding));
        chat_notice_until_ms = millis() + 20000U;
        live_data_dirty = true;
        ::lilyshark::playNodeChime();
    }
    char message[kRuntimeEventMessageCapacity]{};
    std::snprintf(message, sizeof(message), "%s: %s", who, identityFindingTitle(alert->finding));
    record_runtime_event(alert->weight == IdentityWeight::Alert ? RuntimeEventSeverity::Error
                                                                : RuntimeEventSeverity::Warning,
                         RuntimeEventType::Security, message);
    Serial.printf("Lilyshark watch: %s %s\n",
                  alert->weight == IdentityWeight::Alert ? "alert" : "check", message);
}

/// Announce a message. An unread badge on a screen the operator is not looking
/// at is not a notification; this banner shows wherever they are, and the next
/// screen build picks it up. Being on the right tab counts as looking; being on
/// the public tab while a keyed message lands does not, which is why the key is
/// part of the comparison.
void announce_chat_message(const char *from, std::uint32_t peer, const char *key_fp,
                           const char *event) noexcept
{
    const ChatPeer &viewing = chat_active_thread();
    if (chat_open && viewing.node == peer && std::strcmp(viewing.key_fp, key_fp) == 0) return;
    std::snprintf(shell_notice, sizeof(shell_notice), "NEW MESSAGE FROM %s", from);
    chat_notice_until_ms = millis() + 12000U;
    // A banner only works if someone is looking. In the field the deck is
    // usually in a pocket.
    ::lilyshark::playMessageChime();
    // Redraw regardless of which screen is up. Settings, Help and About are
    // neither time-driven nor covered by the live-data refresh, so without this
    // the alert would wait for the operator to touch something.
    live_data_dirty = true;
    record_runtime_event(RuntimeEventSeverity::Info, RuntimeEventType::System, event);
}

/// What the MeshCore side made of a frame, or of time passing.
void handle_meshcore_event(const ::lilyshark::MeshCoreEvent &event) noexcept
{
    using Kind = ::lilyshark::MeshCoreEventKind;
    // Traffic goes with the network it was heard on.
    if (event.kind == Kind::None || chat_network != ChatNetwork::MeshCore) return;
    char message[kRuntimeEventMessageCapacity]{};
    switch (event.kind) {
        case Kind::ContactNew:
            (void)announce_new_node(event.contact->id(), event.contact->name);
            chat_remember_peer(event.contact->id(), event.contact->name);
            break;
        case Kind::ContactUpdated:
            chat_remember_peer(event.contact->id(), event.contact->name);
            break;
        case Kind::DirectText:
            chat_remember_peer(event.contact->id(), event.contact->name);
            chat_push(event.contact->name, event.text, false, event.contact->id());
            announce_chat_message(event.contact->name, event.contact->id(), "",
                                  "MeshCore message received");
            break;
        case Kind::ChannelText: {
            char print[kChannelKeyFingerprintDigits + 1]{};
            const char *key_name = nullptr;
            if (event.channel_slot >= 0) {
                const std::size_t slot = static_cast<std::size_t>(event.channel_slot);
                key_name = channel_keys.name(slot);
                (void)channel_keys.fingerprint(slot, print, sizeof(print));
            }
            const char *from = event.sender[0] != '\0' ? event.sender : "UNKNOWN";
            chat_push(from, event.text, false, 0xffffffffU, nullptr, 0U, false, key_name, print);
            announce_chat_message(from, 0xffffffffU, print, "MeshCore channel message received");
            break;
        }
        case Kind::Delivered:
            (void)chat_mark_delivered(ChatNetwork::MeshCore, event.message_id);
            break;
        case Kind::Unconfirmed:
            std::snprintf(message, sizeof(message), "No receipt from %.31s after 3 tries",
                          event.contact != nullptr ? event.contact->name : "a removed contact");
            record_runtime_event(RuntimeEventSeverity::Warning, RuntimeEventType::Radio, message);
            break;
        case Kind::None: break;
    }
    live_data_dirty = true;
}

void ingest_meshcore_frame(const RawFrame &frame) noexcept
{
    if (meshcore_chat() == nullptr || !meshcore_identity_ready) return;
    const ::lilyshark::MeshCoreEvent event = meshcore_chat()->receive(
        frame.bytes, frame.captured_length, meshcore_identity(), &channel_keys, millis());
    if (event.contact != nullptr && frame.rf.hasField(RfFieldSnr) &&
        frame.rf.hasField(RfFieldRssi)) {
        meshcore_chat()->noteSignal(event.contact->id(), frame.rf.snr_db_x10,
                                    frame.rf.rssi_dbm_x10);
    }
    handle_meshcore_event(event);
}

void ingest_analyzer_frame(const RawFrame &frame, const RadioProfile &profile,
                           bool allow_capture) noexcept
{
    const bool synthetic = frame.rf.origin == FrameOrigin::Synthetic;
    const FrameRecord *previous_newest = newestMatchingFrame(
        capture_runtime.frames(), traffic_filter, 0U);
    const bool follow_newest = traffic_selected_sequence == 0 ||
                               (previous_newest != nullptr &&
                                traffic_selected_sequence == previous_newest->sequence);
    (void)capture_runtime.ingest(frame, profile);
    if(follow_newest) {
        const FrameRecord *newest_filtered = newestMatchingFrame(
            capture_runtime.frames(), traffic_filter, 0U);
        traffic_selected_sequence = newest_filtered == nullptr ? 0U
                                                                : newest_filtered->sequence;
    }
    const FrameRecord *stored = capture_runtime.frames().newest();
    if(stored != nullptr) (void)rolling_diagnostics.ingest(*stored);
    // Before anything below acts on what the frame claims: this is also where
    // a peer's key is learned, and where a second one is refused.
    if(stored != nullptr && identity_watch() != nullptr &&
       identity_watch()->observe(*stored, &channel_keys, localMeshtasticNodeNum())) {
        report_identity_alert();
    }
    // A message sealed to us alone arrives with a zero channel byte and a
    // body no channel key opens. If we hold the sender's public key, this is
    // the only place it can be read -- and once read it joins the same
    // pipeline as everything else, so being private changes who can see a
    // message, never how the deck treats it.
    bool pkc_opened = false;
    static std::uint8_t pkc_plain[256];
    std::size_t pkc_plain_length = 0;
    if(stored != nullptr && stored->decoded.protocol == ProtocolId::Meshtastic &&
       !stored->decoded.hasAttribute(AttributeDefaultKeyReadable) &&
       stored->raw.rf.direction != FrameDirection::Transmit &&
       stored->decoded.channel == 0U && pkc_identity_ready &&
       stored->decoded.destination == localMeshtasticNodeNum() &&
       stored->decoded.payload_length > ::lilyshark::kMeshtasticPkcOverhead) {
        const std::uint8_t *peer = peer_public_key_for(stored->decoded.source);
        if(peer != nullptr) {
            pkc_opened = ::lilyshark::meshtasticPkcDecryptDm(
                pkc_identity, peer, stored->decoded.source, stored->decoded.packet_id,
                stored->raw.bytes + stored->decoded.payload_offset,
                stored->decoded.payload_length, pkc_plain, sizeof(pkc_plain),
                &pkc_plain_length);
        }
    }
    // A channel the operator was given the key for joins the same pipeline as
    // the default channel: heard, decoded, chimed, chatted, acknowledged. What
    // does not join it is the anonymity of a public message -- `chat_key` is
    // carried to the chat line so the screen can say which key opened it.
    if(stored != nullptr && stored->decoded.protocol == ProtocolId::Meshtastic &&
       stored->raw.rf.direction != FrameDirection::Transmit) {
        MeshtasticPayload chat_payload{};
        MeshtasticKeyState chat_key{};
        const bool readable =
            pkc_opened
                ? ::lilyshark::parseMeshtasticData(pkc_plain, pkc_plain_length, chat_payload)
                : read_frame_payload(*stored, chat_payload, chat_key);
        if(readable) {
            const bool keyed = chat_key.source == MeshtasticKeySource::StoredKey;
            const char *chat_key_name = stored_key_name(chat_key);
            // Which conversation this belongs to, and -- separately -- whether
            // this deck can answer in it.
            //
            // The fingerprint is the thread's identity and is filled in for
            // any keyed frame, because a message that was read can always be
            // shown in the channel it was read on.
            //
            // The seal is stricter, and the strictness is the proof requested
            // of any keyed transmission: it is filled in only when the header
            // byte this deck WOULD stamp -- the XOR of the operator's name for
            // the key with the key itself -- equals the header byte the frame
            // actually carried. That equality is the only evidence available
            // on the air that the operator's name for this key is the name the
            // channel goes by. Without it a reply would be sealed correctly
            // and addressed to a channel hash nobody uses, which is a frame
            // that announces a keyholder and delivers nothing.
            char chat_key_fp[kChannelKeyFingerprintDigits + 1]{};
            MeshtasticChannelSeal reply_seal{};
            if (keyed) {
                (void)channel_keys.fingerprint(chat_key.slot, chat_key_fp,
                                               sizeof(chat_key_fp));
                const std::uint8_t *key = channel_keys.channelKeyBytes(chat_key.slot);
                const char *name = channel_keys.name(chat_key.slot);
                if (key != nullptr && name != nullptr &&
                    ::lilyshark::meshtasticChannelHash(name, key, kChannelKeySize) ==
                        stored->decoded.channel) {
                    reply_seal.key = key;
                    reply_seal.name = name;
                    reply_seal.fingerprint = chat_key_fp;
                }
            }
            char from[8]{};
            if(chat_payload.has_names && chat_payload.short_name[0] != '\0') {
                std::snprintf(from, sizeof(from), "%.7s", chat_payload.short_name);
            } else {
                std::snprintf(from, sizeof(from), "%04X",
                              static_cast<unsigned>(stored->decoded.source & 0xffffU));
            }
            // A node heard only under a borrowed key gets no direct-message
            // tab. A tab is a Send button, and this one would seal with the
            // default PSK: it would answer a private-channel node in public,
            // which is the exact mistake the keyed thread exists to prevent.
            // Their traffic is reachable in the channel's own conversation.
            if (chat_payload.has_names && !keyed &&
                stored->decoded.source != localMeshtasticNodeNum()) {
                chat_remember_peer(stored->decoded.source, chat_payload.short_name);
            }
            if (stored->raw.rf.direction != FrameDirection::Transmit) {
                const bool first_heard = announce_new_node(
                    stored->decoded.source,
                    chat_payload.has_names ? chat_payload.short_name : nullptr);
#if defined(ESP_PLATFORM)
                // The config dump told the phone who was here at connect
                // time; an arrival after that has to be delivered, or the
                // phone's node list is forever a photograph of one moment.
                // Never for a node learned through a stored key: the phone
                // API carries no channel field, so a private-channel node
                // would arrive on the phone indistinguishable from public
                // traffic. Until that API can say which key opened a frame,
                // withholding it is the only honest option.
                if (first_heard && chat_key.source != MeshtasticKeySource::StoredKey &&
                    tdeckBleStatus().connected) {
                    ApiNodeEntry entry{};
                    entry.num = stored->decoded.source;
                    if (chat_payload.has_names && chat_payload.short_name[0] != '\0') {
                        std::snprintf(entry.label, sizeof(entry.label), "%.8s",
                                      chat_payload.short_name);
                    } else {
                        std::snprintf(entry.label, sizeof(entry.label), "%08lX",
                                      static_cast<unsigned long>(stored->decoded.source));
                    }
                    entry.has_snr = true;
                    entry.snr_x10 = stored->raw.rf.snr_db_x10;
                    std::uint8_t ble_frame[192]{};
                    const std::size_t ble_length =
                        encodeApiNodeInfo(entry, ble_frame, sizeof(ble_frame));
                    if (ble_length > 0U) {
                        (void)queueBleFromRadio(ble_frame, ble_length);
                    }
                }
#else
                (void)first_heard;
#endif
            }
            // Delivery confirmations, both directions.
            //
            // Inbound: a Routing message addressed to us whose request_id
            // names a message we sent -- the peer's radio confirming receipt.
            // Marked on the chat line so the sender can see "did it arrive"
            // without asking, which in the field is the entire question.
            if (chat_payload.portnum ==
                    static_cast<std::uint16_t>(MeshtasticPort::Routing) &&
                chat_payload.has_request_id &&
                stored->decoded.destination == localMeshtasticNodeNum() &&
                stored->decoded.source != localMeshtasticNodeNum()) {
                (void)chat_mark_delivered(ChatNetwork::Meshtastic, chat_payload.request_id);
            }
            // Outbound: a want-ack packet addressed to us gets the Routing
            // acknowledgement official firmware would send, so a stock
            // Meshtastic sender -- or another Lilyshark -- sees delivered.
            // Only for frames that were really on some air (radio or the
            // net bridge), and never for our own or for Routing itself,
            // which would ack acks forever.
            // For a frame a stored key opened, the acknowledgement goes out
            // sealed under that same key, or it does not go out at all.
            //
            // A default-PSK ack would broadcast in the clear both that this
            // deck holds that channel's key and which packet it just read;
            // listening to a channel you were let into is not the same as
            // announcing it to everyone who is not in it. A keyed ack says
            // neither of those things to anyone outside the channel: the
            // request_id is inside the ciphertext, and the header byte is the
            // channel's own hash, which every member already stamps on every
            // frame they send.
            //
            // `reply_seal` is set only when that header byte was proven to
            // match the one this frame arrived carrying, so an ack that cannot
            // be addressed to the channel it answers is simply not sent -- the
            // withheld behaviour, kept for exactly the case that still cannot
            // be done honestly.
            if ((!keyed || reply_seal.key != nullptr) &&
                stored->decoded.hasAttribute(AttributeAcknowledgementRequested) &&
                stored->decoded.destination == localMeshtasticNodeNum() &&
                stored->decoded.source != localMeshtasticNodeNum() &&
                chat_payload.portnum !=
                    static_cast<std::uint16_t>(MeshtasticPort::Routing) &&
                stored->raw.rf.origin != FrameOrigin::Synthetic &&
                !app_settings.simulate_mode) {
                transmit_meshtastic_ack(stored->decoded.source,
                                        stored->decoded.packet_id, reply_seal);
            }
#if defined(ESP_PLATFORM)
            // A heard position goes to the paired phone as the same
            // POSITION_APP packet stock firmware would forward, which is what
            // lets the app's map place the node instead of staying empty.
            if (chat_payload.has_position &&
                chat_key.source != MeshtasticKeySource::StoredKey &&
                stored->decoded.source != localMeshtasticNodeNum() &&
                tdeckBleStatus().connected) {
                std::uint8_t ble_frame[128]{};
                const std::size_t ble_length = encodeApiPositionPacket(
                    stored->decoded.source, stored->decoded.packet_id,
                    static_cast<std::int32_t>(
                        std::llround(chat_payload.latitude_degrees * 1e7)),
                    static_cast<std::int32_t>(
                        std::llround(chat_payload.longitude_degrees * 1e7)),
                    stored->raw.rf.rssi_dbm_x10, stored->raw.rf.snr_db_x10,
                    ble_frame, sizeof(ble_frame));
                if (ble_length > 0U) (void)queueBleFromRadio(ble_frame, ble_length);
            }
#endif
            if (chat_payload.has_text) {
                const std::uint32_t dest = stored->decoded.destination;
                const bool broadcast = dest == 0xffffffffU;
                const bool to_us = dest == localMeshtasticNodeNum();
                const bool from_us = stored->decoded.source == localMeshtasticNodeNum();
                // A borrowed-key message used to be readable but not
                // answerable: transmit had no stored-key path, so anything
                // composed in reply would have gone out under the default PSK
                // -- publicly, to a conversation the operator believed was
                // private -- and keyed text was kept out of Chat entirely
                // rather than printed beside a Send button that would betray
                // it. That transmit path exists now, so keyed text comes back
                // into Chat, into a conversation of its own.
                //
                // Its own is the whole of the fix. The thread is identified by
                // the fingerprint of the key that opened the message, the tab
                // is titled with that key's name and drawn amber, and Send
                // seals with that same key. A keyed message therefore cannot
                // land in EVERYONE, and an EVERYONE message cannot land in a
                // keyed thread: the two differ in a field that is compared on
                // every line, in both directions.
                //
                // Keyed text stays on MESSAGES as well. That screen reads the
                // frame store directly, so nothing was taken away from it.
                //
                // The thread addresses the channel even when the frame was
                // addressed to this node alone. A channel key is shared by
                // everyone holding it, so a direct message sealed with one was
                // never private to its recipient -- offering a one-to-one
                // reply thread for it would draw a privacy the key does not
                // provide. The audience line above the log says so in words.
                if (!from_us && (broadcast || to_us)) {
                    const std::uint32_t peer =
                        (broadcast || keyed) ? 0xffffffffU : stored->decoded.source;
                    chat_push(from, chat_payload.text, false, peer, nullptr, 0U,
                              stored->raw.rf.origin == FrameOrigin::Net, chat_key_name,
                              keyed ? chat_key_fp : nullptr);
                    if (!keyed) chat_remember_peer(stored->decoded.source, from);
#if defined(ESP_PLATFORM)
                    // A paired phone holds this same conversation, so a text
                    // the deck hears is handed over as FromRadio{packet} and
                    // FromNum tells the app to come read it.
                    if (chat_key.source != MeshtasticKeySource::StoredKey &&
                        tdeckBleStatus().connected) {
                        std::uint8_t ble_frame[512]{};
                        const std::size_t ble_length = encodeApiTextPacket(
                            stored->decoded.source, dest, stored->decoded.packet_id,
                            chat_payload.text, stored->raw.rf.rssi_dbm_x10,
                            stored->raw.rf.snr_db_x10, ble_frame, sizeof(ble_frame));
                        if (ble_length > 0U) {
                            (void)queueBleFromRadio(ble_frame, ble_length);
                        }
                    }
#endif
                    announce_chat_message(from, peer, keyed ? chat_key_fp : "",
                                          "Meshtastic text received");
                }
            }
        }
    }
    if(stored != nullptr && stored->raw.rf.origin == FrameOrigin::Radio &&
       stored->raw.rf.direction != FrameDirection::Transmit &&
       stored->raw.rf.crc == CrcStatus::Valid && !stored->raw.wasTruncated() &&
       profile.protocol_hint == ProtocolId::MeshCore) {
        ingest_meshcore_frame(stored->raw);
    }
    if(stored != nullptr) emit_analyzer_heard_frame(*stored);
    if(!first_frame_event_recorded) {
        char message[80]{};
        std::snprintf(message, sizeof(message), "First %s%s frame  RSSI %.1f  SNR %.1f",
                      synthetic ? "simulated " : "",
                      protocol_abbreviation(profile.protocol_hint),
                      static_cast<double>(frame.rf.rssi_dbm_x10) / 10.0,
                      static_cast<double>(frame.rf.snr_db_x10) / 10.0);
        record_runtime_event(synthetic ? RuntimeEventSeverity::Warning
                                       : RuntimeEventSeverity::Success,
                             synthetic ? RuntimeEventType::System : RuntimeEventType::Radio,
                             message);
        first_frame_event_recorded = true;
    }
    if(survey_running && stored != nullptr) survey_accumulator.ingest(*stored);
    // A pointer frame is the off-grid story arriving in real time; it earns a
    // line in the event log the moment it lands, not just a detail-tab entry
    // the user has to dig for.
    if(stored != nullptr) {
        ShelbyPointer pointer{};
        if(decode_frame_shelby_pointer(*stored, pointer)) {
            char message[kRuntimeEventMessageCapacity]{};
            std::snprintf(message, sizeof(message),
                          "Shelby pointer: %lu B blob, commit 0x%02x%02x..%02x%02x",
                          static_cast<unsigned long>(pointer.size_bytes),
                          pointer.commitment[0], pointer.commitment[1],
                          pointer.commitment[30], pointer.commitment[31]);
            record_runtime_event(RuntimeEventSeverity::Success, RuntimeEventType::Radio, message);
            // Full coordinates over the link: enough for the analyzer to
            // resolve the blob from the storage network on its own.
            if(analyzer_link_active) {
                char owner_hex[2U * ShelbyPointer::kOwnerSize + 1U]{};
                char commit_hex[2U * ShelbyPointer::kCommitmentSize + 1U]{};
                for(unsigned index = 0; index < ShelbyPointer::kOwnerSize; ++index) {
                    std::snprintf(owner_hex + index * 2U, 3U, "%02x", pointer.owner[index]);
                }
                for(unsigned index = 0; index < ShelbyPointer::kCommitmentSize; ++index) {
                    std::snprintf(commit_hex + index * 2U, 3U, "%02x", pointer.commitment[index]);
                }
                emit_lsk_printf("LSK P {\"size\":%lu,\"expires\":%lu,\"owner\":\"0x%s\",\"commit\":\"0x%s\"}\n",
                              static_cast<unsigned long>(pointer.size_bytes),
                              static_cast<unsigned long>(pointer.expires_at_unix),
                              owner_hex, commit_hex);
            }
        }
    }
    if(allow_capture && native_capture_recording) {
        last_native_capture_result = stored != nullptr
            ? native_capture_writer.write(*stored)
            : LilysharkCaptureWriteResult::InvalidFrame;
        if(last_native_capture_result == LilysharkCaptureWriteResult::SinkError) {
            native_capture_recording = false;
            sd_io_error = true;
            // Read the cause before close(), which clears the sink's status.
            capture_storage_status = native_capture_sink.status();
            native_capture_sink.close();
            // The frame that hit the failure is the first one the file will
            // not contain. Counting it here is what keeps the tally equal to
            // the number of frames genuinely missing from the capture.
            count_unwritten_frame();
            char message[kRuntimeEventMessageCapacity]{};
            std::snprintf(message, sizeof(message), "LSCAP recording stopped: %s",
                          lilyshark::captureStorageStatusSentence(capture_storage_status));
            record_runtime_event(RuntimeEventSeverity::Error, RuntimeEventType::Capture, message);
        }
    } else if(allow_capture && app_settings.capture_enabled) {
        // Capture is switched on and no LSCAP file is taking frames. Every
        // frame from here is evidence the capture does not contain, and the
        // file cannot say so on its own: it ends at a clean record boundary
        // and reads back as a complete capture of a quiet band.
        count_unwritten_frame();
    }
    if(allow_capture && pcap_recording) {
        last_pcap_result = pcap_writer.write(frame);
        if(last_pcap_result == PcapWriteResult::SyntheticFrame &&
           !pcap_synthetic_warning_recorded) {
            record_runtime_event(native_capture_recording ? RuntimeEventSeverity::Info
                                                          : RuntimeEventSeverity::Error,
                                 RuntimeEventType::Capture,
                                 native_capture_recording
                                     ? "PCAP excludes simulated frames; marked LSCAP remains complete"
                                     : "PCAP excludes simulated frames; no native capture is active");
            pcap_synthetic_warning_recorded = true;
        } else if(last_pcap_result == PcapWriteResult::InvalidBandwidth &&
           !pcap_bandwidth_warning_recorded) {
            record_runtime_event(native_capture_recording ? RuntimeEventSeverity::Warning
                                                          : RuntimeEventSeverity::Error,
                                 RuntimeEventType::Capture,
                                 native_capture_recording
                                     ? "PCAP skipped this bandwidth; native LSCAP remains complete"
                                     : "PCAP skipped this bandwidth; no native capture is active");
            pcap_bandwidth_warning_recorded = true;
        } else if(last_pcap_result == PcapWriteResult::Ok) {
            pcap_bandwidth_warning_recorded = false;
            pcap_synthetic_warning_recorded = false;
        }
        if(last_pcap_result == PcapWriteResult::SinkError) {
            pcap_recording = false;
            sd_io_error = true;
            pcap_sink.close();
            record_runtime_event(RuntimeEventSeverity::Error, RuntimeEventType::Capture,
                                 "PCAP write failed; recording stopped");
        }
    }
    live_data_dirty = true;
    update_live_radio_label();
}

void on_radio_frame(const RawFrame &frame, const RadioProfile &profile, void *) noexcept
{
    if(app_settings.simulate_mode) return;
    ingest_analyzer_frame(frame, profile, true);
}

void reset_analysis_for_source_change() noexcept
{
    capture_runtime.frames().clear();
    rolling_diagnostics.reset();
    survey_accumulator.reset();
    survey_running = false;
    survey_has_result = false;
    survey_elapsed_ms = 0U;
    survey_last_accounted_ms = 0U;
    traffic_selected_sequence = 0U;
    packet_detail_sequence = 0U;
    packet_detail_byte_offset = 0U;
    packet_detail_tab = 0U;
    node_selection_valid = false;
    node_detail_selection_valid = false;
    first_frame_event_recorded = false;
    live_data_dirty = true;
}

void apply_simulate_mode_runtime(bool enabled) noexcept
{
    const RadioProfile profile = radio_service.activeProfile();
    simulate_source.reset();
    reset_analysis_for_source_change();
    if(capture_session_active()) stop_capture_session();

    bool radio_ready = radio_service.status().receiving;
    if(enabled) {
        radio_service.stop();
        radio_service.clearSpectrumResult();
        radio_ready = true;
    } else {
        radio_ready = radio_service.begin(profile, on_radio_frame, nullptr);
    }

    const bool capture_requested = app_settings.capture_enabled;
    const bool capture_ready = !capture_requested ||
        (start_capture_session() && (!enabled || native_capture_recording));
    const char *capture_event = !capture_requested
        ? (enabled ? "Simulate mode active; capture remains off"
                   : "Simulate mode off; capture remains off")
        : (enabled
               ? (capture_ready
                      ? "Synthetic LSCAP started; PCAP excludes simulated frames"
                      : "Simulate mode active, but synthetic LSCAP could not start")
               : (capture_ready
                      ? "Radio-only capture restored after Simulate mode"
                      : "Simulate mode off, but capture could not restart"));
    record_runtime_event(capture_ready ? RuntimeEventSeverity::Info
                                       : RuntimeEventSeverity::Error,
                         RuntimeEventType::Capture, capture_event);
    if(!enabled && !radio_ready) {
        record_runtime_event(RuntimeEventSeverity::Warning, RuntimeEventType::Radio,
                             "Simulate mode off; SX1262 receive is recovering");
    }
    observed_radio_initialized = radio_service.status().initialized;
    observed_radio_receiving = radio_service.status().receiving;
    update_live_radio_label();
    if (!enabled) announce_local_mesh_identity();
}

bool update_live_hardware_labels() noexcept
{
    const HardwareStatusSnapshot &status = hardware_status.snapshot();
    const bool changed = std::strcmp(live_battery_label, status.battery_label) != 0 ||
                         std::strcmp(live_gps_label, status.gps_label) != 0;
    std::snprintf(live_battery_label, sizeof(live_battery_label), "%s", status.battery_label);
    std::snprintf(live_gps_label, sizeof(live_gps_label), "%s", status.gps_label);
    return changed;
}

} // namespace

#endif // LILYSHARK_DEVICE
