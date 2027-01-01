#pragma once

// Who has been heard, worked out from the captured frames, and which node or
// frame is selected.

#include "drawing.h"
#include "layout.h"
#include "state.h"

namespace {

/// How long since a node was heard, as a colour. Whether a neighbour is still
/// in range is the question the nodes list exists to answer, and an age in
/// muted grey only answers it if you stop and read the number.
lv_color_t node_age_color_seconds(std::uint64_t age_seconds) noexcept
{
    if (age_seconds < 300ULL) return theme::lime();
    if (age_seconds < 1800ULL) return theme::amber();
    return theme::fault();
}

#if defined(LILYSHARK_DEVICE)
void format_node(char *output, std::size_t capacity, const DecodedPacket &packet,
                 DecodedField field) noexcept
{
    if(!packet.hasField(field)) {
        std::snprintf(output, capacity, "--");
        return;
    }
    const std::uint32_t value = field == FieldSource ? packet.source : packet.destination;
    if(value == 0xffffffffU) std::snprintf(output, capacity, "ALL");
    else std::snprintf(output, capacity, "%08lX", static_cast<unsigned long>(value));
}

void format_radio_field_node(char *output, std::size_t capacity, const DecodedPacket &packet,
                             DecodedField field) noexcept
{
    if(!packet.hasField(field)) {
        std::snprintf(output, capacity, "RF");
        return;
    }
    format_node(output, capacity, packet, field);
}

void format_capture_time(char *output, std::size_t capacity, std::uint64_t timestamp_us) noexcept
{
    const std::uint64_t seconds = timestamp_us / 1000000ULL;
    const std::uint64_t tenths = (timestamp_us / 100000ULL) % 10ULL;
    std::snprintf(output, capacity, "%02llu:%02llu.%llu",
                  static_cast<unsigned long long>((seconds / 60ULL) % 100ULL),
                  static_cast<unsigned long long>(seconds % 60ULL),
                  static_cast<unsigned long long>(tenths));
}

struct LiveNodeSummary {
    ProtocolId protocol = ProtocolId::Unknown;
    std::uint32_t id = 0;
    std::uint64_t last_seen_us = 0;
    std::int32_t snr_sum_x10 = 0;
    std::int16_t latest_snr_x10 = 0;
    std::int16_t latest_rssi_x10 = 0;
    std::uint16_t frames = 0;
    std::uint16_t crc_errors = 0;
    std::uint8_t hops = 0;
    bool has_position = false;
    double latitude_degrees = 0.0;
    double longitude_degrees = 0.0;
    /// How this node reached us. A node we have heard on our own radio is a
    /// neighbour; one that has only ever arrived through the internet bridge
    /// is somebody else's neighbour, and saying so is the difference between
    /// an instrument and a rumour.
    bool heard_on_radio = false;
    bool heard_via_net = false;
    // What the peer reported about itself on port 67. Absent until it sends
    // telemetry; a node that never does keeps showing "--" rather than zero.
    bool has_battery_level = false;
    std::uint8_t battery_level = 0;
    bool has_voltage = false;
    float voltage = 0.0F;
    bool has_channel_utilization = false;
    float channel_utilization = 0.0F;
    bool has_temperature = false;
    float temperature_c = 0.0F;
    char label[9]{};
};

/// A frame is evidence of a *peer* only if we did not send it. The device
/// beacons its own position and NodeInfo, and those frames are ingested like
/// any other, so without this every device lists itself as a node and draws a
/// second dot on top of YOU.
bool frameIsFromAnotherNode(const FrameRecord &record) noexcept
{
    if(record.raw.rf.direction == FrameDirection::Transmit) return false;
    if(record.decoded.source == localMeshtasticNodeNum()) return false;
    return true;
}

std::size_t collect_live_nodes(std::array<LiveNodeSummary, 8> &summaries) noexcept
{
    std::size_t count = 0;
    const auto &store = capture_runtime.frames();

    // Preserve the newest-node policy while allowing the selected identities
    // to be replayed chronologically below. CRC-invalid records never create
    // an identity.
    for(std::size_t offset = 0; offset < store.size(); ++offset) {
        const FrameRecord *record = store.newest(offset);
        if(record == nullptr || !contributesToNodeSummary(*record)) continue;
        if(!frameIsFromAnotherNode(*record)) continue;

        std::size_t index = 0;
        for(; index < count; ++index) {
            if(summaries[index].protocol == record->decoded.protocol &&
               summaries[index].id == record->decoded.source) break;
        }
        if(index == count) {
            if(count == summaries.size()) continue;
            summaries[index].protocol = record->decoded.protocol;
            summaries[index].id = record->decoded.source;
            ++count;
        }
    }

    for(std::size_t offset = 0; offset < store.size(); ++offset) {
        const FrameRecord *record = store.at(offset);
        if(record == nullptr) continue;

        std::size_t index = 0;
        for(; index < count; ++index) {
            if(summaries[index].protocol == record->decoded.protocol &&
               summaries[index].id == record->decoded.source) break;
        }
        if(index == count) continue;

        LiveNodeSummary &summary = summaries[index];
        if(contributesToNodeSummary(*record) && frameIsFromAnotherNode(*record)) {
            summary.last_seen_us = record->raw.rf.timestamp_us;
            if (record->raw.rf.origin == FrameOrigin::Net) {
                summary.heard_via_net = true;
            } else {
                summary.heard_on_radio = true;
            }
            // A net-relayed frame carries no local measurement; writing its
            // zeros here would turn a neighbour's real signal history into
            // "+0.0" the moment one bridged frame arrived.
            if (record->raw.rf.hasField(RfFieldSnr)) {
                summary.latest_snr_x10 = record->raw.rf.snr_db_x10;
                summary.snr_sum_x10 += record->raw.rf.snr_db_x10;
            }
            if (record->raw.rf.hasField(RfFieldRssi)) {
                summary.latest_rssi_x10 = record->raw.rf.rssi_dbm_x10;
            }
            if (record->decoded.hasField(FieldHopStart) &&
                record->decoded.hop_start >= record->decoded.hop_limit) {
                const unsigned hops = record->decoded.hop_start - record->decoded.hop_limit;
                summary.hops = static_cast<std::uint8_t>(hops > 3U ? 3U : hops);
            }
            if(summary.frames != UINT16_MAX) ++summary.frames;
            {
                // A neighbour on a channel the operator holds the key for is
                // still a neighbour: its name, battery and position come from
                // the same read, whichever key opened the frame.
                MeshtasticPayload payload{};
                MeshtasticKeyState node_key{};
                if (read_frame_payload(*record, payload, node_key)) {
                    if (payload.has_battery_level) {
                        summary.battery_level = payload.battery_level;
                        summary.has_battery_level = true;
                    }
                    if (payload.has_voltage) {
                        summary.voltage = payload.voltage;
                        summary.has_voltage = true;
                    }
                    if (payload.has_channel_utilization) {
                        summary.channel_utilization = payload.channel_utilization;
                        summary.has_channel_utilization = true;
                    }
                    if (payload.has_temperature) {
                        summary.temperature_c = payload.temperature_c;
                        summary.has_temperature = true;
                    }
                    if (payload.has_position) {
                        summary.has_position = true;
                        summary.latitude_degrees = payload.latitude_degrees;
                        summary.longitude_degrees = payload.longitude_degrees;
                    }
                    if (payload.has_names && payload.short_name[0] != '\0') {
                        std::snprintf(summary.label, sizeof(summary.label), "%.8s",
                                      payload.short_name);
                    }
                }
            }
            if (summary.label[0] == '\0') {
                std::snprintf(summary.label, sizeof(summary.label), "%08lX",
                              static_cast<unsigned long>(summary.id));
            }
        } else if(contributesToExistingNodeCrcErrors(*record, summary.frames != 0U,
                                                     summary.protocol, summary.id)) {
            summary.crc_errors = incrementedNodeCrcErrorCount(summary.crc_errors);
        }
    }
    // MeshCore frames do not say who sent them; the people behind them are known
    // from their signed announcements instead. Newest first.
    if (chat_network == ChatNetwork::MeshCore && meshcore_chat() != nullptr) {
        const std::uint32_t now_ms = millis();
        std::array<bool, ::lilyshark::kMeshCoreContactCapacity> listed{};
        while (count < summaries.size()) {
            const ::lilyshark::MeshCoreContact *newest = nullptr;
            std::size_t newest_index = 0;
            for (std::size_t index = 0; index < listed.size(); ++index) {
                const ::lilyshark::MeshCoreContact *contact = meshcore_chat()->contactAt(index);
                if (contact == nullptr || listed[index] || !contact->heard_this_run) continue;
                if (newest == nullptr ||
                    now_ms - contact->last_heard_ms < now_ms - newest->last_heard_ms) {
                    newest = contact;
                    newest_index = index;
                }
            }
            if (newest == nullptr) break;
            listed[newest_index] = true;
            LiveNodeSummary &summary = summaries[count++];
            summary = LiveNodeSummary{};
            summary.protocol = ProtocolId::MeshCore;
            summary.id = newest->id();
            summary.heard_on_radio = true;
            summary.frames = 1U;
            summary.hops = newest->hops > 3U ? 3U : newest->hops;
            const std::uint64_t age_us =
                static_cast<std::uint64_t>(now_ms - newest->last_heard_ms) * 1000ULL;
            const std::uint64_t now_us = static_cast<std::uint64_t>(esp_timer_get_time());
            summary.last_seen_us = now_us > age_us ? now_us - age_us : 0ULL;
            summary.latest_snr_x10 = newest->snr_db_x10;
            summary.snr_sum_x10 = newest->snr_db_x10;
            summary.latest_rssi_x10 = newest->rssi_dbm_x10;
            summary.has_position = newest->has_location;
            summary.latitude_degrees = static_cast<double>(newest->latitude_micros) / 1e6;
            summary.longitude_degrees = static_cast<double>(newest->longitude_micros) / 1e6;
            std::snprintf(summary.label, sizeof(summary.label), "%.8s", newest->name);
        }
    }
    // The internet's rumours fill whatever slots the radio's own hearings
    // left free -- never the other way around, and a node the radio heard is
    // never duplicated by its rumour.
    for (const NetRumourNode &rumour : net_rumour_nodes) {
        if (rumour.id == 0U) continue;
        if (count >= summaries.size()) break;
        bool known = false;
        for (std::size_t index = 0; index < count; ++index) {
            if (summaries[index].id == rumour.id) { known = true; break; }
        }
        if (known) continue;
        LiveNodeSummary &summary = summaries[count++];
        summary = LiveNodeSummary{};
        summary.protocol = ProtocolId::Meshtastic;
        summary.id = rumour.id;
        summary.heard_via_net = true;
        summary.has_position = true;
        summary.latitude_degrees = rumour.latitude_degrees;
        summary.longitude_degrees = rumour.longitude_degrees;
        summary.last_seen_us = static_cast<std::uint64_t>(rumour.heard_ms) * 1000ULL;
        std::snprintf(summary.label, sizeof(summary.label), "%.8s", rumour.label);
    }
    return count;
}

const FrameRecord *find_live_frame(std::uint64_t sequence,
                                   std::size_t *offset_from_newest = nullptr) noexcept
{
    const auto &store = capture_runtime.frames();
    for(std::size_t offset = 0; offset < store.size(); ++offset) {
        const FrameRecord *record = store.newest(offset);
        if(record != nullptr && record->sequence == sequence) {
            if(offset_from_newest != nullptr) *offset_from_newest = offset;
            return record;
        }
    }
    return nullptr;
}

std::size_t resolve_traffic_selection() noexcept
{
    const auto &store = capture_runtime.frames();
    const TrafficFilterSnapshot filtered = trafficFilterSnapshot(store, traffic_filter);
    if(filtered.matching_frames == 0U) {
        traffic_selected_sequence = 0;
        return 0;
    }

    if(traffic_selected_sequence != 0U) {
        for(std::size_t offset = 0U; offset < filtered.matching_frames; ++offset) {
            const FrameRecord *candidate = newestMatchingFrame(store, traffic_filter, offset);
            if(candidate != nullptr && candidate->sequence == traffic_selected_sequence) {
                return offset;
            }
        }
    }

    const std::size_t selected_offset = traffic_selected_sequence == 0U
        ? 0U : filtered.matching_frames - 1U;
    const FrameRecord *fallback = newestMatchingFrame(store, traffic_filter, selected_offset);
    traffic_selected_sequence = fallback == nullptr ? 0 : fallback->sequence;
    return selected_offset;
}

bool move_traffic_selection(int direction) noexcept
{
    const auto &store = capture_runtime.frames();
    const TrafficFilterSnapshot filtered = trafficFilterSnapshot(store, traffic_filter);
    if(filtered.matching_frames == 0U) return false;

    std::size_t selected_offset = resolve_traffic_selection();
    if(direction > 0) {
        selected_offset = (selected_offset + 1U) % filtered.matching_frames;
    } else if(direction < 0) {
        selected_offset = selected_offset == 0U ? filtered.matching_frames - 1U
                                                 : selected_offset - 1U;
    } else {
        return false;
    }
    const FrameRecord *selected = newestMatchingFrame(store, traffic_filter, selected_offset);
    if(selected == nullptr) return false;
    traffic_selected_sequence = selected->sequence;
    return true;
}

bool live_node_matches(const LiveNodeSummary &node, ProtocolId protocol,
                       std::uint32_t id) noexcept
{
    return node.protocol == protocol && node.id == id;
}

std::size_t resolve_node_selection(const std::array<LiveNodeSummary, 8> &live_nodes,
                                   std::size_t count) noexcept
{
    if(count == 0) {
        node_selection_valid = false;
        return 0;
    }
    if(node_selection_valid) {
        for(std::size_t index = 0; index < count; ++index) {
            if(live_node_matches(live_nodes[index], node_selected_protocol, node_selected_id)) {
                return index;
            }
        }
    }
    node_selected_protocol = live_nodes[0].protocol;
    node_selected_id = live_nodes[0].id;
    node_selection_valid = true;
    return 0;
}

bool move_node_selection(int direction) noexcept
{
    std::array<LiveNodeSummary, 8> live_nodes{};
    const std::size_t count = collect_live_nodes(live_nodes);
    if(count == 0) return false;

    std::size_t selected_index = resolve_node_selection(live_nodes, count);
    if(direction > 0) {
        selected_index = (selected_index + 1) % count;
    } else if(direction < 0) {
        selected_index = selected_index == 0 ? count - 1 : selected_index - 1;
    } else {
        return false;
    }
    node_selected_protocol = live_nodes[selected_index].protocol;
    node_selected_id = live_nodes[selected_index].id;
    node_selection_valid = true;
    if (selected_index < nodes_scroll_offset) nodes_scroll_offset = selected_index;
    if (selected_index >= nodes_scroll_offset + kNodesVisible) {
        nodes_scroll_offset = selected_index + 1U - kNodesVisible;
    }
    return true;
}

bool select_current_frame_for_detail() noexcept
{
    const auto &store = capture_runtime.frames();
    if(store.empty()) return false;
    const FrameRecord *record = newestMatchingFrame(
        store, traffic_filter, resolve_traffic_selection());
    if(record == nullptr) return false;
    packet_detail_sequence = record->sequence;
    packet_detail_byte_offset = 0U;
    return true;
}

bool select_current_node_for_detail() noexcept
{
    std::array<LiveNodeSummary, 8> live_nodes{};
    const std::size_t count = collect_live_nodes(live_nodes);
    if(count == 0) return false;
    const LiveNodeSummary &node = live_nodes[resolve_node_selection(live_nodes, count)];
    node_detail_protocol = node.protocol;
    node_detail_id = node.id;
    node_detail_selection_valid = true;
    return true;
}

lv_color_t node_age_color(std::uint64_t timestamp_us) noexcept
{
    const std::uint64_t now_us = static_cast<std::uint64_t>(esp_timer_get_time());
    return node_age_color_seconds(
        now_us > timestamp_us ? (now_us - timestamp_us) / 1000000ULL : 0);
}

void format_age(char *output, std::size_t capacity, std::uint64_t timestamp_us) noexcept
{
    const std::uint64_t now_us = static_cast<std::uint64_t>(esp_timer_get_time());
    const std::uint64_t age_seconds = now_us > timestamp_us ? (now_us - timestamp_us) / 1000000ULL : 0;
    if(age_seconds < 60) {
        std::snprintf(output, capacity, "%lluS", static_cast<unsigned long long>(age_seconds));
    } else if(age_seconds < 3600) {
        std::snprintf(output, capacity, "%lluM", static_cast<unsigned long long>(age_seconds / 60ULL));
    } else {
        std::snprintf(output, capacity, "%lluH", static_cast<unsigned long long>(age_seconds / 3600ULL));
    }
}

void draw_live_node_history(lv_obj_t *parent, const LiveNodeSummary &node, lv_coord_t x,
                            lv_coord_t y, lv_coord_t width, lv_coord_t height,
                            bool use_rssi = false,
                            lv_color_t color = theme::lime()) noexcept
{
    int values[64]{};
    std::size_t sample_count = 0;
    const auto &store = capture_runtime.frames();
    for(std::size_t index = 0; index < store.size() && sample_count < 64U; ++index) {
        const FrameRecord *record = store.at(index);
        if(record != nullptr && record->decoded.hasField(FieldSource) &&
           record->decoded.protocol == node.protocol && record->decoded.source == node.id) {
            values[sample_count++] = use_rssi ? record->raw.rf.rssi_dbm_x10
                                              : record->raw.rf.snr_db_x10;
        }
    }
    if(sample_count == 0) return;
    const int low = use_rssi ? -1250 : -250;
    const int high = use_rssi ? -800 : 50;
    if (width >= 160) {
        draw_field_plot(parent, use_rssi ? 1 : 0, x, y, width, height, values, sample_count,
                        low, high, color, theme::text(), !use_rssi);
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
#endif

} // namespace
