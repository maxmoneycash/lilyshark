#pragma once

// The map.

#include "../drawing.h"
#include "../layout.h"
#include "../map/geometry.h"
#include "../map/plot.h"
#include "../map/tiles.h"
#include "../nodes.h"
#include "../simulator/traffic.h"
#include "../state.h"

namespace {

void build_map(lv_obj_t * parent)
{
#if defined(LILYSHARK_DEVICE)
    {
    add_status_bar(parent, "MAP");
    const GpsStatus &gps = hardware_status.snapshot().gps;
    std::array<LiveNodeSummary, 8> live_nodes{};
    const std::size_t count = collect_live_nodes(live_nodes);
    double origin_lat = 0.0;
    double origin_lon = 0.0;
    // Where the map is centred, best evidence first:
    //   1. this deck's own GPS -- it is the deck being placed, so its own
    //      receiver is the authority whenever it has a fix;
    //   2. the phone's, shared over Bluetooth. Indoors the deck's patch
    //      antenna frequently never fixes at all, and the map then had
    //      nothing better than the average of whatever nodes happened to
    //      report a position -- which is not where you are, and is why this
    //      screen could sit over the middle of the bay while you stood in a
    //      building;
    //   3. that average, still, when there is no fix anywhere.
    // The HUD says which of the three it is; a map that will not say where
    // its centre came from is guessing at the reader's expense.
    bool have_origin = gps.state == GpsState::Fix && gps.position_valid;
    const bool origin_from_phone = !have_origin && phone_fix_usable(millis());
    if (origin_from_phone) {
        map_smooth_position(phone_fix.latitude_degrees, phone_fix.longitude_degrees,
                            origin_lat, origin_lon);
        have_origin = true;
        if (map_panned) {
            const double pan_rad = origin_lat * 0.017453292519943295;
            origin_lat += map_pan_north_m / 110540.0;
            origin_lon += map_pan_east_m / (111320.0 * std::cos(pan_rad));
        }
    } else if (have_origin) {
        map_smooth_position(gps.latitude_degrees, gps.longitude_degrees,
                            origin_lat, origin_lon);
        if (map_panned) {
            // Shift the view by the drag, in metres, so the same ground stays
            // under the finger when the zoom changes.
            const double pan_rad = origin_lat * 0.017453292519943295;
            origin_lat += map_pan_north_m / 110540.0;
            origin_lon += map_pan_east_m / (111320.0 * std::cos(pan_rad));
        }
    } else {
        std::size_t positioned = 0;
        for (std::size_t index = 0; index < count; ++index) {
            if (!live_nodes[index].has_position) continue;
            origin_lat += live_nodes[index].latitude_degrees;
            origin_lon += live_nodes[index].longitude_degrees;
            ++positioned;
        }
        if (positioned > 0U) {
            origin_lat /= static_cast<double>(positioned);
            origin_lon /= static_cast<double>(positioned);
            have_origin = true;
        }
    }
    std::array<MapMark, 9> marks{};
    std::size_t mark_count = 0;
    std::size_t unfixed = 0;
    if (have_origin) {
        // Named for where the fix came from. "YOU" on a phone fix is close
        // enough to be useful and wrong enough to matter -- it is the phone
        // that is there, and the deck only probably.
        marks[mark_count++] = {origin_from_phone ? "PHONE" : "YOU",
                               0.0, 0.0, true, false, -1};
        const double lat_rad = origin_lat * 0.017453292519943295;
        const double m_per_lat = 110540.0;
        const double m_per_lon = 111320.0 * std::cos(lat_rad);
        const std::size_t selected = count == 0U ? 0U : resolve_node_selection(live_nodes, count);
        for (std::size_t index = 0; index < count; ++index) {
            if (!live_nodes[index].has_position) {
                ++unfixed;
                continue;
            }
            if (mark_count >= marks.size()) continue;
            MapMark mark{};
            mark.name = live_nodes[index].label[0] != '\0' ? live_nodes[index].label : "NODE";
            mark.east_m = (live_nodes[index].longitude_degrees - origin_lon) * m_per_lon;
            mark.north_m = (live_nodes[index].latitude_degrees - origin_lat) * m_per_lat;
            mark.selected = index == selected;
            mark.node_index = static_cast<int>(index);
            marks[mark_count++] = mark;
        }
    } else {
        for (std::size_t index = 0; index < count; ++index) {
            if (!live_nodes[index].has_position) ++unfixed;
        }
    }
    char fix_line[40]{};
    char detail[24]{};
    if (have_origin) {
        format_hemisphere_fix(fix_line, sizeof(fix_line), origin_lat, origin_lon);
        if (origin_from_phone) {
            // Said outright. These coordinates are the PHONE's, and a reader
            // deciding whether to walk somewhere is owed the difference
            // between a fix this radio took and one it was handed.
            const std::size_t used = std::strlen(fix_line);
            std::snprintf(fix_line + used, sizeof(fix_line) - used, "  VIA PHONE");
            std::snprintf(detail, sizeof(detail), "PHONE GPS");
        } else if (gps.state == GpsState::Fix && gps.position_valid) {
            if (unfixed > 0U) {
                std::snprintf(detail, sizeof(detail), "SAT %u +%u",
                              static_cast<unsigned>(gps.satellites),
                              static_cast<unsigned>(unfixed));
            } else {
                std::snprintf(detail, sizeof(detail), "SAT %u",
                              static_cast<unsigned>(gps.satellites));
            }
        } else if (unfixed > 0U) {
            std::snprintf(detail, sizeof(detail), "NET +%u", static_cast<unsigned>(unfixed));
        } else {
            std::snprintf(detail, sizeof(detail), "NET");
        }
        const double mpp = map_meters_per_pixel(origin_lat);
#if defined(ESP_PLATFORM)
        (void)ensure_field_map(origin_lat, origin_lon);
#endif
        const double accuracy_m = (gps.state == GpsState::Fix && gps.position_valid)
            ? map_fix_accuracy_m(gps.hdop, gps.satellites) : 0.0;
        plot_field_map(parent, marks.data(), mark_count, fix_line, detail, mpp,
                       origin_lat, origin_lon, accuracy_m, false);
    } else {
        // Same plain language as the status bar: the operator wants to know
        // whether a position exists, not which internal state the receiver is
        // in. Device Status still shows the detail.
        const char *reason = gps.state == GpsState::Disabled ? "GPS OFF"
                                                             : "FINDING GPS";
        // A black grid tells the operator nothing. While GPS acquires, show
        // the baked imagery for the area the device was provisioned for, and
        // only fall back to the muted grid when there is genuinely no map to
        // draw. The centre used to be hardcoded to San Francisco.
        // ensure_field_map needs the PSRAM tile buffer, which only exists on
        // the real board; the host device-shell tests build this file without
        // ESP_PLATFORM and simply get the muted grid.
        double fallback_lat = 37.775;
        double fallback_lon = -122.419;
        bool have_imagery = false;
#if defined(ESP_PLATFORM)
        if(::lilyshark::hasBakedMapTiles()) {
            fallback_lat = ::lilyshark::bakedMapTileLat();
            fallback_lon = ::lilyshark::bakedMapTileLon();
            have_imagery = ensure_field_map(fallback_lat, fallback_lon);
        }
#endif
        plot_field_map(parent, nullptr, 0, "NO FIX", reason,
                       map_meters_per_pixel(fallback_lat), fallback_lat,
                       fallback_lon, 0.0, !have_imagery);
    }
    return;
    }
#else
    add_simulator_live_status_bar(parent, "MAP");
    if (!app_settings.gps_enabled) {
        plot_field_map(parent, nullptr, 0, "NO FIX", "GPS OFF",
                       map_meters_per_pixel(37.775), 37.775, -122.419, 0.0, true);
        return;
    }
    double view_lat = 37.77490;
    double view_lon = -122.41940;
    simulator_you_latlon(view_lat, view_lon);
    const double lat_rad = view_lat * 0.017453292519943295;
    const double m_per_lat = 110540.0;
    const double m_per_lon = 111320.0 * std::cos(lat_rad);
    const std::size_t selected = resolve_simulator_node_selection();
    const std::size_t heard = simulator_established_node_count();
    std::array<MapMark, 9> marks{};
    std::size_t mark_count = 0;
    marks[mark_count++] = {"YOU", 0.0, 0.0, true, false, -1};
    const std::size_t shown = heard < kFieldPeers.size() ? heard : kFieldPeers.size();
    for (std::size_t index = 0; index < shown; ++index) {
        MapMark mark{};
        mark.name = kFieldPeers[index].name;
        mark.east_m = (kFieldPeers[index].lon - view_lon) * m_per_lon;
        mark.north_m = (kFieldPeers[index].lat - view_lat) * m_per_lat;
        mark.selected = index == selected;
        mark.node_index = static_cast<int>(index);
        marks[mark_count++] = mark;
    }
    char fix_line[40]{};
    char detail[20]{};
    format_hemisphere_fix(fix_line, sizeof(fix_line), view_lat, view_lon);
    const std::uint8_t sats = static_cast<std::uint8_t>(
        9U + static_cast<std::uint32_t>(simulator_live_telemetry.tick() / 4U) % 4U);
    std::snprintf(detail, sizeof(detail), "SAT %u", static_cast<unsigned>(sats));
    (void)ensure_field_map(view_lat, view_lon);
    plot_field_map(parent, marks.data(), mark_count, fix_line, detail,
                   map_meters_per_pixel(view_lat), view_lat, view_lon,
                   map_fix_accuracy_m(0.0f, sats), false);
#endif
}

} // namespace
