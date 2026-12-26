#pragma once

// One frame, five ways: packet, RF, decoded fields, hex and raw bytes.

#include "../drawing.h"
#include "../nodes.h"
#include "../simulator/traffic.h"
#include "../state.h"

namespace {

constexpr std::array<const char *, 5> packet_detail_tabs = {{"PKT", "RF", "DEC", "HEX", "RAW"}};

void add_packet_detail_tabs(lv_obj_t *parent)
{
    theme::rect(parent, 0, 22, 38, 180, theme::surface());
    theme::rule_line(parent, 37, 22, 1, 180);
    for(std::size_t index = 0; index < packet_detail_tabs.size(); ++index) {
        const lv_coord_t y = 29 + static_cast<lv_coord_t>(index) * 37;
        if(index == packet_detail_tab) {
            theme::rect(parent, 1, y - 2, 35, 25, lv_color_hex(0x0C1A18));
            theme::rect(parent, 1, y - 2, 3, 25, theme::pink());
        }
        put_label(parent, packet_detail_tabs[index], 8, y + 4,
                  index == packet_detail_tab ? theme::pink() : theme::text_muted(),
                  &font_pixel_6x8);
    }
}

std::uint32_t packet_fingerprint(const std::uint8_t *bytes, std::size_t length) noexcept
{
    std::uint32_t hash = 2166136261U;
    for(std::size_t index = 0; index < length; ++index) {
        hash ^= bytes[index];
        hash *= 16777619U;
    }
    return hash;
}

void build_packet_detail(lv_obj_t * parent)
{
#if defined(LILYSHARK_DEVICE)
    {
    add_status_bar(parent, "PACKET");
    if(packet_detail_sequence == 0) select_current_frame_for_detail();
    const FrameRecord *record = find_live_frame(packet_detail_sequence);
    if(record == nullptr) {
        if(capture_runtime.frames().empty()) {
            put_label(parent, "NO CAPTURED FRAME", 16, 90,
                      theme::pink(), &font_pixel_6x8);
            put_label(parent, "OPEN TRAFFIC AND WAIT FOR RADIO ACTIVITY", 16, 112,
                      theme::text_muted(), &font_pixel_6x8);
        } else {
            put_label(parent, "SELECTED FRAME EXPIRED", 16, 90,
                      theme::fault(), &font_pixel_6x8);
            put_label(parent, "IT LEFT THE 64-FRAME CAPTURE BUFFER", 16, 112,
                      theme::text_muted(), &font_pixel_6x8);

        }
        draw_back_strip(parent);
        return;
    }

    add_packet_detail_tabs(parent);

    // Read the payload once for the whole screen, under the default key and
    // then under the operator's keys.
    MeshtasticPayload readable{};
    MeshtasticKeyState key_state{};
    const bool has_readable = read_frame_payload(*record, readable, key_state);
    const bool opened_by_stored_key = key_state.source == MeshtasticKeySource::StoredKey;
    // The decoder library only ever tries the published default key, so a
    // frame one of the operator's own keys opened still arrives from it marked
    // OPAQUE / HEADER. Printing that above the message this screen is about to
    // show would be the wrong kind of honest, so the labels state what the
    // deck as a whole made of the frame and the key line below names what did
    // it. A frame the default key opened is untouched, so it renders exactly
    // as it always has.
    DecodedPacket shown = record->decoded;
    if(opened_by_stored_key) {
        shown.kind = PacketKind::Data;
        shown.state = DecodeState::PayloadDecoded;
        shown.application_port = readable.portnum;
    }

    char source[12]{};
    char destination[12]{};
    char line[72]{};
    format_node(source, sizeof(source), record->decoded, FieldSource);
    format_node(destination, sizeof(destination), record->decoded, FieldDestination);
    put_label(parent, "SRC", 49, 29, theme::pink(), &font_pixel_6x8);
    put_label(parent, source, 73, 29, theme::text(), &font_pixel_6x8);
    put_label(parent, "DST", 161, 29, theme::pink(), &font_pixel_6x8);
    put_label(parent, destination, 185, 29, theme::text(), &font_pixel_6x8);
    std::snprintf(line, sizeof(line), "%s  %s  %s  %u B%s", protocolName(shown.protocol),
                  packetKindLabel(shown), decodeStateLabel(shown.state),
                  record->raw.captured_length,
                  record->raw.rf.origin == FrameOrigin::Synthetic ? "  SIM" : "");
    put_label(parent, line, 49, 50,
              shown.state == DecodeState::Malformed ? theme::fault() : theme::amber(),
              &font_mono_10);
    if(record->raw.rf.hasField(RfFieldCodingRate)) {
        std::snprintf(line, sizeof(line), "SF%u  BW %.1fK  CR4/%u  0x%04X",
                      record->raw.rf.spreading_factor,
                      static_cast<double>(record->raw.rf.bandwidth_hz) / 1000.0,
                      record->raw.rf.coding_rate_denominator, record->raw.rf.sync_word);
    } else {
        std::snprintf(line, sizeof(line), "SF%u  BW %.1fK  CR --  0x%04X",
                      record->raw.rf.spreading_factor,
                      static_cast<double>(record->raw.rf.bandwidth_hz) / 1000.0,
                      record->raw.rf.sync_word);
    }
    put_label(parent, line, 49, 67, theme::text(), &font_mono_10);
    std::snprintf(line, sizeof(line), "RSSI %.1f  SNR %+.1f DB  CRC %s",
                  static_cast<double>(record->raw.rf.rssi_dbm_x10) / 10.0,
                  static_cast<double>(record->raw.rf.snr_db_x10) / 10.0,
                  record->raw.rf.crc == CrcStatus::Valid ? "OK" :
                  (record->raw.rf.crc == CrcStatus::Invalid ? "BAD" : "--"));
    put_label(parent, line, 49, 84,
              record->raw.rf.crc == CrcStatus::Invalid ? theme::fault() : theme::lime(), &font_mono_10);
    theme::rule_line(parent, 47, 103, 266);

    auto format_protocol_detail = [&]() {
        const bool malformed_without_safe_fields =
            record->decoded.state == DecodeState::Malformed &&
            (record->decoded.present_fields & ~static_cast<std::uint32_t>(FieldPayload)) == 0U;
        if(malformed_without_safe_fields) {
            std::snprintf(line, sizeof(line), "STRUCTURE INVALID / NO SAFE HEADER FACTS");
        } else if(record->decoded.protocol == ProtocolId::MeshCore &&
                  record->decoded.state != DecodeState::Malformed) {
            std::snprintf(line, sizeof(line), "ROUTE %u  TYPE %s  PATH %ux%u",
                          static_cast<unsigned>(MeshCoreDecoder::routeType(record->decoded)),
                          packetKindLabel(record->decoded),
                          static_cast<unsigned>(MeshCoreDecoder::pathHashCount(record->decoded)),
                          static_cast<unsigned>(MeshCoreDecoder::pathHashSize(record->decoded)));
        } else if(record->decoded.protocol == ProtocolId::Reticulum &&
                  record->decoded.state != DecodeState::Malformed) {
            if(ReticulumDecoder::isIfacProtected(record->decoded)) {
                std::snprintf(line, sizeof(line), "IFAC MARKED / UNVERIFIED  HEADER OPAQUE");
            } else if(ReticulumDecoder::isRNodeSplitFrame(record->decoded)) {
                std::snprintf(line, sizeof(line), "RNODE SPLIT FRAME  REASSEMBLY PENDING");
            } else {
                std::snprintf(line, sizeof(line), "H%u  HOPS %u  DEST PREFIX %08lX",
                              ReticulumDecoder::headerType(record->decoded) == ReticulumHeaderType::HeaderTwo ? 2U : 1U,
                              static_cast<unsigned>(ReticulumDecoder::observedHops(record->decoded)),
                              static_cast<unsigned long>(ReticulumDecoder::destinationHashPrefix(record->decoded)));
            }
        } else if(record->decoded.hasField(FieldPacketId)) {
            std::snprintf(line, sizeof(line), "ID %08lX  CH HASH %02X  HOPS %u/%u",
                          static_cast<unsigned long>(record->decoded.packet_id),
                          static_cast<unsigned>(record->decoded.channel),
                          record->decoded.hop_limit, record->decoded.hop_start);
        } else {
            std::snprintf(line, sizeof(line), "FLAGS 0x%08lX  OFFSET %u",
                          static_cast<unsigned long>(record->decoded.protocol_flags),
                          record->decoded.payload_offset);
        }
    };

    if(packet_detail_tab == 0U) {
        format_protocol_detail();
        put_label(parent, line, 49, 114, theme::cyan(), &font_mono_10);
        std::snprintf(line, sizeof(line), "FRAME #%llu   CAPTURED %u / ORIGINAL %u",
                      static_cast<unsigned long long>(record->sequence),
                      record->raw.captured_length, record->raw.original_length);
        put_label(parent, line, 49, 139, theme::text(), &font_mono_10);
        std::snprintf(line, sizeof(line), "PAYLOAD OFFSET %u   LENGTH %u",
                      record->decoded.payload_offset, record->decoded.payload_length);
        put_label(parent, line, 49, 158, theme::text(), &font_mono_10);
        std::snprintf(line, sizeof(line), "MONOTONIC %llu us",
                      static_cast<unsigned long long>(record->raw.rf.timestamp_us));
        put_label(parent, line, 49, 177, theme::text_muted(), &font_mono_10);
    } else if(packet_detail_tab == 1U) {
        put_label(parent, "CENTER", 49, 112, theme::pink(), &font_pixel_6x8);
        std::snprintf(line, sizeof(line), "%.3f",
                      static_cast<double>(record->raw.rf.center_frequency_hz) / 1000000.0);
        put_label(parent, line, 49, 124, theme::cyan(), &font_pixel_18x24);
        put_label(parent, "MHZ", 180, 136, theme::text_muted(), &font_pixel_6x8);
        std::snprintf(line, sizeof(line), "BW %uK  SF%u  PRE %u",
                      static_cast<unsigned>(record->raw.rf.bandwidth_hz / 1000U),
                      record->raw.rf.spreading_factor, record->raw.rf.preamble_symbols);
        put_label(parent, line, 49, 154, theme::text(), &font_pixel_6x8);
        char coding_rate[8]{};
        if(record->raw.rf.hasField(RfFieldCodingRate)) {
            std::snprintf(coding_rate, sizeof(coding_rate), "4/%u",
                          record->raw.rf.coding_rate_denominator);
        } else {
            std::snprintf(coding_rate, sizeof(coding_rate), "--");
        }
        std::snprintf(line, sizeof(line), "CR %s  SYNC %04X  PRF %u",
                      coding_rate, record->raw.rf.sync_word, record->raw.rf.profile_id);
        put_label(parent, line, 49, 168, theme::text(), &font_pixel_6x8);
        char airtime[16]{};
        char frequency_error[20]{};
        if(record->raw.rf.hasField(RfFieldAirtime)) {
            std::snprintf(airtime, sizeof(airtime), "%.2fMS",
                          static_cast<double>(record->raw.rf.airtime_us) / 1000.0);
        } else {
            std::snprintf(airtime, sizeof(airtime), "--");
        }
        if(record->raw.rf.hasField(RfFieldFrequencyError)) {
            std::snprintf(frequency_error, sizeof(frequency_error), "%ldHZ",
                          static_cast<long>(record->raw.rf.frequency_error_hz));
        } else {
            std::snprintf(frequency_error, sizeof(frequency_error), "--");
        }
        std::snprintf(line, sizeof(line), "AIR %s  ERR %s", airtime, frequency_error);
        put_label(parent, line, 49, 182, theme::text(), &font_pixel_6x8);
        put_label(parent, "BLANK WHEN RADIO METADATA IS MISSING",
                  49, 196, theme::text_muted(), &font_pixel_6x8);
    } else if(packet_detail_tab == 2U) {
        const lv_color_t state_color =
            shown.state == DecodeState::Malformed ? theme::fault() :
            (opened_by_stored_key ? theme::amber() : theme::lime());
        put_label(parent, "STATE", 49, 112, theme::pink(), &font_pixel_6x8);
        put_label(parent, decodeStateLabel(shown.state), 49, 124,
                  state_color, &font_pixel_18x24);
        put_label(parent, "KIND", 49, 154, theme::pink(), &font_pixel_6x8);
        put_label(parent, packetKindLabel(shown), 85, 154,
                  theme::text(), &font_pixel_6x8);
        // A readable message gives its rows to the message: the port it was
        // addressed to, the key that opened it, and the text itself. The key is
        // stated so nobody mistakes a default-key read for broken encryption --
        // and so nobody mistakes a channel they were given the secret for for
        // one anybody within earshot could read. The default key stays lime
        // because it carries the stronger claim, that this traffic was never
        // private; a stored key gets the amber a via-net frame wears, the shade
        // this firmware uses for a result with a caveat attached.
        if(has_readable) {
            char provenance[8 + kChannelKeyNameCapacity]{};
            format_key_provenance(provenance, sizeof(provenance), key_state);
            put_label(parent, "PORT", 49, 168, theme::pink(), &font_pixel_6x8);
            std::snprintf(line, sizeof(line), "%s  %s",
                          meshtasticPortLabel(readable.portnum), provenance);
            put_label(parent, line, 85, 168,
                      opened_by_stored_key ? theme::amber() : theme::lime(), &font_pixel_6x8);
            if(readable.has_text) {
                put_label(parent, "MSG", 49, 182, theme::pink(), &font_pixel_6x8);
                lv_obj_t *message = put_label(parent, readable.text, 85, 182, theme::cyan(),
                                              &font_mono_10);
                lv_obj_set_width(message, theme::screen_width - 94);
                lv_label_set_long_mode(message, LV_LABEL_LONG_WRAP);
            } else {
                std::snprintf(line, sizeof(line), "%u B APP PAYLOAD",
                              static_cast<unsigned>(readable.payload_length));
                put_label(parent, line, 49, 182, theme::text(), &font_pixel_6x8);
            }
        }
        if(!has_readable && record->decoded.protocol == ProtocolId::Reticulum) {
            LxmfMessage lxmf{};
            if(read_frame_lxmf(*record, lxmf)) {
                put_label(parent, "LXMF", 49, 168, theme::pink(), &font_pixel_6x8);
                if(lxmf.has_title) {
                    put_clipped_label(parent, lxmf.title, 85, 168, 220, theme::lime(),
                                      &font_pixel_6x8);
                } else if(lxmf.field_count > 0U) {
                    std::snprintf(line, sizeof(line), "%u FIELDS",
                                  static_cast<unsigned>(lxmf.field_count));
                    put_label(parent, line, 85, 168, theme::lime(), &font_pixel_6x8);
                } else {
                    put_label(parent, "MESSAGE", 85, 168, theme::lime(), &font_pixel_6x8);
                }
                if(lxmf.has_content) {
                    put_label(parent, "MSG", 49, 182, theme::pink(), &font_pixel_6x8);
                    lv_obj_t *body = put_label(parent, lxmf.content, 85, 182, theme::cyan(),
                                               &font_mono_10);
                    lv_obj_set_width(body, theme::screen_width - 94);
                    lv_label_set_long_mode(body, LV_LABEL_LONG_WRAP);
                } else {
                    put_label(parent, "NO MESSAGE BODY", 49, 182, theme::text_muted(),
                              &font_pixel_6x8);
                }
            }
        }
        // A pointer frame gives its diagnostics rows to the pointer itself:
        // the same commitment the web analyzer resolves, decoded from the raw
        // bytes on the device, is the story this tab exists to tell.
        ShelbyPointer shelby_pointer{};
        if(decode_frame_shelby_pointer(*record, shelby_pointer)) {
            std::snprintf(line, sizeof(line), "SHELBY POINTER  %s  CHUNK %u/%u",
                          shelby_pointer.isCapture() ? "CAPTURE" : "BLOB",
                          static_cast<unsigned>(shelby_pointer.chunk_index) + 1U,
                          static_cast<unsigned>(shelby_pointer.chunk_count));
            put_label(parent, line, 49, 168, theme::cyan(), &font_pixel_6x8);
            std::snprintf(line, sizeof(line), "COMMIT 0x%02x%02x%02x%02x..%02x%02x%02x%02x",
                          shelby_pointer.commitment[0], shelby_pointer.commitment[1],
                          shelby_pointer.commitment[2], shelby_pointer.commitment[3],
                          shelby_pointer.commitment[28], shelby_pointer.commitment[29],
                          shelby_pointer.commitment[30], shelby_pointer.commitment[31]);
            put_label(parent, line, 49, 182, theme::text(), &font_mono_10);
            char expiry[16]{};
            format_unix_date(shelby_pointer.expires_at_unix, expiry, sizeof(expiry));
            std::snprintf(line, sizeof(line), "%lu B ON SHELBYNET  EXPIRES %s",
                          static_cast<unsigned long>(shelby_pointer.size_bytes), expiry);
            put_label(parent, line, 49, 196, theme::lime(), &font_pixel_6x8);
        } else if (!has_readable) {
            std::snprintf(line, sizeof(line), "FIELDS %08lX  ATTR %04X",
                          static_cast<unsigned long>(record->decoded.present_fields),
                          record->decoded.attributes);
            put_label(parent, line, 49, 168, theme::text(), &font_pixel_6x8);
            std::snprintf(line, sizeof(line), "PAY %u @ %u  FLAGS %08lX",
                          record->decoded.payload_length, record->decoded.payload_offset,
                          static_cast<unsigned long>(record->decoded.protocol_flags));
            put_label(parent, line, 49, 182, theme::text(), &font_pixel_6x8);
            format_protocol_detail();
            put_clipped_label(parent, line, 49, 196, 260, theme::cyan(),
                              &font_pixel_6x8);
        }
    } else if(packet_detail_tab == 3U) {
        constexpr std::size_t bytes_per_page = 40U;
        const std::size_t byte_count = record->raw.captured_length;
        const std::size_t page_count = byte_count == 0U ? 1U :
                                       (byte_count + bytes_per_page - 1U) / bytes_per_page;
        if(packet_detail_byte_offset >= byte_count && byte_count != 0U) {
            packet_detail_byte_offset = (page_count - 1U) * bytes_per_page;
        }
        const std::size_t page_index = packet_detail_byte_offset / bytes_per_page;
        const std::size_t last_byte = byte_count == 0U ? 0U :
                                      ((packet_detail_byte_offset + bytes_per_page) < byte_count
                                           ? packet_detail_byte_offset + bytes_per_page : byte_count);
        put_label(parent, "BYTES", 49, 112, theme::pink(), &font_pixel_6x8);
        std::snprintf(line, sizeof(line), "%u-%u/%u",
                      byte_count == 0U ? 0U : static_cast<unsigned>(packet_detail_byte_offset),
                      byte_count == 0U ? 0U : static_cast<unsigned>(last_byte - 1U),
                      static_cast<unsigned>(byte_count));
        put_label(parent, line, 49, 124, theme::cyan(), &font_pixel_18x24);
        for(std::size_t row = 0; row < 4; ++row) {
            char hex[48]{};
            std::size_t cursor = 0;
            for(std::size_t column = 0; column < 10; ++column) {
                const std::size_t offset = packet_detail_byte_offset + row * 10U + column;
                if(offset >= record->raw.captured_length || cursor + 4 >= sizeof(hex)) break;
                cursor += static_cast<std::size_t>(std::snprintf(
                    hex + cursor, sizeof(hex) - cursor, "%02X ", record->raw.bytes[offset]));
            }
            put_label(parent, hex, 49, 152 + static_cast<lv_coord_t>(row) * 12,
                      row == 0 ? theme::text() : theme::text_muted(), &font_mono_10);
        }
        std::snprintf(line, sizeof(line), "UP/DOWN  PAGE %u/%u",
                      static_cast<unsigned>(page_index + 1U), static_cast<unsigned>(page_count));
        put_label(parent, line, 49, 196, theme::pink(), &font_pixel_6x8);
    } else {
        const std::uint32_t fingerprint = packet_fingerprint(record->raw.bytes,
                                                              record->raw.captured_length);
        put_label(parent, "WRITER", 49, 112, theme::pink(), &font_pixel_6x8);
        put_label(parent, "STATE", 49, 124, theme::text(), &font_pixel_18x24);
        std::snprintf(line, sizeof(line), "FRAME #%llu  RADIO %u  ST %d",
                      static_cast<unsigned long long>(record->sequence),
                      record->raw.rf.radio_index, record->raw.rf.radio_status);
        put_label(parent, line, 49, 154, theme::text(), &font_pixel_6x8);
        std::snprintf(line, sizeof(line), "CAP %u  ORIG %u  %s",
                      record->raw.captured_length, record->raw.original_length,
                      record->raw.wasTruncated() ? "TRUNCATED" : "COMPLETE");
        put_label(parent, line, 49, 168,
                  record->raw.wasTruncated() ? theme::amber() : theme::lime(), &font_pixel_6x8);
        const char *origin = record->raw.rf.origin == FrameOrigin::Synthetic ? "SYNTHETIC" :
                             (record->raw.rf.origin == FrameOrigin::Net ? "NET" :
                              (record->raw.rf.origin == FrameOrigin::Radio ? "RADIO" : "UNKNOWN"));
        std::snprintf(line, sizeof(line), "ORIGIN %s%s", origin,
                      record->raw.rf.origin == FrameOrigin::Synthetic ||
                              record->raw.rf.origin == FrameOrigin::Net
                          ? " / NOT OTA" : "");
        put_label(parent, line, 49, 182, theme::text(), &font_pixel_6x8);
        if(record->raw.rf.origin == FrameOrigin::Synthetic) {
            std::snprintf(line, sizeof(line), "FNV32 %08lX   LSCAP %s  PCAP SKIP",
                          static_cast<unsigned long>(fingerprint),
                          native_capture_recording ? "SIM" : "OFF");
        } else {
            std::snprintf(line, sizeof(line), "FNV32 %08lX   LSCAP %s  PCAP %s",
                          static_cast<unsigned long>(fingerprint),
                          native_capture_recording ? "ON" : "OFF",
                          pcap_recording ? "ON" : "OFF");
        }
        put_label(parent, line, 49, 196, theme::cyan(), &font_pixel_6x8);
    }

    draw_back_strip(parent);
    return;
    }
#else
    if(!simulator_packet_detail_sample_valid) (void)select_simulator_packet_for_detail();
    const simulator::TrafficSample &selected_packet = simulator_packet_detail_sample;
    DecodedPacket simulated_decoded{};
    const bool simulator_decoder_attributed =
        decode_simulator_packet(selected_packet, simulated_decoded);
    const bool has_structural_decode =
        simulator_decoder_attributed && simulated_decoded.state != DecodeState::Malformed;
    const bool has_source_identity =
        has_structural_decode &&
        selected_packet.source_node != simulator::kNoNode &&
        selected_packet.source_node < simulator::kNodeCount;
    char packet_time[12]{};
    format_simulator_clock(packet_time, sizeof(packet_time),
                           selected_packet.timestamp_seconds_of_day);
    add_status_bar(parent, "PACKET", "BAT 87%",
                   app_settings.gps_enabled ? "GPS ON" : "GPS OFF", packet_time);
    add_packet_detail_tabs(parent);

    char detail_line[72]{};
    char source_id[12]{};
    char destination_id[12]{};
    format_simulator_node_id(source_id, sizeof(source_id), selected_packet.source_node, false);
    format_simulator_node_id(destination_id, sizeof(destination_id),
                             selected_packet.destination_node, has_source_identity);
    put_label(parent, "SRC", 49, 29, theme::pink(), &font_pixel_6x8);
    put_label(parent, has_source_identity ? source_id : "--", 73, 29,
              theme::text(), &font_pixel_6x8);
    put_label(parent, "DST", 161, 29, theme::pink(), &font_pixel_6x8);
    put_label(parent, has_source_identity ? destination_id : "--", 185, 29,
              theme::text(), &font_pixel_6x8);
    const char *packet_kind = simulator_packet_kind_label(selected_packet);
    std::snprintf(detail_line, sizeof(detail_line), "%s  %s  %s  %u B",
                  simulator_protocol_label(selected_packet.protocol),
                  packet_kind, decodeStateLabel(simulated_decoded.state),
                  static_cast<unsigned>(selected_packet.captured_bytes));
    put_label(parent, detail_line, 49, 50,
              simulated_decoded.state == DecodeState::Malformed
                  ? theme::fault() : theme::amber(), &font_mono_10);
    std::snprintf(detail_line, sizeof(detail_line), "SF%u  BW %.1fK  CR4/%u  0x%04X",
                  selected_packet.spreading_factor,
                  static_cast<double>(selected_packet.bandwidth_hz) / 1000.0,
                  selected_packet.coding_rate_denominator, selected_packet.sync_word);
    put_label(parent, detail_line, 49, 67, theme::text(), &font_mono_10);
    std::snprintf(detail_line, sizeof(detail_line), "RSSI %.1f  SNR %+.1f DB  CRC %s",
                  static_cast<double>(selected_packet.rssi_dbm_x10) / 10.0,
                  static_cast<double>(selected_packet.snr_db_x10) / 10.0,
                  selected_packet.crc_valid ? "OK" : "BAD");
    put_label(parent, detail_line, 49, 84,
              selected_packet.crc_valid ? theme::lime() : theme::fault(), &font_mono_10);
    theme::rule_line(parent, 47, 103, 266);
    constexpr std::size_t bytes_per_page = 40U;
    const std::size_t byte_count = selected_packet.captured_bytes;
    const std::size_t page_count = (byte_count + bytes_per_page - 1U) / bytes_per_page;
    auto simulated_byte = [&](std::size_t offset) {
        return selected_packet.byteAt(offset);
    };
    auto format_simulated_protocol_detail = [&]() {
        if(!simulator_decoder_attributed) {
            std::snprintf(detail_line, sizeof(detail_line), "UNCLASSIFIED / RAW BYTES ONLY");
        } else if(simulated_decoded.state == DecodeState::Malformed &&
                  (simulated_decoded.present_fields &
                   ~static_cast<std::uint32_t>(FieldPayload)) == 0U) {
            std::snprintf(detail_line, sizeof(detail_line), "STRUCTURE INVALID / NO SAFE HEADER FACTS");
        } else if(simulated_decoded.protocol == ProtocolId::MeshCore &&
                  simulated_decoded.state != DecodeState::Malformed) {
            std::snprintf(detail_line, sizeof(detail_line), "ROUTE %u  TYPE %s  PATH %ux%u",
                          static_cast<unsigned>(MeshCoreDecoder::routeType(simulated_decoded)),
                          packetKindLabel(simulated_decoded),
                          static_cast<unsigned>(MeshCoreDecoder::pathHashCount(simulated_decoded)),
                          static_cast<unsigned>(MeshCoreDecoder::pathHashSize(simulated_decoded)));
        } else if(simulated_decoded.protocol == ProtocolId::Reticulum &&
                  simulated_decoded.state != DecodeState::Malformed) {
            std::snprintf(detail_line, sizeof(detail_line), "H%u  HOPS %u  DEST PREFIX %08lX",
                          ReticulumDecoder::headerType(simulated_decoded) ==
                              ReticulumHeaderType::HeaderTwo ? 2U : 1U,
                          static_cast<unsigned>(ReticulumDecoder::observedHops(simulated_decoded)),
                          static_cast<unsigned long>(
                              ReticulumDecoder::destinationHashPrefix(simulated_decoded)));
        } else if(simulated_decoded.hasField(FieldPacketId)) {
            std::snprintf(detail_line, sizeof(detail_line), "ID %08lX  CH %02X  HOPS %u/%u",
                          static_cast<unsigned long>(simulated_decoded.packet_id),
                          static_cast<unsigned>(simulated_decoded.channel),
                          simulated_decoded.hop_limit, simulated_decoded.hop_start);
        } else {
            std::snprintf(detail_line, sizeof(detail_line), "FLAGS 0x%08lX  OFFSET %u",
                          static_cast<unsigned long>(simulated_decoded.protocol_flags),
                          simulated_decoded.payload_offset);
        }
    };
    if(packet_detail_tab == 0U) {
        format_simulated_protocol_detail();
        put_label(parent, detail_line, 49, 116, theme::cyan(), &font_mono_10);
        std::snprintf(detail_line, sizeof(detail_line), "FRAME #%llu   CAPTURED %u / ORIGINAL %u",
                      static_cast<unsigned long long>(selected_packet.sequence),
                      static_cast<unsigned>(selected_packet.captured_bytes),
                      static_cast<unsigned>(selected_packet.captured_bytes));
        put_label(parent, detail_line, 49, 139, theme::text(), &font_mono_10);
        if(has_structural_decode) {
            std::snprintf(detail_line, sizeof(detail_line), "PAYLOAD OFFSET %u   LENGTH %u",
                          static_cast<unsigned>(selected_packet.payload_offset),
                          static_cast<unsigned>(selected_packet.payload_bytes));
        } else {
            std::snprintf(detail_line, sizeof(detail_line), "PAYLOAD --   RAW CAPTURE %u B",
                          static_cast<unsigned>(selected_packet.captured_bytes));
        }
        put_label(parent, detail_line, 49, 158, theme::text(), &font_mono_10);
        std::snprintf(detail_line, sizeof(detail_line), "CAPTURE TIME %s", packet_time);
        put_label(parent, detail_line, 49, 181, theme::text_muted(), &font_mono_10);
    } else if(packet_detail_tab == 1U) {
        put_label(parent, "CENTER", 49, 112, theme::pink(), &font_pixel_6x8);
        std::snprintf(detail_line, sizeof(detail_line), "%.3f",
                      static_cast<double>(selected_packet.center_frequency_hz) / 1000000.0);
        put_label(parent, detail_line, 49, 124, theme::cyan(), &font_pixel_18x24);
        put_label(parent, "MHZ", 180, 136, theme::text_muted(), &font_pixel_6x8);
        std::snprintf(detail_line, sizeof(detail_line), "BW %uK  SF%u  PRE %u",
                      static_cast<unsigned>(selected_packet.bandwidth_hz / 1000U),
                      selected_packet.spreading_factor,
                      selected_packet.preamble_symbols);
        put_label(parent, detail_line, 49, 154, theme::text(), &font_pixel_6x8);
        std::snprintf(detail_line, sizeof(detail_line), "CR 4/%u  SYNC %04X  PRF %u",
                      selected_packet.coding_rate_denominator,
                      selected_packet.sync_word, selected_packet.profile_id);
        put_label(parent, detail_line, 49, 168, theme::text(), &font_pixel_6x8);
        char frequency_error[20]{};
        if(selected_packet.has_frequency_error) {
            std::snprintf(frequency_error, sizeof(frequency_error), "%ldHZ",
                          static_cast<long>(selected_packet.frequency_error_hz));
        } else {
            std::snprintf(frequency_error, sizeof(frequency_error), "--");
        }
        std::snprintf(detail_line, sizeof(detail_line), "AIR %.2fMS  ERR %s",
                      static_cast<double>(selected_packet.airtime_us) / 1000.0,
                      frequency_error);
        put_label(parent, detail_line, 49, 182, theme::text(), &font_pixel_6x8);
        put_label(parent, "RF VALUES STAY WITH THIS FRAME", 49, 196,
                  theme::text_muted(), &font_pixel_6x8);
    } else if(packet_detail_tab == 2U) {
        const lv_color_t state_color =
            simulated_decoded.state == DecodeState::Malformed
                ? theme::fault() : theme::lime();
        put_label(parent, "STATE", 49, 112, theme::pink(), &font_pixel_6x8);
        put_label(parent, decodeStateLabel(simulated_decoded.state), 49, 124,
                  state_color, &font_pixel_18x24);
        put_label(parent, "KIND", 49, 154, theme::pink(), &font_pixel_6x8);
        put_label(parent, packetKindLabel(simulated_decoded), 85, 154,
                  theme::text(), &font_pixel_6x8);
        std::snprintf(detail_line, sizeof(detail_line), "FIELDS %08lX  ATTR %04X",
                      static_cast<unsigned long>(simulated_decoded.present_fields),
                      simulated_decoded.attributes);
        put_label(parent, detail_line, 49, 168, theme::text(), &font_pixel_6x8);
        std::snprintf(detail_line, sizeof(detail_line), "PAY %u @ %u  FLAGS %08lX",
                      simulated_decoded.payload_length, simulated_decoded.payload_offset,
                      static_cast<unsigned long>(simulated_decoded.protocol_flags));
        put_label(parent, detail_line, 49, 182, theme::text(), &font_pixel_6x8);
        format_simulated_protocol_detail();
        put_clipped_label(parent, detail_line, 49, 196, 260, theme::cyan(),
                          &font_pixel_6x8);
    } else if(packet_detail_tab == 3U) {
        if(packet_detail_byte_offset >= byte_count) {
            packet_detail_byte_offset = (page_count - 1U) * bytes_per_page;
        }
        const std::size_t page_index = packet_detail_byte_offset / bytes_per_page;
        const std::size_t last_byte = (packet_detail_byte_offset + bytes_per_page) < byte_count
            ? packet_detail_byte_offset + bytes_per_page : byte_count;
        put_label(parent, "BYTES", 49, 112, theme::pink(), &font_pixel_6x8);
        std::snprintf(detail_line, sizeof(detail_line), "%u-%u/%u",
                      static_cast<unsigned>(packet_detail_byte_offset),
                      static_cast<unsigned>(last_byte - 1U), static_cast<unsigned>(byte_count));
        put_label(parent, detail_line, 49, 124, theme::cyan(), &font_pixel_18x24);
        for(std::size_t row = 0; row < 4U; ++row) {
            char hex[48]{};
            std::size_t cursor = 0U;
            for(std::size_t column = 0; column < 10U; ++column) {
                const std::size_t offset = packet_detail_byte_offset + row * 10U + column;
                if(offset >= byte_count || cursor + 4U >= sizeof(hex)) break;
                cursor += static_cast<std::size_t>(std::snprintf(
                    hex + cursor, sizeof(hex) - cursor, "%02X ", simulated_byte(offset)));
            }
            put_label(parent, hex, 49, 152 + static_cast<lv_coord_t>(row) * 12,
                      row == 0U ? theme::text() : theme::text_muted(), &font_mono_10);
        }
        std::snprintf(detail_line, sizeof(detail_line), "UP/DOWN  PAGE %u/%u",
                      static_cast<unsigned>(page_index + 1U), static_cast<unsigned>(page_count));
        put_label(parent, detail_line, 49, 196, theme::pink(), &font_pixel_6x8);
    } else {
        std::uint32_t fingerprint = 2166136261U;
        for(std::size_t offset = 0U; offset < byte_count; ++offset) {
            fingerprint ^= simulated_byte(offset);
            fingerprint *= 16777619U;
        }
        put_label(parent, "WRITER", 49, 112, theme::pink(), &font_pixel_6x8);
        put_label(parent, "STATE", 49, 124, theme::text(), &font_pixel_18x24);
        std::snprintf(detail_line, sizeof(detail_line), "FRAME #%llu  RADIO 0  RX",
                      static_cast<unsigned long long>(selected_packet.sequence));
        put_label(parent, detail_line, 49, 154, theme::text(), &font_pixel_6x8);
        std::snprintf(detail_line, sizeof(detail_line), "CAP %u  ORIG %u  COMPLETE",
                      static_cast<unsigned>(selected_packet.captured_bytes),
                      static_cast<unsigned>(selected_packet.captured_bytes));
        put_label(parent, detail_line, 49, 168, theme::lime(), &font_pixel_6x8);
        std::snprintf(detail_line, sizeof(detail_line), "FNV32 %08lX",
                      static_cast<unsigned long>(fingerprint));
        put_label(parent, detail_line, 49, 182, theme::text(), &font_pixel_6x8);
        put_label(parent,
                  app_settings.capture_enabled
                      ? "LSCAP REC  PCAP REC"
                      : "LSCAP OFF  PCAP OFF",
                  49, 196, app_settings.capture_enabled ? theme::cyan() : theme::amber(),
                  &font_pixel_6x8);
    }

    draw_back_strip(parent);
#endif
}

} // namespace
