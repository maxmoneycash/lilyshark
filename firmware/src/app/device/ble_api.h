#pragma once

// The Meshtastic phone API over Bluetooth.

#if defined(LILYSHARK_DEVICE)

#include "../event_log.h"
#include "../nodes.h"
#include "../radio_labels.h"
#include "../shell/channel_keys.h"
#include "../state.h"
#include "link_commands.h"
#include "mesh_transmit.h"

#if defined(ESP_PLATFORM)
// The config-dump position survives across loop passes because the BLE queue
// is eight messages deep and the dump can be longer; encodeApiConfigMessage
// is a pure function of the index, so stalling on a full queue costs nothing.
bool ble_config_active = false;
std::size_t ble_config_index = 0;
std::uint32_t ble_config_id = 0;

ApiNodeEntry api_self_node() noexcept
{
    ApiNodeEntry node{};
    node.num = localMeshtasticNodeNum();
    formatLocalMeshtasticShortName(node.label, sizeof(node.label));
    node.is_self = true;
    const GpsStatus &gps = hardware_status.snapshot().gps;
    if (app_settings.gps_enabled && gps.state == GpsState::Fix && gps.position_valid) {
        node.has_position = true;
        node.latitude_i = static_cast<std::int32_t>(std::llround(gps.latitude_degrees * 1e7));
        node.longitude_i = static_cast<std::int32_t>(std::llround(gps.longitude_degrees * 1e7));
    }
    return node;
}

void service_ble_api() noexcept
{
    if (::lilyshark::takeLskBleDisconnect()) {
        analyzer_ble_link_active = false;
        analyzer_link_active = analyzer_usb_link_active;
    }
    // Web analyzer BLE command dispatch and TX draining.
    char ble_lsk_command[256];
    while (::lilyshark::takeLskBleCommand(ble_lsk_command, sizeof(ble_lsk_command))) {
        handle_analyzer_link_command(ble_lsk_command, true);
    }
    ::lilyshark::serviceLskBleTx();

    // A phone connecting is an event on par with a node appearing, and it
    // was invisible: the deck paired silently and the operator learned it
    // only from the phone's side of the conversation.
    static bool phone_was_connected = false;
    static ApiNodeEntry last_reported_self_position{};
    static std::uint32_t self_position_due_ms = 0U;
    const bool phone_connected = tdeckBleStatus().connected;
    if (phone_connected != phone_was_connected) {
        phone_was_connected = phone_connected;
        last_reported_self_position = ApiNodeEntry{};
        self_position_due_ms = millis();
        std::snprintf(shell_notice, sizeof(shell_notice),
                      phone_connected ? "PHONE CONNECTED OVER BLUETOOTH"
                                      : "PHONE DISCONNECTED");
        chat_notice_until_ms = millis() + 12000U;
        if (phone_connected) ::lilyshark::playNodeChime();
        record_runtime_event(RuntimeEventSeverity::Success, RuntimeEventType::System,
                             phone_connected ? "Phone connected over Bluetooth"
                                             : "Phone disconnected");
    }

    // Tell the phone how the deck is doing, on a slow cadence.
    //
    // A phone in a pocket cannot see a radio in a bag, and "is it about to
    // die" is the question an operator asks most often about hardware they
    // cannot look at. Every five minutes: often enough to catch a battery
    // falling, rare enough that it costs nothing next to the BLE link's
    // ordinary traffic. This never touches the air -- it is a fact about this
    // deck told to the phone holding it, not a packet for the mesh.
    constexpr std::uint32_t kBleTelemetryPeriodMs = 300000U;
    static std::uint32_t ble_telemetry_due_ms = 0U;
    if (phone_connected &&
        static_cast<std::int32_t>(millis() - ble_telemetry_due_ms) >= 0) {
        ble_telemetry_due_ms = millis() + kBleTelemetryPeriodMs;
        const HardwareStatusSnapshot &snapshot = hardware_status.snapshot();
        ApiDeviceMetrics metrics{};
        if (snapshot.battery.present) {
            metrics.has_battery = true;
            metrics.battery_level = snapshot.battery.approximate_percent;
            metrics.has_voltage = true;
            metrics.voltage = static_cast<float>(snapshot.battery.voltage_millivolts) / 1000.0f;
        }
        metrics.has_uptime = true;
        metrics.uptime_seconds = static_cast<std::uint32_t>(millis() / 1000U);
        std::uint8_t telemetry_frame[128]{};
        const std::size_t telemetry_length = encodeApiDeviceTelemetry(
            next_meshtastic_packet_id(), metrics, telemetry_frame,
            sizeof(telemetry_frame));
        if (telemetry_length > 0U) (void)queueBleFromRadio(telemetry_frame, telemetry_length);
    }

    std::uint8_t buffer[512]{};
    std::size_t length = 0;
    while ((length = takeBleToRadio(buffer, sizeof(buffer))) > 0U) {
        ApiToRadio message{};
        if (!parseApiToRadio(buffer, length, message)) continue;
        if (message.kind == ApiToRadio::Kind::WantConfig) {
            ble_config_active = true;
            ble_config_index = 0;
            ble_config_id = message.want_config_id;
        } else if (message.kind == ApiToRadio::Kind::Position) {
            // Recorded, not acted on immediately: whether it is USED depends
            // on whether the deck's own GPS has anything better, and that is
            // decided at the moment of transmitting, not here.
            const bool first = !phone_fix.valid;
            phone_fix.valid = true;
            phone_fix.latitude_degrees = static_cast<double>(message.latitude_i) / 1e7;
            phone_fix.longitude_degrees = static_cast<double>(message.longitude_i) / 1e7;
            phone_fix.received_ms = millis();
            if (first) {
                record_runtime_event(RuntimeEventSeverity::Info, RuntimeEventType::System,
                                     "Phone shared its GPS position");
            }
        } else if (message.kind == ApiToRadio::Kind::Text) {
            // The phone is a second keyboard for the same radio: the message
            // goes on the air, into the deck's own chat log, and earns
            // DELIVERED the same way a message typed on this keyboard does.
            //
            // It also picks the channel. An index the deck cannot resolve is
            // REFUSED rather than sent on the default: a message the operator
            // meant for a keyed channel must never go out in the clear
            // because the key was removed since they chose it.
            MeshtasticChannelSeal seal{};
            char seal_fingerprint[kChannelKeyFingerprintDigits + 1]{};
            const bool have_channel = channel_seal_for_api_index(
                message.channel, seal, seal_fingerprint, sizeof(seal_fingerprint));
            const bool sent =
                have_channel && transmit_meshtastic(MeshtasticPort::TextMessage,
                                                    message.text, message.to_node, seal);
            // WHY it failed, not merely that it did.
            //
            // Every failure used to be reported as 4, NO_INTERFACE, which
            // means "there is no radio". The app could only say "not
            // delivered", so a message refused because the operator picked a
            // channel this deck no longer holds a key for looked exactly like
            // a dead radio -- and the one thing an operator could actually do
            // about it was invisible.
            //
            // These are Meshtastic's own Routing.Error values, so a stock
            // client shows the right words without knowing anything about us.
            const std::uint32_t routing_error = apiTextRoutingError(
                sent, have_channel, app_settings.simulate_mode,
                radio_service.status().initialized, std::strlen(message.text),
                radio_service.activeProfile().protocol_hint == ProtocolId::Meshtastic);
            if (!sent) {
                char why[96]{};
                std::snprintf(why, sizeof(why), "TX refused (routing %lu): %.40s",
                              static_cast<unsigned long>(routing_error), message.text);
                record_runtime_event(RuntimeEventSeverity::Warning,
                                     RuntimeEventType::Radio, why);
            }
            // The app shows "Sending..." until a Routing result names its
            // packet id; the radio, not the phone, decides when a message has
            // left. 4 is NO_INTERFACE -- the radio refused or is not there.
            if (message.packet_id != 0U) {
                std::uint8_t ack_frame[96]{};
                const std::size_t ack_length = encodeApiRoutingAck(
                    localMeshtasticNodeNum(), message.packet_id,
                    routing_error, ack_frame, sizeof(ack_frame));
                if (ack_length > 0U) (void)queueBleFromRadio(ack_frame, ack_length);
            }
        }
    }
    if (!ble_config_active) {
        // GPS often locks after pairing. Tell the paired phone when our own
        // measured position changes, instead of leaving its map at the config
        // dump's missing/old position. This is a local BLE NodeInfo, never a
        // LoRa transmit. It carries no invented receive signal or timestamp.
        const auto now_ms = static_cast<std::uint32_t>(millis());
        if (phone_connected && static_cast<std::int32_t>(now_ms - self_position_due_ms) >= 0) {
            self_position_due_ms = now_ms + 5000U;
            const ApiNodeEntry current = api_self_node();
            if (apiSelfPositionNeedsReport(current, last_reported_self_position)) {
                std::uint8_t position_frame[128]{};
                const std::size_t position_length = encodeApiNodeInfo(
                    current, position_frame, sizeof(position_frame));
                if (position_length > 0U && queueBleFromRadio(position_frame, position_length)) {
                    last_reported_self_position = current;
                }
            } else if (!current.has_position) {
                // An absent NodeInfo.position does not revoke a prior fix.
                // Keep the phone's last reported position, but re-report on
                // reacquisition even when the coordinates have not moved.
                last_reported_self_position.has_position = false;
            }
        }
        return;
    }

    std::array<LiveNodeSummary, 8> heard{};
    const std::size_t heard_count = collect_live_nodes(heard);
    ApiNodeEntry nodes[9]{};
    std::size_t node_count = 0;
    nodes[node_count] = api_self_node();
    ++node_count;
    for (std::size_t index = 0; index < heard_count && node_count < 9U; ++index) {
        const LiveNodeSummary &summary = heard[index];
        // The phone speaks Meshtastic; nodes heard on other protocols would
        // be nonsense entries in its node list.
        if (summary.protocol != ProtocolId::Meshtastic) continue;
        if (summary.id == localMeshtasticNodeNum()) continue;
        ApiNodeEntry &entry = nodes[node_count++];
        entry.num = summary.id;
        std::snprintf(entry.label, sizeof(entry.label), "%s", summary.label);
        entry.has_snr = summary.frames > 0U;
        entry.snr_x10 = summary.latest_snr_x10;
        if (summary.has_position) {
            entry.has_position = true;
            entry.latitude_i = static_cast<std::int32_t>(
                std::llround(summary.latitude_degrees * 1e7));
            entry.longitude_i = static_cast<std::int32_t>(
                std::llround(summary.longitude_degrees * 1e7));
        }
    }

    // The channels the phone may send on, in the order channel_seal_for_api_index
    // resolves them: the primary first, then this deck's stored keys by slot.
    // Names only -- the keys stay on the deck and the deck does the sealing.
    std::array<ApiChannelEntry, kChannelKeyCapacity + 1U> api_channels{};
    std::size_t api_channel_count = 1U;
    std::snprintf(api_channels[0].name, sizeof(api_channels[0].name), "%s",
                  meshtasticDefaultChannelName(shell_active_profile().spreading_factor,
                                               shell_active_profile().bandwidth_hz));
    api_channels[0].is_default = true;
    for (std::size_t slot = 0; slot < channel_keys.size() &&
                               api_channel_count < api_channels.size(); ++slot) {
        const char *name = channel_keys.name(slot);
        if (name == nullptr || name[0] == '\0') continue;
        std::snprintf(api_channels[api_channel_count].name,
                      sizeof(api_channels[api_channel_count].name), "%s", name);
        ++api_channel_count;
    }

    std::uint8_t frame[512]{};
    while (ble_config_active) {
        // The version gates app features, so the leading 2.6.0 keeps a stock
        // app from refusing us; the suffix is what this firmware really is.
        const std::size_t frame_length = encodeApiConfigMessage(
            radio_service.activeProfile(),
            !app_settings.simulate_mode && radio_service.status().initialized,
            ble_config_index, ble_config_id, "2.6.0-lilyshark.8", nodes, node_count,
            api_channels.data(), api_channel_count, frame, sizeof(frame));
        if (frame_length == 0U) {
            ble_config_active = false;
            break;
        }
        if (!queueBleFromRadio(frame, frame_length)) break;
        ++ble_config_index;
    }
}
#endif

#endif // LILYSHARK_DEVICE
