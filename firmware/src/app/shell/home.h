#pragma once

// Home.

#include "../drawing.h"
#include "../layout.h"
#include "../map/geometry.h"
#include "../nodes.h"
#include "../radio_labels.h"
#include "../simulator/traffic.h"
#include "../state.h"
#include "../view_options.h"

namespace {

void draw_home_signal_bars(lv_obj_t *parent, lv_coord_t x, lv_coord_t y,
                           int rssi_dbm) noexcept
{
    const int filled = plot_scale(rssi_dbm, -130, -70, 13);
    for (int index = 0; index < 12; ++index) {
        const lv_coord_t height = static_cast<lv_coord_t>(4 + index * 2);
        theme::rect(parent, x + static_cast<lv_coord_t>(index) * 4, y + 26 - height, 3, height,
                    index < filled ? theme::pink() : lv_color_hex(0x1A1216));
    }
}

void draw_home_meter(lv_obj_t *parent, lv_coord_t x, lv_coord_t y, int rssi_dbm) noexcept
{
    constexpr int kH = 60;
    theme::rect(parent, x, y, 12, kH, lv_color_hex(0x040C0B));
    const int fill = plot_scale(rssi_dbm, -130, -70, kH);
    if (fill > 0) {
        theme::rect(parent, x + 2, y + kH - fill, 8, static_cast<lv_coord_t>(fill),
                    theme::pink());
        theme::rect(parent, x + 2, y + kH - fill, 8, 1, theme::text());
    }
    for (int tick = 1; tick < 6; ++tick) {
        theme::rect(parent, x, y + (tick * kH) / 6, 12, 1, lv_color_hex(0x142826));
    }
}

void draw_home_compass(lv_obj_t *parent, lv_coord_t cx, lv_coord_t cy,
                       bool have_heading, double bearing_deg) noexcept
{
    constexpr lv_coord_t radius = 18;
    draw_map_ring(parent, cx, cy, radius, theme::pink());
    draw_map_ring(parent, cx, cy, radius - 1, lv_color_hex(0x180810));
    for (int tick = 0; tick < 8; ++tick) {
        const double rad = static_cast<double>(tick) * 0.7853981633974483;
        const bool major = (tick % 2) == 0;
        const double inner = major ? 13.0 : 16.0;
        const lv_coord_t x0 = cx + static_cast<lv_coord_t>(std::lround(std::sin(rad) * inner));
        const lv_coord_t y0 = cy - static_cast<lv_coord_t>(std::lround(std::cos(rad) * inner));
        const lv_coord_t x1 = cx + static_cast<lv_coord_t>(std::lround(std::sin(rad) * radius));
        const lv_coord_t y1 = cy - static_cast<lv_coord_t>(std::lround(std::cos(rad) * radius));
        draw_map_segment(parent, x0, y0, x1, y1, major ? theme::text() : theme::grid());
    }
    put_label(parent, "N", cx - 3, cy - radius - 8, theme::text(), &font_pixel_6x8);
    if (!have_heading) {
        theme::rect(parent, cx - 1, cy - 6, 3, 8, theme::grid());
        return;
    }
    const double rad = bearing_deg * 0.017453292519943295;
    const double east = std::sin(rad);
    const double north = std::cos(rad);
    const lv_coord_t tip_x = cx + static_cast<lv_coord_t>(std::lround(east * 12.0));
    const lv_coord_t tip_y = cy - static_cast<lv_coord_t>(std::lround(north * 12.0));
    const lv_coord_t tail_x = cx - static_cast<lv_coord_t>(std::lround(east * 6.0));
    const lv_coord_t tail_y = cy + static_cast<lv_coord_t>(std::lround(north * 6.0));
    draw_map_segment(parent, tail_x, tail_y, tip_x, tip_y, theme::pink());
    // Scaled to the needle's own length before the chevron sees it. The
    // chevron refuses vectors shorter than one unit -- a sensible guard on the
    // map, where the units are metres and two nodes a metre apart have no
    // meaningful direction -- but the compass was handing it a unit vector,
    // whose length is mathematically exactly 1.0 and therefore lands on the
    // comparison itself. hypot(sin, cos) returns 1.0 under glibc and a hair
    // under it on Apple's libm, so the arrowhead drew on Linux and silently
    // did not on macOS. The chevron normalises what it is given, so scaling
    // changes nothing it draws -- only which side of the guard it starts on.
    draw_map_chevron(parent, tip_x, tip_y, east * 12.0, north * 12.0);
    char brg[6]{};
    std::snprintf(brg, sizeof(brg), "%03.0f", bearing_deg);
    put_label(parent, brg, cx - 9, cy + radius + 2, theme::pink(), &font_pixel_6x8);
}

void draw_home_rx_spark(lv_obj_t *parent, lv_coord_t x, lv_coord_t y,
                        lv_coord_t width, lv_coord_t height) noexcept
{
    int values[64]{};
    std::size_t count = 0;
#if defined(LILYSHARK_DEVICE)
    const auto &store = capture_runtime.frames();
    const std::size_t available = store.size() < 64U ? store.size() : 64U;
    for (std::size_t age = available; age > 0U && count < 64U; --age) {
        const FrameRecord *record = store.newest(age - 1U);
        values[count++] = record == nullptr ? -130 : record->raw.rf.rssi_dbm_x10 / 10;
    }
#else
    const simulator::TrafficSnapshot &traffic = simulator_live_telemetry.traffic();
    const std::size_t available = traffic.size < 64U ? traffic.size : 64U;
    for (std::size_t age = available; age > 0U && count < 64U; --age) {
        const simulator::TrafficSample *sample = traffic.newest(age - 1U);
        values[count++] = sample == nullptr ? -130 : sample->rssi_dbm_x10 / 10;
    }
#endif
    draw_field_plot(parent, 0, x, y, width, height, values, count, -130, -70,
                    theme::pink(), theme::text(), false);
}

void build_home(lv_obj_t * parent)
{
#if defined(LILYSHARK_DEVICE)
    add_status_bar(parent, "HOME");
#else
    add_simulator_live_status_bar(parent, "HOME");
#endif
    const RadioProfile &profile = shell_active_profile();
    char line[48]{};
    char rssi_text[12]{};
    char snr_text[12]{};
    char rx_name[16]{};
    char rx_age[16]{};
    char rx_proto[8]{};
    char rx_hops[12]{};
    char heard_text[12]{};
    char heard_names[4][12]{};
    char gps_text[12]{};
    char gps_lat[16]{};
    char gps_lon[16]{};
    char gps_sv[20]{};
    bool heading_ok = false;
    double heading_deg = 0.0;
    bool rx_fix_ok = false;
    double rx_range_m = 0.0;
    double rx_bearing_deg = 0.0;
    std::size_t heard_listed = 0;
    int rssi_dbm = -120;
    std::snprintf(rx_name, sizeof(rx_name), "--");
    std::snprintf(rx_age, sizeof(rx_age), "--");
    std::snprintf(rx_proto, sizeof(rx_proto), "--");
    std::snprintf(rx_hops, sizeof(rx_hops), "HOPS --");
    std::snprintf(rssi_text, sizeof(rssi_text), "--");
    std::snprintf(snr_text, sizeof(snr_text), "--");
    std::snprintf(gps_lat, sizeof(gps_lat), "--");
    std::snprintf(gps_lon, sizeof(gps_lon), "--");

#if defined(LILYSHARK_DEVICE)
    const bool listening = radio_service.status().receiving;
    const char *listen_label = app_settings.simulate_mode ? "SIMULATED" :
                               (listening ? "LISTENING" : "OFFLINE");
    const lv_color_t listen_color = app_settings.simulate_mode ? theme::amber() :
                                    (listening ? theme::pink() : theme::fault());
    std::array<LiveNodeSummary, 8> live_nodes{};
    const std::size_t node_count = collect_live_nodes(live_nodes);
    const auto &store = capture_runtime.frames();
    const FrameRecord *newest = store.newest(0);
    const FrameRecord *rx = nullptr;
    for (std::size_t age = 0; age < store.size(); ++age) {
        const FrameRecord *sample = store.newest(age);
        if (sample == nullptr) continue;
        if (sample->decoded.state == DecodeState::Unknown ||
            sample->decoded.state == DecodeState::Malformed) {
            continue;
        }
        if (!sample->decoded.hasField(FieldSource) ||
            sample->decoded.source == 0xffffffffU) {
            continue;
        }
        rx = sample;
        break;
    }
    if (rx == nullptr) rx = newest;
    if (rx != nullptr) {
        rssi_dbm = rx->raw.rf.rssi_dbm_x10 / 10;
        std::snprintf(rssi_text, sizeof(rssi_text), "%d", rssi_dbm);
        std::snprintf(snr_text, sizeof(snr_text), "%d", rx->raw.rf.snr_db_x10 / 10);
        std::snprintf(rx_proto, sizeof(rx_proto), "%s",
                      home_protocol_tag(rx->decoded.protocol));
        if (rx->decoded.hasField(FieldHopStart) &&
            rx->decoded.hop_start >= rx->decoded.hop_limit) {
            std::snprintf(rx_hops, sizeof(rx_hops), "HOPS %u",
                          static_cast<unsigned>(rx->decoded.hop_start -
                                                rx->decoded.hop_limit));
        }
        std::snprintf(rx_age, sizeof(rx_age), "NOW");
        for (std::size_t index = 0; index < node_count; ++index) {
            if (live_nodes[index].id != rx->decoded.source) continue;
            if (live_nodes[index].label[0] != '\0') {
                std::snprintf(rx_name, sizeof(rx_name), "%s", live_nodes[index].label);
            } else {
                std::snprintf(rx_name, sizeof(rx_name), "%08lX",
                              static_cast<unsigned long>(live_nodes[index].id));
            }
            format_age(rx_age, sizeof(rx_age), live_nodes[index].last_seen_us);
            break;
        }
        if (std::strcmp(rx_name, "--") == 0) {
            if (rx->decoded.hasField(FieldSource) &&
                rx->decoded.source != 0xffffffffU) {
                std::snprintf(rx_name, sizeof(rx_name), "%08lX",
                              static_cast<unsigned long>(rx->decoded.source));
            } else {
                std::snprintf(rx_name, sizeof(rx_name), "%s", rx_proto);
            }
        }
    }
    for (std::size_t index = 0; index < node_count && heard_listed < 4U; ++index) {
        if (live_nodes[index].label[0] != '\0') {
            std::snprintf(heard_names[heard_listed], sizeof(heard_names[heard_listed]),
                          "%s", live_nodes[index].label);
        } else {
            std::snprintf(heard_names[heard_listed], sizeof(heard_names[heard_listed]),
                          "%04lX", static_cast<unsigned long>(live_nodes[index].id & 0xffffU));
        }
        ++heard_listed;
    }
    const GpsStatus &gps = hardware_status.snapshot().gps;
    const char *gps_value = gps.state == GpsState::Fix ? "ON" :
                            (gps.state == GpsState::Searching ? "FINDING" : "OFF");
    std::snprintf(gps_text, sizeof(gps_text), "%s", gps_value);
    if (gps.state == GpsState::Fix && gps.position_valid) {
        std::snprintf(gps_lat, sizeof(gps_lat), "%.4f %c",
                      std::abs(gps.latitude_degrees),
                      gps.latitude_degrees >= 0.0 ? 'N' : 'S');
        std::snprintf(gps_lon, sizeof(gps_lon), "%.3f %c",
                      std::abs(gps.longitude_degrees),
                      gps.longitude_degrees >= 0.0 ? 'E' : 'W');
        if (gps.hdop > 0.05f) {
            char accuracy[12]{};
            format_map_range(accuracy, sizeof(accuracy),
                             map_fix_accuracy_m(gps.hdop, gps.satellites));
            std::snprintf(gps_sv, sizeof(gps_sv), "SAT %u  +/-%s",
                          static_cast<unsigned>(gps.satellites), accuracy);
        } else {
            std::snprintf(gps_sv, sizeof(gps_sv), "SAT %u",
                          static_cast<unsigned>(gps.satellites));
        }
        if (rx != nullptr) {
            for (std::size_t index = 0; index < node_count; ++index) {
                if (live_nodes[index].id != rx->decoded.source) continue;
                if (!live_nodes[index].has_position) break;
                double east_m = 0.0;
                double north_m = 0.0;
                field_local_meters(gps.latitude_degrees, gps.longitude_degrees,
                                   live_nodes[index].latitude_degrees,
                                   live_nodes[index].longitude_degrees,
                                   east_m, north_m);
                if (std::hypot(east_m, north_m) < 0.5) break;
                heading_ok = true;
                heading_deg = map_bearing_deg(east_m, north_m);
                rx_fix_ok = true;
                rx_range_m = std::hypot(east_m, north_m);
                rx_bearing_deg = heading_deg;
                break;
            }
        }
        if (!heading_ok && node_count > 0U) {
            const LiveNodeSummary &sel = live_nodes[resolve_node_selection(live_nodes, node_count)];
            if (sel.has_position) {
                double east_m = 0.0;
                double north_m = 0.0;
                field_local_meters(gps.latitude_degrees, gps.longitude_degrees,
                                   sel.latitude_degrees, sel.longitude_degrees,
                                   east_m, north_m);
                if (std::hypot(east_m, north_m) >= 0.5) {
                    heading_ok = true;
                    heading_deg = map_bearing_deg(east_m, north_m);
                }
            }
        }
    }
#else
    const char *listen_label = "LISTENING";
    const lv_color_t listen_color = theme::pink();
    const simulator::TrafficSnapshot &traffic = simulator_live_telemetry.traffic();
    const simulator::TrafficSample *newest = traffic.newest(0);
    const simulator::TrafficSample *rx = nullptr;
    for (std::size_t age = 0; age < traffic.size; ++age) {
        const simulator::TrafficSample *sample = traffic.newest(age);
        if (sample == nullptr) continue;
        if (sample->source_node == simulator::kNoNode) continue;
        if (sample->decode_outcome == simulator::SimulatedDecodeOutcome::Raw ||
            sample->decode_outcome == simulator::SimulatedDecodeOutcome::Malformed) {
            continue;
        }
        rx = sample;
        break;
    }
    if (rx == nullptr) rx = newest;
    const std::size_t node_count = simulator_established_node_count();
    if (rx != nullptr && traffic.size != 0U) {
        rssi_dbm = rx->rssi_dbm_x10 / 10;
        std::snprintf(rssi_text, sizeof(rssi_text), "%d", rssi_dbm);
        std::snprintf(snr_text, sizeof(snr_text), "%d", rx->snr_db_x10 / 10);
        const char *tag = "RF";
        if (rx->protocol == simulator::SimulatedProtocol::Meshtastic) tag = "MESH";
        else if (rx->protocol == simulator::SimulatedProtocol::MeshCore) tag = "MCORE";
        else if (rx->protocol == simulator::SimulatedProtocol::Reticulum) tag = "RNS";
        std::snprintf(rx_proto, sizeof(rx_proto), "%s", tag);
        std::snprintf(rx_hops, sizeof(rx_hops), "HOPS %u",
                      static_cast<unsigned>(rx->hops));
        std::snprintf(rx_age, sizeof(rx_age), "NOW");
        if (rx->source_node != simulator::kNoNode) {
            std::snprintf(rx_name, sizeof(rx_name), "%s",
                          simulator_node_name(rx->source_node));
            const simulator::NodeSnapshot &heard =
                simulator_live_telemetry.nodes().nodes[
                    rx->source_node % simulator::kNodeCount];
            format_simulator_age(rx_age, sizeof(rx_age), heard.last_seen_seconds);
        } else if (node_count > 0U) {
            const simulator::NodeSnapshot *node = simulator_established_node(0);
            if (node != nullptr) {
                std::snprintf(rx_name, sizeof(rx_name), "%s",
                              simulator_node_name(static_cast<std::uint8_t>(
                                  node->id % simulator::kNodeCount)));
            }
        }
    }
    for (std::size_t age = 0; age < traffic.size && heard_listed < 4U; ++age) {
        const simulator::TrafficSample *sample = traffic.newest(age);
        if (sample == nullptr || sample->source_node == simulator::kNoNode) continue;
        if (sample->decode_outcome == simulator::SimulatedDecodeOutcome::Raw ||
            sample->decode_outcome == simulator::SimulatedDecodeOutcome::Malformed) {
            continue;
        }
        const char *call = simulator_node_name(sample->source_node);
        bool seen = false;
        for (std::size_t prior = 0; prior < heard_listed; ++prior) {
            if (std::strcmp(heard_names[prior], call) == 0) {
                seen = true;
                break;
            }
        }
        if (seen) continue;
        std::snprintf(heard_names[heard_listed], sizeof(heard_names[heard_listed]),
                      "%s", call);
        ++heard_listed;
    }
    const char *gps_value = app_settings.gps_enabled ? "ON" : "OFF";
    std::snprintf(gps_text, sizeof(gps_text), "%s", gps_value);
    if (app_settings.gps_enabled) {
        std::snprintf(gps_lat, sizeof(gps_lat), "37.7749 N");
        std::snprintf(gps_lon, sizeof(gps_lon), "122.419 W");
        std::snprintf(gps_sv, sizeof(gps_sv), "SAT 11  +/-3M");
        if (rx != nullptr && rx->source_node != simulator::kNoNode) {
            double you_lat = 0.0;
            double you_lon = 0.0;
            double peer_lat = 0.0;
            double peer_lon = 0.0;
            simulator_you_latlon(you_lat, you_lon);
            if (field_peer_fix(rx->source_node % simulator::kNodeCount, peer_lat,
                               peer_lon)) {
                double east_m = 0.0;
                double north_m = 0.0;
                field_local_meters(you_lat, you_lon, peer_lat, peer_lon, east_m, north_m);
                if (std::hypot(east_m, north_m) >= 0.5) {
                    heading_ok = true;
                    heading_deg = map_bearing_deg(east_m, north_m);
                    rx_fix_ok = true;
                    rx_range_m = std::hypot(east_m, north_m);
                    rx_bearing_deg = heading_deg;
                }
            }
        }
        if (!heading_ok) {
            std::size_t raw_index = 0;
            const simulator::NodeSnapshot *sel =
                simulator_established_node(resolve_simulator_node_selection(), &raw_index);
            double peer_lat = 0.0;
            double peer_lon = 0.0;
            if (sel != nullptr && field_peer_fix(raw_index, peer_lat, peer_lon)) {
                double you_lat = 0.0;
                double you_lon = 0.0;
                simulator_you_latlon(you_lat, you_lon);
                double east_m = 0.0;
                double north_m = 0.0;
                field_local_meters(you_lat, you_lon, peer_lat, peer_lon, east_m, north_m);
                if (std::hypot(east_m, north_m) >= 0.5) {
                    heading_ok = true;
                    heading_deg = map_bearing_deg(east_m, north_m);
                }
            }
        }
    }
#endif

    add_scaled_wordmark(parent, 4, 24, 100);
    {
        const lv_coord_t listen_w =
            static_cast<lv_coord_t>(std::strlen(listen_label) * 6 + 8);
        draw_outline_rect(parent, 112, 28, listen_w, 14, listen_color);
        put_label(parent, listen_label, 116, 31, listen_color, &font_pixel_6x8);
    }
    put_clipped_label(parent, home_profile_tag(profile), 120, 48, 76, theme::text(),
                      &font_pixel_6x8);
    {
        char short_name[8]{};
        formatLocalMeshtasticShortName(short_name, sizeof(short_name));
        // "906.875  LORA" measured 78 px in a 76 px slot and clipped mid-glyph
        // to "LORf". Every frequency on this device is LoRa; the unit is the
        // part worth the pixels.
        std::snprintf(line, sizeof(line), "%.3f MHZ",
                      static_cast<double>(profile.center_frequency_hz) / 1000000.0);
        put_clipped_label(parent, line, 120, 60, 76, theme::text_muted(), &font_pixel_6x8);
        // Without this caption the button is four hex digits in a box, which
        // is exactly the kind of control nobody can guess the purpose of.
        put_label(parent, "CALL SIGN", 128, kHomeIdY + 6, theme::pink(), &font_pixel_6x8);
        draw_outline_rect(parent, kHomeIdX, kHomeIdY, kHomeIdW, kHomeIdH, theme::pink());
        const lv_coord_t id_w = static_cast<lv_coord_t>(std::strlen(short_name) * 6);
        put_label(parent, short_name, kHomeIdX + (kHomeIdW - id_w) / 2, kHomeIdY + 6,
                  theme::pink(), &font_pixel_6x8);
    }
    draw_outline_rect(parent, kHomeGearX, kHomeGearY, kHomeGearW, kHomeGearH, theme::pink());
    put_label(parent, "SETUP", kHomeGearX + 7, kHomeGearY + 6, theme::pink(), &font_pixel_6x8);
    draw_outline_rect(parent, kHomeHelpX, kHomeHelpY, kHomeHelpW, kHomeHelpH, theme::pink());
    put_label(parent, "HELP", kHomeHelpX + 4, kHomeHelpY + 6, theme::pink(), &font_pixel_6x8);

    draw_outline_rect(parent, 248, 24, 68, 68, theme::pink());
    put_label(parent, "RSSI", 252, 27, theme::pink(), &font_pixel_6x8);
    put_label(parent, rssi_text, 252, 36, theme::text(), &font_pixel_6x8);
    put_label(parent, "SNR", 252, 47, theme::pink(), &font_pixel_6x8);
    put_label(parent, snr_text, 252, 56, theme::text(), &font_pixel_6x8);
    std::snprintf(line, sizeof(line), "SF%u", profile.spreading_factor);
    put_label(parent, line, 252, 68, theme::text_muted(), &font_pixel_6x8);
    std::snprintf(line, sizeof(line), "%uK",
                  static_cast<unsigned>(profile.bandwidth_hz / 1000U));
    put_label(parent, line, 252, 78, theme::text_muted(), &font_pixel_6x8);
    draw_home_meter(parent, 302, 28, rssi_dbm);

    draw_outline_rect(parent, 4, 94, 312, 42, theme::pink());
    put_label(parent, "RX", 8, 96, theme::pink(), &font_pixel_6x8);
    draw_home_rx_spark(parent, 28, 96, 280, 38);
    draw_home_rx_axis_chips(parent);

    draw_outline_rect(parent, 4, 140, 102, 82, theme::pink());
    put_label(parent, "LAST RX", 8, 144, theme::pink(), &font_pixel_6x8);
    put_clipped_label(parent, rx_name, 8, 156, 92, theme::text(), &font_pixel_6x8);
    std::snprintf(line, sizeof(line), "%s  %s", rx_proto, rx_hops);
    put_clipped_label(parent, line, 8, 170, 92, theme::lime(), &font_pixel_6x8);
    if (rx_fix_ok) {
        char range[12]{};
        format_map_range(range, sizeof(range), rx_range_m);
        std::snprintf(line, sizeof(line), "%s  %03.0f", range, rx_bearing_deg);
        put_clipped_label(parent, line, 8, 184, 92, theme::pink(), &font_pixel_6x8);
    } else if (std::strcmp(rx_age, "NOW") == 0 || std::strcmp(rx_age, "--") == 0) {
        put_label(parent, rx_age, 8, 184, theme::text_muted(), &font_pixel_6x8);
    } else {
        std::snprintf(line, sizeof(line), "%s AGO", rx_age);
        put_label(parent, line, 8, 184, theme::text_muted(), &font_pixel_6x8);
    }
    draw_home_signal_bars(parent, 8, 196, rssi_dbm);

    draw_outline_rect(parent, 110, 140, 70, 82, theme::pink());
    std::snprintf(heard_text, sizeof(heard_text), "HEARD  %u",
                  static_cast<unsigned>(node_count));
    put_label(parent, heard_text, 114, 144, theme::pink(), &font_pixel_6x8);
    if (heard_listed == 0U) {
        put_label(parent, "NONE", 114, 168, theme::text_muted(), &font_pixel_6x8);
    } else {
        for (std::size_t index = 0; index < heard_listed; ++index) {
            put_clipped_label(parent, heard_names[index], 114,
                              156 + static_cast<lv_coord_t>(index) * 13, 62,
                              theme::text(), &font_pixel_6x8);
        }
        if (node_count > heard_listed) {
            std::snprintf(line, sizeof(line), "+%u",
                          static_cast<unsigned>(node_count - heard_listed));
            put_label(parent, line, 114, 208, theme::text_muted(), &font_pixel_6x8);
        }
    }

    draw_outline_rect(parent, 184, 140, 132, 82, theme::pink());
    put_label(parent, "GPS", 188, 144, theme::pink(), &font_pixel_6x8);
    put_label(parent, gps_text, 188, 154,
              std::strcmp(gps_text, "ON") == 0 ? theme::lime() :
                  (std::strcmp(gps_text, "FINDING") == 0 ? theme::amber() : theme::fault()),
              &font_pixel_18x24);
    put_label(parent, gps_lat, 188, 180, theme::text(), &font_pixel_6x8);
    put_label(parent, gps_lon, 188, 190, theme::text(), &font_pixel_6x8);
    if (gps_sv[0] != '\0') {
        // 13 characters at 6 px needs 78, and the panel has room to 316.
        put_clipped_label(parent, gps_sv, 188, 208, 100, theme::text_muted(),
                          &font_pixel_6x8);
    }
    draw_home_compass(parent, 294, 174, heading_ok, heading_deg);
}

} // namespace
