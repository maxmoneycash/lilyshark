#pragma once

// The list of nodes heard, and this deck's own row in it.

#include "../drawing.h"
#include "../layout.h"
#include "../map/geometry.h"
#include "../nodes.h"
#include "../radio_labels.h"
#include "../simulator/traffic.h"
#include "../state.h"

namespace {

void sync_nodes_scroll(std::size_t selected, std::size_t count) noexcept
{
    if (count <= kNodesVisible) {
        nodes_scroll_offset = 0;
        return;
    }
    if (selected < nodes_scroll_offset) nodes_scroll_offset = selected;
    if (selected >= nodes_scroll_offset + kNodesVisible) {
        nodes_scroll_offset = selected + 1U - kNodesVisible;
    }
    if (nodes_scroll_offset + kNodesVisible > count) {
        nodes_scroll_offset = count - kNodesVisible;
    }
}

void draw_nodes_empty(lv_obj_t *parent) noexcept
{
    draw_outline_rect(parent, 8, 70, 304, 88, theme::pink());
    put_label(parent, "NO NODES HEARD", 16, 86, theme::pink(), &font_pixel_6x8);
    put_label(parent, "STAY ON THIS PROFILE. NAMES APPEAR AFTER", 16, 108,
              theme::text_muted(), &font_pixel_6x8);
    put_label(parent, "A NODE ANNOUNCES OR SENDS A CHAT.", 16, 124,
              theme::text_muted(), &font_pixel_6x8);
}

void draw_nodes_range_footer(lv_obj_t *parent, std::size_t first, std::size_t visible,
                             std::size_t count) noexcept
{
    if (count <= kNodesVisible) return;
    char line[24]{};
    std::snprintf(line, sizeof(line), "%u-%u / %u",
                  static_cast<unsigned>(first + 1U),
                  static_cast<unsigned>(first + visible),
                  static_cast<unsigned>(count));
    theme::rect(parent, 0, kNodesFooterY, 320, 20, lv_color_hex(0x050808));
    put_label(parent, line, 8, kNodesFooterY + 6, theme::pink(), &font_pixel_6x8);
    draw_up_down_chips(parent, kNodesFooterY + 4, first > 0U, first + visible < count);
}

/// The local device, pinned above the peers. It is deliberately not part of
/// the selectable list — you cannot message yourself, and a self entry mixed
/// into the peer rows was what made every device look like it had a twin.
void draw_this_device_row(lv_obj_t *parent) noexcept
{
    constexpr lv_coord_t y = 46;
    theme::rect(parent, 0, y - 2, 320, 20, lv_color_hex(0x101820));
    theme::rect(parent, 0, y - 2, 3, 20, theme::cyan());

    char call[16]{};
#if defined(LILYSHARK_DEVICE)
    char short_name[8]{};
    formatLocalMeshtasticShortName(short_name, sizeof(short_name));
    std::snprintf(call, sizeof(call), "%s", short_name);
#else
    std::snprintf(call, sizeof(call), "LILY");
#endif
    put_clipped_label(parent, call, 8, y, 76, theme::cyan(), &font_mono_10);
    put_label(parent, "YOU", 88, y, theme::cyan(), &font_mono_10);
    put_label(parent, "NOW", 146, y, theme::text_muted(), &font_mono_10);
    put_label(parent, "--", 184, y, theme::text_muted(), &font_mono_10);

#if defined(LILYSHARK_DEVICE)
    const GpsStatus &self_gps = hardware_status.snapshot().gps;
    const bool fixed = self_gps.state == GpsState::Fix && self_gps.position_valid;
#else
    const bool fixed = app_settings.gps_enabled;
#endif
    put_label(parent, fixed ? "HERE" : "--", 226, y, theme::cyan(), &font_mono_10);
    // The identity moves right of the range column: "HERE" is four mono-10
    // characters and ran straight through an id line that started at 240.
    char id_line[20]{};
#if defined(LILYSHARK_DEVICE)
    std::snprintf(id_line, sizeof(id_line), "!%08lx",
                  static_cast<unsigned long>(localMeshtasticNodeNum()));
#else
    std::snprintf(id_line, sizeof(id_line), "!4b01a2e0");
#endif
    put_clipped_label(parent, id_line, 258, y, 56, theme::text_muted(), &font_pixel_6x8);
    theme::rule_line(parent, 6, y + 18, 308, 1, theme::cyan());
}

void build_nodes(lv_obj_t * parent)
{
#if defined(LILYSHARK_DEVICE)
    {
    add_status_bar(parent, "NODES");
    put_label(parent, "CALL", 8, 27, theme::pink(), &font_pixel_6x8);
    put_label(parent, "PROTO", 88, 27, theme::pink(), &font_pixel_6x8);
    put_label(parent, "LAST", 146, 27, theme::pink(), &font_pixel_6x8);
    put_label(parent, "SNR", 186, 27, theme::pink(), &font_pixel_6x8);
    put_label(parent, "RANGE", 224, 27, theme::pink(), &font_pixel_6x8);
    theme::rule_line(parent, 6, 43, 308, 1, theme::pink());
    draw_this_device_row(parent);

    std::array<LiveNodeSummary, 8> live_nodes{};
    const std::size_t count = collect_live_nodes(live_nodes);
    if(count == 0) {
        draw_nodes_empty(parent);
        return;
    }

    const std::size_t selected_index = resolve_node_selection(live_nodes, count);
    sync_nodes_scroll(selected_index, count);
    const std::size_t first = nodes_scroll_offset;
    const std::size_t visible = (count - first) < kNodesVisible ? (count - first) : kNodesVisible;
    for(std::size_t index = 0; index < visible; ++index) {
        const std::size_t node_index = first + index;
        const lv_coord_t y = kNodesFirstY + static_cast<lv_coord_t>(index) * kNodesRowH;
        const bool selected = node_index == selected_index;
        if(selected) {
            theme::rect(parent, 0, y - 2, 320, kNodesRowH, lv_color_hex(0x0C1A18));
            theme::rect(parent, 0, y - 2, 3, kNodesRowH, theme::pink());
        }
        const lv_color_t value_color = selected ? theme::pink() : theme::text();
        char age[10]{};
        char snr[10]{};
        format_age(age, sizeof(age), live_nodes[node_index].last_seen_us);
        // A node we have never heard on our own radio has no signal to report,
        // and printing one would present somebody else's reception as ours.
        const bool net_only = live_nodes[node_index].heard_via_net &&
                              !live_nodes[node_index].heard_on_radio;
        if (net_only) {
            std::snprintf(snr, sizeof(snr), "NET");
        } else {
            std::snprintf(snr, sizeof(snr), "%+.1f",
                          static_cast<double>(live_nodes[node_index].latest_snr_x10) / 10.0);
        }
        put_clipped_label(parent,
                          live_nodes[node_index].label[0] != '\0' ? live_nodes[node_index].label : "NODE",
                          8, y, 76, value_color, &font_mono_10);
        put_label(parent, home_protocol_tag(live_nodes[node_index].protocol), 88, y,
                  selected ? theme::pink() : theme::cyan(), &font_mono_10);
        put_label(parent, age, 146, y,
                  node_age_color(live_nodes[node_index].last_seen_us), &font_mono_10);
        put_label(parent, snr, 184, y,
                  net_only ? theme::cyan()
                           : (selected ? theme::pink() : theme::lime()), &font_mono_10);
        // How far away a neighbour is, not merely whether they said. In the
        // field that is the question this screen exists to answer.
        char range[12]{};
        {
            const GpsStatus &here = hardware_status.snapshot().gps;
            if (here.state == GpsState::Fix && here.position_valid &&
                live_nodes[node_index].has_position) {
                double east_m = 0.0;
                double north_m = 0.0;
                field_local_meters(here.latitude_degrees, here.longitude_degrees,
                                   live_nodes[node_index].latitude_degrees,
                                   live_nodes[node_index].longitude_degrees, east_m, north_m);
                format_map_range(range, sizeof(range), std::hypot(east_m, north_m));
            } else {
                std::snprintf(range, sizeof(range), "--");
            }
        }
        put_label(parent, range, 226, y,
                  selected ? theme::pink() : theme::text(), &font_mono_10);
        draw_live_node_history(parent, live_nodes[node_index], 268, y, 44, 14, false,
                               selected ? theme::pink() : theme::lime());
        theme::rule_line(parent, 6, y + 18, 308, 1, theme::grid());
    }
    draw_nodes_range_footer(parent, first, visible, count);
    return;
    }
#else
    add_simulator_live_status_bar(parent, "NODES");
    put_label(parent, "CALL", 8, 27, theme::pink(), &font_pixel_6x8);
    put_label(parent, "PROTO", 88, 27, theme::pink(), &font_pixel_6x8);
    put_label(parent, "LAST", 146, 27, theme::pink(), &font_pixel_6x8);
    put_label(parent, "SNR", 186, 27, theme::pink(), &font_pixel_6x8);
    put_label(parent, "RANGE", 224, 27, theme::pink(), &font_pixel_6x8);
    theme::rule_line(parent, 6, 43, 308, 1, theme::pink());
    draw_this_device_row(parent);

    const std::size_t count = simulator_established_node_count();
    if(count == 0U) {
        draw_nodes_empty(parent);
        return;
    }
    const std::size_t selected_index = resolve_simulator_node_selection();
    sync_nodes_scroll(selected_index, count);
    const std::size_t first = nodes_scroll_offset;
    const std::size_t visible = (count - first) < kNodesVisible ? (count - first) : kNodesVisible;
    for(std::size_t index = 0U; index < visible; ++index) {
        const std::size_t node_index = first + index;
        std::size_t raw_index = 0;
        const simulator::NodeSnapshot *node_pointer =
            simulator_established_node(node_index, &raw_index);
        if(node_pointer == nullptr) continue;
        const simulator::NodeSnapshot &node = *node_pointer;
        const lv_coord_t y = kNodesFirstY + static_cast<lv_coord_t>(index) * kNodesRowH;
        const bool selected = node_index == selected_index;
        if(selected) {
            theme::rect(parent, 0, y - 2, 320, kNodesRowH, lv_color_hex(0x0C1A18));
            theme::rect(parent, 0, y - 2, 3, kNodesRowH, theme::pink());
        }
        const lv_color_t value_color = selected ? theme::pink() : theme::text();
        char age[10]{};
        char snr[10]{};
        format_simulator_age(age, sizeof(age), node.last_seen_seconds);
        std::snprintf(snr, sizeof(snr), "%+.1f",
                      static_cast<double>(node.latest_snr_db_x10) / 10.0);
        put_clipped_label(parent, nodes[node_index % nodes.size()].name, 8, y, 76,
                          value_color, &font_mono_10);
        put_label(parent, simulator_protocol_label(node.protocol), 88, y,
                  selected ? theme::pink() : theme::cyan(), &font_mono_10);
        put_label(parent, age, 146, y, node_age_color_seconds(node.last_seen_seconds),
                  &font_mono_10);
        put_label(parent, snr, 184, y,
                  selected ? theme::pink() : theme::lime(), &font_mono_10);
        char range[12]{};
        double pin_lat = 0.0;
        double pin_lon = 0.0;
        if (field_peer_fix(raw_index, pin_lat, pin_lon)) {
            double you_lat = 0.0;
            double you_lon = 0.0;
            simulator_you_latlon(you_lat, you_lon);
            double east_m = 0.0;
            double north_m = 0.0;
            field_local_meters(you_lat, you_lon, pin_lat, pin_lon, east_m, north_m);
            format_map_range(range, sizeof(range), std::hypot(east_m, north_m));
        } else {
            std::snprintf(range, sizeof(range), "--");
        }
        put_label(parent, range, 226, y,
                  selected ? theme::pink() : theme::text(), &font_mono_10);
        draw_simulator_node_history(parent, node, 268, y, 44, 14,
                                    selected ? theme::pink() :
                                    (node.active ? theme::lime() : theme::text_muted()));
        theme::rule_line(parent, 6, y + 18, 308, 1, theme::grid());
    }
    draw_nodes_range_footer(parent, first, visible, count);
#endif
}

} // namespace
