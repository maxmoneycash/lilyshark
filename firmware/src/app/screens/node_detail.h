#pragma once

// One node: its signal, its position, and the way into a chat with it.

#include "../drawing.h"
#include "../layout.h"
#include "../map/geometry.h"
#include "../nodes.h"
#include "../radio_labels.h"
#include "../simulator/traffic.h"
#include "../state.h"
#include "../view_options.h"

namespace {

void build_node_detail(lv_obj_t * parent)
{
#if defined(LILYSHARK_DEVICE)
    {
    add_status_bar(parent, "NODE");
    std::array<LiveNodeSummary, 8> live_nodes{};
    const std::size_t count = collect_live_nodes(live_nodes);
    if(count == 0) {
        put_label(parent, "NO NODE SELECTED", 16, 90, theme::pink(), &font_pixel_6x8);
        put_label(parent, "CAPTURE A DECODED SOURCE FIRST", 16, 111,
                  theme::text_muted(), &font_pixel_6x8);
        draw_back_strip(parent);
        return;
    }

    if(!node_detail_selection_valid) {
        const LiveNodeSummary &selected = live_nodes[resolve_node_selection(live_nodes, count)];
        node_detail_protocol = selected.protocol;
        node_detail_id = selected.id;
        node_detail_selection_valid = true;
    }
    const LiveNodeSummary *selected_node = nullptr;
    for(std::size_t index = 0; index < count; ++index) {
        if(live_node_matches(live_nodes[index], node_detail_protocol, node_detail_id)) {
            selected_node = &live_nodes[index];
            break;
        }
    }
    if(selected_node == nullptr) {
        put_label(parent, "SELECTED NODE EXPIRED", 16, 90, theme::fault(), &font_pixel_6x8);
        put_label(parent, "ITS FRAMES LEFT THE CAPTURE BUFFER", 16, 108,
                  theme::text_muted(), &font_pixel_6x8);
        draw_back_strip(parent);
        return;
    }

    const LiveNodeSummary &node = *selected_node;
    char line[72]{};
    char age[12]{};
    format_age(age, sizeof(age), node.last_seen_us);
    put_label(parent, node.label[0] != '\0' ? node.label : "NODE", 8, 24,
              theme::text(), &font_pixel_18x24);
    std::snprintf(line, sizeof(line), "%08lX  %s  HEARD %s AGO  %u PACKETS",
                  static_cast<unsigned long>(node.id), home_protocol_tag(node.protocol), age,
                  static_cast<unsigned>(node.frames));
    put_label(parent, line, 9, 50, theme::text_muted(), &font_pixel_6x8);
    draw_outline_rect(parent, kNodeChatX, kNodeActionY, kNodeActionW, kNodeActionH, theme::pink());
    put_label(parent, "MESSAGE", kNodeChatX + 8, kNodeActionY + 5, theme::pink(), &font_pixel_6x8);
    draw_outline_rect(parent, kNodeMapX, kNodeActionY, kNodeActionW, kNodeActionH,
                      node.has_position ? theme::pink() : theme::text_muted());
    put_label(parent, "MAP", kNodeMapX + 11, kNodeActionY + 5,
              node.has_position ? theme::pink() : theme::text_muted(), &font_pixel_6x8);
    if (node.has_position) {
        const GpsStatus &gps = hardware_status.snapshot().gps;
        const bool have_you = gps.state == GpsState::Fix && gps.position_valid;
        draw_node_fix_strip(parent, node.latitude_degrees, node.longitude_degrees,
                            have_you, gps.latitude_degrees, gps.longitude_degrees);
    }
    theme::rule_line(parent, 6, 84, 308, 1, theme::pink());

    put_label(parent, "SNR", 8, 88, theme::pink(), &font_pixel_6x8);
    std::snprintf(line, sizeof(line), "%+.1f  AVG %+.1f",
                  static_cast<double>(node.latest_snr_x10) / 10.0,
                  node.frames == 0 ? 0.0 : static_cast<double>(node.snr_sum_x10) /
                      (10.0 * static_cast<double>(node.frames)));
    put_label(parent, line, 36, 88, theme::lime(), &font_mono_10);
    draw_live_node_history(parent, node, 8, 98, 304, 46);
    put_label(parent, "RSSI", 8, 146, theme::pink(), &font_pixel_6x8);
    std::snprintf(line, sizeof(line), "%.1f  CRC %u",
                  static_cast<double>(node.latest_rssi_x10) / 10.0,
                  static_cast<unsigned>(node.crc_errors));
    put_label(parent, line, 42, 146,
              node.crc_errors == 0 ? theme::cyan() : theme::fault(), &font_mono_10);
    draw_live_node_history(parent, node, 8, 156, 304, 44, true);
    draw_node_detail_axis_chips(parent);
    // What the peer says about itself, when it has said anything. Every field
    // is separately optional -- a node reporting voltage but no percentage is
    // ordinary, and printing 0% for it would invent a reading.
    {
        char telem[56]{};
        std::size_t used = 0;
        if (node.has_battery_level) {
            used += static_cast<std::size_t>(std::snprintf(
                telem + used, sizeof(telem) - used, "BAT %u%%",
                static_cast<unsigned>(node.battery_level)));
        }
        if (node.has_voltage && used < sizeof(telem)) {
            used += static_cast<std::size_t>(std::snprintf(
                telem + used, sizeof(telem) - used, "%s%.2fV", used ? "  " : "",
                static_cast<double>(node.voltage)));
        }
        if (node.has_channel_utilization && used < sizeof(telem)) {
            used += static_cast<std::size_t>(std::snprintf(
                telem + used, sizeof(telem) - used, "%sCH %.0f%%", used ? "  " : "",
                static_cast<double>(node.channel_utilization)));
        }
        if (node.has_temperature && used < sizeof(telem)) {
            (void)std::snprintf(telem + used, sizeof(telem) - used, "%s%.0fC",
                                used ? "  " : "", static_cast<double>(node.temperature_c));
        }
        if (telem[0] != '\0') {
            put_label(parent, "REPORTS", 8, 202, theme::pink(), &font_pixel_6x8);
            put_clipped_label(parent, telem, 60, 202, 252, theme::text(), &font_mono_10);
        }
    }
    draw_back_strip(parent);
    return;
    }
#else
    add_simulator_live_status_bar(parent, "NODE");
    const simulator::NodeSnapshot *selected_node = simulator_node_detail_selection_valid
        ? simulator_established_node_by_id(simulator_node_detail_id) : nullptr;
    if(selected_node == nullptr) {
        put_label(parent, "NO NODE SELECTED", 16, 90,
                  theme::pink(), &font_pixel_6x8);
        put_label(parent, "WAIT FOR A FRAME WITH A STABLE SOURCE", 16, 111,
                  theme::text_muted(), &font_pixel_6x8);
        draw_back_strip(parent);
        return;
    }
    const simulator::NodeSnapshot &live_node = *selected_node;
    char node_line[72]{};
    char age[10]{};
    format_simulator_age(age, sizeof(age), live_node.last_seen_seconds);
    const char *callsign = "NODE";
    for (std::size_t index = 0; index < simulator::kNodeCount; ++index) {
        if (simulator_live_telemetry.nodes().nodes[index].id != live_node.id) continue;
        callsign = nodes[index % nodes.size()].name;
        break;
    }
    put_label(parent, callsign, 8, 24, theme::text(), &font_pixel_18x24);
    std::snprintf(node_line, sizeof(node_line), "%08lX  %s  HEARD %s AGO  %u PACKETS",
                  static_cast<unsigned long>(live_node.id),
                  simulator_protocol_label(live_node.protocol), age,
                  static_cast<unsigned>(live_node.frame_count));
    put_label(parent, node_line, 9, 50, theme::text_muted(), &font_pixel_6x8);
    draw_outline_rect(parent, kNodeChatX, kNodeActionY, kNodeActionW, kNodeActionH, theme::pink());
    put_label(parent, "MESSAGE", kNodeChatX + 8, kNodeActionY + 5, theme::pink(), &font_pixel_6x8);
    draw_outline_rect(parent, kNodeMapX, kNodeActionY, kNodeActionW, kNodeActionH, theme::pink());
    put_label(parent, "MAP", kNodeMapX + 11, kNodeActionY + 5, theme::pink(), &font_pixel_6x8);
    {
        double fix_lat = 0.0;
        double fix_lon = 0.0;
        if (simulator_node_fix(live_node, fix_lat, fix_lon)) {
            double you_lat = 0.0;
            double you_lon = 0.0;
            const bool have_you = app_settings.gps_enabled;
            if (have_you) simulator_you_latlon(you_lat, you_lon);
            draw_node_fix_strip(parent, fix_lat, fix_lon, have_you, you_lat, you_lon);
        }
    }
    theme::rule_line(parent, 6, 84, 308);

    put_label(parent, "SNR", 8, 88, theme::pink(), &font_pixel_6x8);
    std::snprintf(node_line, sizeof(node_line), "%+.1f  AVG %+.1f",
                  static_cast<double>(live_node.latest_snr_db_x10) / 10.0,
                  static_cast<double>(live_node.mean_snr_db_x10) / 10.0);
    put_label(parent, node_line, 36, 88, theme::lime(), &font_mono_10);
    draw_simulator_node_history(parent, live_node, 8, 98, 304, 46, theme::lime());
    put_label(parent, "RSSI", 8, 146, theme::pink(), &font_pixel_6x8);
    std::snprintf(node_line, sizeof(node_line), "%.1f  CRC %u",
                  static_cast<double>(live_node.latest_rssi_dbm_x10) / 10.0,
                  static_cast<unsigned>(live_node.crc_errors));
    put_label(parent, node_line, 42, 146,
              live_node.crc_errors == 0U ? theme::cyan() : theme::fault(), &font_mono_10);
    draw_simulator_node_history(parent, live_node, 8, 156, 304, 44,
                                theme::cyan(), true);
    draw_node_detail_axis_chips(parent);
    draw_back_strip(parent);
#endif
}

} // namespace
