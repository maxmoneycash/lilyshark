#pragma once

// What the deck reports over USB and Bluetooth.

#if defined(LILYSHARK_DEVICE)

#include "../state.h"

namespace {

void take_device_screenshot() noexcept;
void set_backlight(uint8_t value);
bool set_keyboard_brightness(uint8_t value);
bool start_capture_session() noexcept;
void stop_capture_session() noexcept;

const char *protocol_abbreviation(ProtocolId protocol) noexcept
{
    switch(protocol) {
        case ProtocolId::Meshtastic: return "MT";
        case ProtocolId::MeshCore: return "MC";
        case ProtocolId::Reticulum: return "RN";
        case ProtocolId::Custom: return "CU";
        case ProtocolId::Unknown: default: return "RF";
    }
}

bool update_live_radio_label() noexcept
{
    char next_label[sizeof(live_radio_label)]{};
    const RadioStatus &status = radio_service.status();
    if(app_settings.simulate_mode) {
        std::snprintf(next_label, sizeof(next_label), "SIM %lu",
                      static_cast<unsigned long>(simulate_source.emitted()));
    } else if(!status.initialized) {
        std::snprintf(next_label, sizeof(next_label), "RF ERR %d", status.last_error);
    } else if(!status.receiving) {
        std::snprintf(next_label, sizeof(next_label), "RX STOP %d", status.last_error);
    } else {
        std::snprintf(next_label, sizeof(next_label), "%s %lu",
                      protocol_abbreviation(radio_service.activeProfile().protocol_hint),
                      static_cast<unsigned long>(status.received_frames));
    }
    const bool changed = std::strcmp(live_radio_label, next_label) != 0;
    std::snprintf(live_radio_label, sizeof(live_radio_label), "%s", next_label);
    return changed;
}

/// Calendar date from a Unix timestamp (civil-from-days), for lease expiries.
/// The device has no timezone; UTC is the only honest rendering.
void format_unix_date(std::uint32_t unix_seconds, char *out, std::size_t capacity) noexcept
{
    const std::int64_t z = static_cast<std::int64_t>(unix_seconds / 86400U) + 719468;
    const std::int64_t era = (z >= 0 ? z : z - 146096) / 146097;
    const std::uint64_t doe = static_cast<std::uint64_t>(z - era * 146097);
    const std::uint64_t yoe = (doe - doe / 1460 + doe / 36524 - doe / 146096) / 365;
    const std::int64_t y = static_cast<std::int64_t>(yoe) + era * 400;
    const std::uint64_t doy = doe - (365 * yoe + yoe / 4 - yoe / 100);
    const std::uint64_t mp = (5 * doy + 2) / 153;
    const std::uint64_t d = doy - (153 * mp + 2) / 5 + 1;
    const std::uint64_t m = mp < 10 ? mp + 3 : mp - 9;
    std::snprintf(out, capacity, "%04lld-%02llu-%02llu",
                  static_cast<long long>(y + (m <= 2 ? 1 : 0)),
                  static_cast<unsigned long long>(m), static_cast<unsigned long long>(d));
}

/// Decode the Shelby pointer riding inside a stored frame, wherever the
/// enclosing protocol put it. False when the frame carries none.
bool decode_frame_shelby_pointer(const FrameRecord &record, ShelbyPointer &out) noexcept
{
    if(!record.decoded.hasAttribute(AttributeShelbyPointer)) return false;
    const std::size_t offset = findShelbyPointer(record.raw.bytes, record.raw.captured_length);
    if(offset >= record.raw.captured_length) return false;
    return decodeShelbyPointer(record.raw.bytes + offset, record.raw.captured_length - offset,
                               out) == ShelbyPointerResult::Ok;
}

void json_copy_ascii(char *out, std::size_t cap, const char *in) noexcept
{
    if (cap == 0) return;
    std::size_t o = 0;
    for (std::size_t i = 0; in[i] != '\0' && o + 1U < cap; ++i) {
        const char c = in[i];
        if (c == '"' || c == '\\' || static_cast<unsigned char>(c) < 0x20U) continue;
        out[o++] = c;
    }
    out[o] = '\0';
}

void emit_lsk_print(const char *str) noexcept
{
    if (str == nullptr) return;
    Serial.print(str);
#if defined(ESP_PLATFORM)
    if (analyzer_ble_link_active) {
        (void)::lilyshark::queueLskBleTx(str);
    }
#endif
}

void emit_lsk_println(const char *str) noexcept
{
    if (str == nullptr) return;
    Serial.println(str);
#if defined(ESP_PLATFORM)
    if (analyzer_ble_link_active) {
        (void)::lilyshark::queueLskBleTx(str);
        (void)::lilyshark::queueLskBleTx("\n");
    }
#endif
}

void emit_lsk_printf(const char *fmt, ...) noexcept
{
    if (fmt == nullptr) return;
    char buf[1024];
    va_list args;
    va_start(args, fmt);
    const int len = std::vsnprintf(buf, sizeof(buf), fmt, args);
    va_end(args);
    if (len > 0) {
        Serial.print(buf);
#if defined(ESP_PLATFORM)
        if (analyzer_ble_link_active) {
            const std::size_t written = static_cast<std::size_t>(len) < sizeof(buf)
                ? static_cast<std::size_t>(len) : sizeof(buf) - 1U;
            (void)::lilyshark::queueLskBleTx(reinterpret_cast<const std::uint8_t *>(buf), written);
        }
#endif
    }
}

void emit_analyzer_heard_frame(const FrameRecord &record) noexcept
{
    if (!analyzer_link_active) return;
    if (!contributesToNodeSummary(record)) {
        // Say WHY, so a quiet analyzer can be told apart from a quiet band.
        if (record.raw.rf.crc == CrcStatus::Invalid) {
            ++heard_but_unreported.crc_failed;
        } else if (record.decoded.state == DecodeState::Malformed) {
            ++heard_but_unreported.malformed;
        } else {
            ++heard_but_unreported.no_source;
        }
        return;
    }
    const DecodedPacket &packet = record.decoded;
    char text[88]{};
    char long_name[40]{};
    char short_name[8]{};
    bool have_pos = false;
    double lat = 0.0;
    double lon = 0.0;
    // Deliberately the default key alone, not the operator's stored keys. The
    // link's JSON has no field for which key opened a payload, so a borrowed
    // key's plaintext sent down it would arrive at lilyshark.com looking
    // exactly like traffic anybody within earshot could read -- the one thing
    // this whole feature exists to prevent. The raw frame still goes over the
    // link in "hex", so nothing is being hidden from the analyzer; it simply
    // does not get a decode it cannot label.
    if (packet.protocol == ProtocolId::Meshtastic &&
        packet.hasAttribute(AttributeDefaultKeyReadable) && packet.payload_length > 0U &&
        record.raw.captured_length >=
            static_cast<std::uint16_t>(packet.payload_offset + packet.payload_length)) {
        MeshtasticPayload payload{};
        if (readMeshtasticPayload(record.raw.bytes + packet.payload_offset, packet.payload_length,
                                  packet.source, packet.packet_id, payload)) {
            if (payload.has_text) json_copy_ascii(text, sizeof(text), payload.text);
            if (payload.has_names) {
                json_copy_ascii(long_name, sizeof(long_name), payload.long_name);
                json_copy_ascii(short_name, sizeof(short_name), payload.short_name);
            }
            if (payload.has_position) {
                have_pos = true;
                lat = payload.latitude_degrees;
                lon = payload.longitude_degrees;
            }
        }
    }
    const int hops = packet.hasField(FieldHopStart) && packet.hop_start >= packet.hop_limit
                         ? static_cast<int>(packet.hop_start - packet.hop_limit)
                         : -1;
    emit_lsk_printf(
        "LSK F {\"src\":%lu,\"dst\":%lu,\"proto\":\"%s\",\"port\":%u,\"hops\":%d,"
        "\"rssi_x10\":%d,\"snr_x10\":%d,\"kind\":\"%s\",\"sim\":%s",
        static_cast<unsigned long>(packet.source), static_cast<unsigned long>(packet.destination),
        protocolName(packet.protocol), static_cast<unsigned>(packet.application_port), hops,
        static_cast<int>(record.raw.rf.rssi_dbm_x10), static_cast<int>(record.raw.rf.snr_db_x10),
        packetKindLabel(packet),
        record.raw.rf.origin == FrameOrigin::Synthetic ? "true" : "false");
    if (have_pos) emit_lsk_printf(",\"lat\":%.6f,\"lon\":%.6f", lat, lon);
    if (long_name[0] != '\0') emit_lsk_printf(",\"name\":\"%s\"", long_name);
    if (short_name[0] != '\0') emit_lsk_printf(",\"short\":\"%s\"", short_name);
    if (text[0] != '\0') emit_lsk_printf(",\"text\":\"%s\"", text);
    // Everything a faithful .lscap record needs, so the analyzer can rebuild a
    // capture from the link rather than from a summary. Without the payload and
    // these measurements a browser-side capture would be a decoded listing
    // wearing a capture format's name.
    const RfMetadata &lsk_rf = record.raw.rf;
    emit_lsk_printf(",\"seq\":%lu,\"ts\":%llu,\"pf\":%lu,\"freq\":%lu,\"bw\":%lu"
                  ",\"br\":%lu,\"fdev\":%lu,\"air\":%lu,\"ferr\":%ld"
                  ",\"pre\":%u,\"sync\":%u,\"prof\":%u,\"rstat\":%d,\"txp\":%d"
                  ",\"sf\":%u,\"cr\":%u,\"ch\":%u,\"ridx\":%u"
                  ",\"mod\":%u,\"dir\":%u,\"crc\":%u,\"mflags\":%u,\"olen\":%u",
                  static_cast<unsigned long>(record.sequence),
                  static_cast<unsigned long long>(lsk_rf.timestamp_us),
                  static_cast<unsigned long>(lsk_rf.present_fields),
                  static_cast<unsigned long>(lsk_rf.center_frequency_hz),
                  static_cast<unsigned long>(lsk_rf.bandwidth_hz),
                  static_cast<unsigned long>(lsk_rf.bit_rate_bps),
                  static_cast<unsigned long>(lsk_rf.frequency_deviation_hz),
                  static_cast<unsigned long>(lsk_rf.airtime_us),
                  static_cast<long>(lsk_rf.frequency_error_hz),
                  static_cast<unsigned>(lsk_rf.preamble_symbols),
                  static_cast<unsigned>(lsk_rf.sync_word),
                  static_cast<unsigned>(lsk_rf.profile_id),
                  static_cast<int>(lsk_rf.radio_status),
                  static_cast<int>(lsk_rf.tx_power_dbm),
                  static_cast<unsigned>(lsk_rf.spreading_factor),
                  static_cast<unsigned>(lsk_rf.coding_rate_denominator),
                  static_cast<unsigned>(lsk_rf.channel_index),
                  static_cast<unsigned>(lsk_rf.radio_index),
                  static_cast<unsigned>(lsk_rf.modulation),
                  static_cast<unsigned>(lsk_rf.direction),
                  static_cast<unsigned>(lsk_rf.crc),
                  static_cast<unsigned>((lsk_rf.implicit_header ? 1U : 0U) |
                                        (lsk_rf.inverted_iq ? 2U : 0U) |
                                        (lsk_rf.origin == FrameOrigin::Synthetic ? 4U : 0U) |
                                        (lsk_rf.origin == FrameOrigin::Net ? 8U : 0U)),
                  static_cast<unsigned>(record.raw.original_length));
    emit_lsk_print(",\"hex\":\"");
    for (std::uint16_t i = 0; i < record.raw.captured_length; ++i) {
        emit_lsk_printf("%02x", record.raw.bytes[i]);
    }
    emit_lsk_print("\"");
    emit_lsk_println("}");
}

} // namespace

#endif // LILYSHARK_DEVICE
