#pragma once

// The simulated radio, read the way the deck's screens read the real one.

#if !defined(LILYSHARK_DEVICE)

#include "../drawing.h"
#include "../state.h"

namespace {

const char *simulator_protocol_label(simulator::SimulatedProtocol protocol) noexcept
{
    switch(protocol) {
        case simulator::SimulatedProtocol::Meshtastic: return "MESH";
        case simulator::SimulatedProtocol::MeshCore: return "MCORE";
        case simulator::SimulatedProtocol::Reticulum: return "RNS";
        case simulator::SimulatedProtocol::Unknown:
        case simulator::SimulatedProtocol::Count:
        default: return "UNKNOWN";
    }
}

simulator::SimulatedProtocol simulator_protocol_for_profile(
    const RadioProfile &profile) noexcept
{
    switch(profile.protocol_hint) {
        case ProtocolId::Meshtastic: return simulator::SimulatedProtocol::Meshtastic;
        case ProtocolId::MeshCore: return simulator::SimulatedProtocol::MeshCore;
        case ProtocolId::Reticulum: return simulator::SimulatedProtocol::Reticulum;
        case ProtocolId::Custom:
        case ProtocolId::Unknown:
        default: return simulator::SimulatedProtocol::Unknown;
    }
}

simulator::SimulatedRfProfile simulator_rf_profile_for_profile(
    const RadioProfile &profile) noexcept
{
    simulator::SimulatedRfProfile simulated{};
    simulated.protocol = simulator_protocol_for_profile(profile);
    simulated.center_frequency_hz = profile.center_frequency_hz;
    simulated.bandwidth_hz = profile.bandwidth_hz;
    simulated.spreading_factor = profile.spreading_factor;
    simulated.coding_rate_denominator = profile.coding_rate_denominator;
    simulated.sync_word = profile.sync_word;
    simulated.profile_id = static_cast<std::uint8_t>(profile.id);
    return simulated;
}

const char *simulator_packet_kind_label(
    const simulator::TrafficSample &sample) noexcept
{
    if(sample.decode_outcome == simulator::SimulatedDecodeOutcome::Raw) return "RAW";
    if(sample.decode_outcome == simulator::SimulatedDecodeOutcome::Malformed) return "BAD";
    if(sample.protocol == simulator::SimulatedProtocol::MeshCore) {
        switch(sample.port) {
            case 0U: return "REQ";
            case 1U: return "RESP";
            case 2U: return "TEXT";
            case 3U: return "ACK";
            case 4U: return "ADV";
            case 5U: return "GTXT";
            case 6U: return "GDATA";
            case 7U: return "ANON";
            case 8U: return "PATH";
            case 9U: return "TRACE";
            case 10U: return "MULTI";
            case 11U: return "CTRL";
            case 15U: return "RAW";
            default: return "RSVD";
        }
    }
    if(sample.protocol == simulator::SimulatedProtocol::Meshtastic) {
        switch (sample.sequence % 5U) {
        case 0U: return "TEXT";
        case 1U: return "POS";
        case 2U: return "NODE";
        case 3U: return "TELE";
        default: return "ROUTE";
        }
    }
    if(sample.protocol == simulator::SimulatedProtocol::Reticulum) return "DATA";
    return "RAW";
}

bool decode_simulator_packet(const simulator::TrafficSample &sample,
                             DecodedPacket &decoded) noexcept
{
    RawFrame frame{};
    if(!frame.assignPayload(sample.bytes.data(), sample.captured_bytes)) return false;
    RadioProfile profile{};
    switch(sample.protocol) {
        case simulator::SimulatedProtocol::Meshtastic: {
            profile.protocol_hint = ProtocolId::Meshtastic;
            MeshtasticDecoder decoder{};
            return decoder.decode(frame, profile, decoded) != DecodeResult::NoMatch;
        }
        case simulator::SimulatedProtocol::MeshCore: {
            profile.protocol_hint = ProtocolId::MeshCore;
            MeshCoreDecoder decoder{};
            return decoder.decode(frame, profile, decoded) != DecodeResult::NoMatch;
        }
        case simulator::SimulatedProtocol::Reticulum: {
            profile.protocol_hint = ProtocolId::Reticulum;
            ReticulumDecoder decoder{};
            return decoder.decode(frame, profile, decoded) != DecodeResult::NoMatch;
        }
        case simulator::SimulatedProtocol::Unknown:
        case simulator::SimulatedProtocol::Count:
        default:
            decoded = makeUnknownPacket(frame);
            return false;
    }
}

const char *simulator_node_name(std::uint8_t node) noexcept
{
    return node == simulator::kNoNode ? "^all" : nodes[node % nodes.size()].name;
}

void format_simulator_node_id(char *output, std::size_t capacity,
                              std::uint8_t node, bool broadcast) noexcept
{
    if(node == simulator::kNoNode) {
        std::snprintf(output, capacity, "%s", broadcast ? "ALL" : "RF");
        return;
    }
    const simulator::NodeSnapshot &snapshot =
        simulator_live_telemetry.nodes().nodes[node % simulator::kNodeCount];
    std::snprintf(output, capacity, "%08lX", static_cast<unsigned long>(snapshot.id));
}

void format_radio_endpoint(char *output, std::size_t capacity, std::uint8_t node,
                           bool decoded) noexcept
{
    if (node == simulator::kNoNode) {
        std::snprintf(output, capacity, decoded ? "ALL" : "RF");
        return;
    }
    std::snprintf(output, capacity, "%s", simulator_node_name(node));
}

std::size_t simulator_established_node_count() noexcept
{
    std::size_t count = 0U;
    for(const simulator::NodeSnapshot &node : simulator_live_telemetry.nodes().nodes) {
        if(node.frame_count != 0U) ++count;
    }
    return count;
}

const simulator::NodeSnapshot *simulator_established_node(
    std::size_t offset, std::size_t *raw_index = nullptr) noexcept
{
    std::size_t visible = 0U;
    const simulator::NodesSnapshot &snapshot = simulator_live_telemetry.nodes();
    for(std::size_t index = 0U; index < snapshot.nodes.size(); ++index) {
        if(snapshot.nodes[index].frame_count == 0U) continue;
        if(visible == offset) {
            if(raw_index != nullptr) *raw_index = index;
            return &snapshot.nodes[index];
        }
        ++visible;
    }
    return nullptr;
}

const simulator::NodeSnapshot *simulator_established_node_by_id(
    std::uint32_t id) noexcept
{
    for(const simulator::NodeSnapshot &node : simulator_live_telemetry.nodes().nodes) {
        if(node.frame_count != 0U && node.id == id) return &node;
    }
    return nullptr;
}

std::size_t resolve_simulator_node_selection() noexcept
{
    const std::size_t count = simulator_established_node_count();
    if(count == 0U) {
        simulator_node_selection = 0U;
        simulator_node_selected_id = 0U;
        simulator_node_selection_valid = false;
        return 0U;
    }
    if(simulator_node_selection_valid) {
        for(std::size_t offset = 0U; offset < count; ++offset) {
            const simulator::NodeSnapshot *node = simulator_established_node(offset);
            if(node != nullptr && node->id == simulator_node_selected_id) {
                simulator_node_selection = offset;
                return offset;
            }
        }
    }
    if(simulator_node_selection >= count) simulator_node_selection = count - 1U;
    const simulator::NodeSnapshot *node = simulator_established_node(simulator_node_selection);
    simulator_node_selected_id = node == nullptr ? 0U : node->id;
    simulator_node_selection_valid = node != nullptr;
    return simulator_node_selection;
}

bool simulator_sample_matches_filter(const simulator::TrafficSample &sample) noexcept
{
    bool protocol_matches = false;
    switch(traffic_filter.protocol) {
        case TrafficProtocolPredicate::Any: protocol_matches = true; break;
        case TrafficProtocolPredicate::Meshtastic:
            protocol_matches = sample.protocol == simulator::SimulatedProtocol::Meshtastic; break;
        case TrafficProtocolPredicate::MeshCore:
            protocol_matches = sample.protocol == simulator::SimulatedProtocol::MeshCore; break;
        case TrafficProtocolPredicate::Reticulum:
            protocol_matches = sample.protocol == simulator::SimulatedProtocol::Reticulum; break;
        case TrafficProtocolPredicate::Unknown:
            protocol_matches = sample.protocol == simulator::SimulatedProtocol::Unknown; break;
        case TrafficProtocolPredicate::Custom:
        case TrafficProtocolPredicate::Count:
        default: protocol_matches = false; break;
    }
    if(!protocol_matches) return false;

    bool decode_matches = false;
    switch(traffic_filter.decode) {
        case TrafficDecodePredicate::Any: decode_matches = true; break;
        case TrafficDecodePredicate::PayloadDecoded:
            decode_matches = sample.decode_outcome == simulator::SimulatedDecodeOutcome::Decoded; break;
        case TrafficDecodePredicate::HeaderOnly:
            decode_matches = sample.decode_outcome == simulator::SimulatedDecodeOutcome::Opaque; break;
        case TrafficDecodePredicate::Raw:
            decode_matches = sample.decode_outcome == simulator::SimulatedDecodeOutcome::Raw; break;
        case TrafficDecodePredicate::NonMalformed:
            decode_matches = sample.decode_outcome !=
                simulator::SimulatedDecodeOutcome::Malformed; break;
        case TrafficDecodePredicate::Malformed:
            decode_matches = sample.decode_outcome == simulator::SimulatedDecodeOutcome::Malformed; break;
        case TrafficDecodePredicate::Count:
        default: decode_matches = false; break;
    }
    if(!decode_matches) return false;

    switch(traffic_filter.crc) {
        case TrafficCrcPredicate::Any: return true;
        case TrafficCrcPredicate::Valid: return sample.crc_valid;
        case TrafficCrcPredicate::Invalid: return !sample.crc_valid;
        case TrafficCrcPredicate::NotPresent:
        case TrafficCrcPredicate::Unknown:
        case TrafficCrcPredicate::Count:
        default: return false;
    }
}

const simulator::TrafficSample *simulator_matching_sample(std::size_t matching_offset) noexcept
{
    const simulator::TrafficSnapshot &traffic = simulator_live_telemetry.traffic();
    std::size_t seen = 0U;
    for(std::size_t offset = 0U; offset < traffic.size; ++offset) {
        const simulator::TrafficSample *sample = traffic.newest(offset);
        if(sample == nullptr || !simulator_sample_matches_filter(*sample)) continue;
        if(seen == matching_offset) return sample;
        ++seen;
    }
    return nullptr;
}

std::size_t simulator_matching_sample_count() noexcept
{
    const simulator::TrafficSnapshot &traffic = simulator_live_telemetry.traffic();
    std::size_t count = 0U;
    for(std::size_t offset = 0U; offset < traffic.size; ++offset) {
        const simulator::TrafficSample *sample = traffic.newest(offset);
        if(sample != nullptr && simulator_sample_matches_filter(*sample)) ++count;
    }
    return count;
}

void focus_simulator_packet_with_minimum_bytes(std::size_t minimum_bytes) noexcept
{
    const std::size_t count = simulator_matching_sample_count();
    for(std::size_t offset = 0U; offset < count; ++offset) {
        const simulator::TrafficSample *sample = simulator_matching_sample(offset);
        if(sample == nullptr || sample->captured_bytes < minimum_bytes) continue;
        simulator_traffic_selection = offset;
        simulator_traffic_selected_sequence = sample->sequence;
        return;
    }
    simulator_traffic_selection = 0U;
    const simulator::TrafficSample *sample = simulator_matching_sample(0U);
    simulator_traffic_selected_sequence = sample == nullptr ? 0U : sample->sequence;
}

void focus_simulator_inspector_packet() noexcept
{
    const std::size_t count = simulator_matching_sample_count();
    for(std::size_t offset = 0U; offset < count; ++offset) {
        const simulator::TrafficSample *sample = simulator_matching_sample(offset);
        if(sample == nullptr || sample->captured_bytes < 81U ||
           sample->protocol != simulator::SimulatedProtocol::Meshtastic ||
           sample->decode_outcome != simulator::SimulatedDecodeOutcome::Opaque) {
            continue;
        }
        simulator_traffic_selection = offset;
        simulator_traffic_selected_sequence = sample->sequence;
        return;
    }
    focus_simulator_packet_with_minimum_bytes(81U);
}

std::size_t resolve_simulator_traffic_selection() noexcept
{
    const std::size_t matching_count = simulator_matching_sample_count();
    if(matching_count == 0U) {
        simulator_traffic_selection = 0U;
        simulator_traffic_selected_sequence = 0U;
        return 0U;
    }

    if(simulator_traffic_selected_sequence != 0U) {
        for(std::size_t offset = 0U; offset < matching_count; ++offset) {
            const simulator::TrafficSample *sample = simulator_matching_sample(offset);
            if(sample != nullptr && sample->sequence == simulator_traffic_selected_sequence) {
                simulator_traffic_selection = offset;
                return offset;
            }
        }
    }

    if(simulator_traffic_selection >= matching_count) {
        simulator_traffic_selection = matching_count - 1U;
    }
    const simulator::TrafficSample *fallback =
        simulator_matching_sample(simulator_traffic_selection);
    simulator_traffic_selected_sequence = fallback == nullptr ? 0U : fallback->sequence;
    return simulator_traffic_selection;
}

bool move_simulator_traffic_selection(int direction) noexcept
{
    const std::size_t matching_count = simulator_matching_sample_count();
    if(matching_count == 0U || direction == 0) return false;
    std::size_t selected_offset = resolve_simulator_traffic_selection();
    if(direction > 0) {
        selected_offset = (selected_offset + 1U) % matching_count;
    } else {
        selected_offset = selected_offset == 0U ? matching_count - 1U
                                                 : selected_offset - 1U;
    }
    const simulator::TrafficSample *selected = simulator_matching_sample(selected_offset);
    if(selected == nullptr) return false;
    simulator_traffic_selection = selected_offset;
    simulator_traffic_selected_sequence = selected->sequence;
    return true;
}

bool select_simulator_packet_for_detail() noexcept
{
    const std::size_t matching_count = simulator_matching_sample_count();
    if(matching_count == 0U) {
        simulator_packet_detail_sample_valid = false;
        return false;
    }
    const std::size_t selected_offset = resolve_simulator_traffic_selection();
    const simulator::TrafficSample *sample = simulator_matching_sample(selected_offset);
    if(sample == nullptr) {
        simulator_packet_detail_sample_valid = false;
        return false;
    }
    simulator_packet_detail_sample = *sample;
    simulator_packet_detail_selection = selected_offset;
    simulator_packet_detail_sample_valid = true;
    packet_detail_byte_offset = 0U;
    return true;
}

void format_simulator_clock(char *output, std::size_t capacity,
                            std::uint32_t seconds_of_day) noexcept
{
    const std::uint32_t hours = (seconds_of_day / 3600U) % 24U;
    const std::uint32_t minutes = (seconds_of_day / 60U) % 60U;
    const std::uint32_t seconds = seconds_of_day % 60U;
    std::snprintf(output, capacity, "%02lu:%02lu:%02lu",
                  static_cast<unsigned long>(hours), static_cast<unsigned long>(minutes),
                  static_cast<unsigned long>(seconds));
}

void format_simulator_age(char *output, std::size_t capacity,
                          std::uint32_t seconds) noexcept
{
    if(seconds < 60U) {
        std::snprintf(output, capacity, "%luS", static_cast<unsigned long>(seconds));
    } else if(seconds < 3600U) {
        std::snprintf(output, capacity, "%luM", static_cast<unsigned long>(seconds / 60U));
    } else {
        std::snprintf(output, capacity, "%luH", static_cast<unsigned long>(seconds / 3600U));
    }
}

void draw_simulator_node_history(lv_obj_t *parent,
                                 const simulator::NodeSnapshot &node,
                                 lv_coord_t x, lv_coord_t y,
                                 lv_coord_t width, lv_coord_t height,
                                 lv_color_t color, bool rssi = false) noexcept
{
    const std::size_t sample_count = node.history_size < simulator::kNodeHistoryCapacity
        ? node.history_size : simulator::kNodeHistoryCapacity;
    if(sample_count == 0U) return;
    int values[simulator::kNodeHistoryCapacity]{};
    for(std::size_t index = 0U; index < sample_count; ++index) {
        const std::size_t age = sample_count - 1U - index;
        values[index] = rssi ? node.rssi(age) : node.snr(age);
    }
    const int low = rssi ? -1250 : -250;
    const int high = rssi ? -800 : 50;
    if (width >= 160) {
        draw_field_plot(parent, rssi ? 1 : 0, x, y, width, height, values, sample_count,
                        low, high, color, theme::text(), !rssi);
        return;
    }
    theme::rect(parent, x, y, width, height, lv_color_hex(0x040C0B));
    if (trace_buffer_index < trace_buffers.size()) {
        auto &points = trace_buffers[trace_buffer_index++];
        for (std::size_t index = 0; index < sample_count; ++index) {
            const int bar = plot_scale(values[index], low, high, height);
            points[index].x = sample_count == 1U ? 0 : static_cast<lv_coord_t>(
                (index * static_cast<std::size_t>(width - 1)) / (sample_count - 1U));
            points[index].y = static_cast<lv_coord_t>(height - 1 - bar);
        }
        lv_obj_t *line = lv_line_create(parent);
        theme::reset(line);
        lv_line_set_points(line, points.data(), static_cast<std::uint32_t>(sample_count));
        lv_obj_set_pos(line, x, y);
        lv_obj_set_size(line, width, height);
        lv_obj_set_style_line_color(line, color, 0);
        lv_obj_set_style_line_width(line, 2, 0);
    }
}

void advance_simulator_live_data(std::uint32_t elapsed_ms) noexcept;
void reset_simulator_demo() noexcept;

} // namespace

#endif // !LILYSHARK_DEVICE
