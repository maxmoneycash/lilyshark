#pragma once

// The switches inside a screen, such as the map layer or the sweep mode, and the
// chips that label a plot's axes.

#include "drawing.h"
#include "layout.h"
#include "state.h"

namespace {

const char *spectrum_scan_mode_label() noexcept
{
    return spectrum_scan_mode == SpectrumScanMode::FastNarrow ? "FAST NARROW" : "DEEP BAND";
}

bool apply_spectrum_scan_mode(SpectrumScanMode next) noexcept
{
#if defined(LILYSHARK_DEVICE)
    if (radio_service.spectrumStatus().active()) return false;
#else
    if (simulator_spectrum_scanning) return false;
#endif
    if (next == spectrum_scan_mode) return false;
    spectrum_scan_mode = next;
#if defined(LILYSHARK_DEVICE)
    radio_service.clearSpectrumResult();
#else
    simulator_spectrum_partial_points = 0U;
    simulator_spectrum_cancelled = false;
    simulator_spectrum_started_ms = simulator_live_telemetry.elapsedMilliseconds();
#endif
    return true;
}

bool apply_map_layer(bool satellite, bool chart) noexcept
{
    if (chart) {
        if (map_chart) return false;
        map_chart = true;
        return true;
    }
    if (map_satellite == satellite && !map_chart) return false;
    map_satellite = satellite;
    map_chart = false;
    return true;
}

/// SAT -> ROADS -> GRID -> SAT. The chip shows where you are in that cycle.
bool cycle_map_layer() noexcept
{
    if (map_chart) return apply_map_layer(true, false);
    if (map_satellite) return apply_map_layer(false, false);
    return apply_map_layer(false, true);
}

bool apply_timeline_filter(std::size_t next) noexcept
{
    next %= 5U;
    if (next == timeline_filter_selection) return false;
    timeline_filter_selection = next;
    return true;
}

void draw_axis_chip(lv_obj_t *parent, lv_coord_t x, lv_coord_t y, const char *text,
                    lv_color_t ink) noexcept
{
    const lv_coord_t w = static_cast<lv_coord_t>(std::strlen(text) * 6 + 4);
    theme::rect(parent, x, y, w, 10, lv_color_hex(0x000000));
    put_label(parent, text, x + 2, y + 1, ink, &font_pixel_6x8);
}

void draw_airtime_axis_chips(lv_obj_t *parent, std::uint32_t maximum_airtime_us) noexcept
{
    draw_axis_chip(parent, 10, 65, "0%", theme::text_muted());
    draw_axis_chip(parent, 148, 65, "50%", theme::text());
    draw_axis_chip(parent, 282, 65, "100%", theme::text());
    char scale[12]{};
    if (maximum_airtime_us >= 1000U) {
        std::snprintf(scale, sizeof(scale), "%luMS",
                      static_cast<unsigned long>((maximum_airtime_us + 500U) / 1000U));
    } else {
        std::snprintf(scale, sizeof(scale), "%luUS",
                      static_cast<unsigned long>(maximum_airtime_us));
    }
    draw_axis_chip(parent, 10, 117, scale, theme::lime());
    draw_axis_chip(parent, 10, 155, "0", theme::text());
    draw_axis_chip(parent, 44, 155, "OLD", theme::text_muted());
    draw_axis_chip(parent, 288, 155, "NEW", theme::pink());
}

void draw_home_rx_axis_chips(lv_obj_t *parent) noexcept
{
    draw_axis_chip(parent, 284, 97, "-70", theme::text());
    draw_axis_chip(parent, 278, 123, "-130", theme::text_muted());
    draw_axis_chip(parent, 30, 123, "OLD", theme::text_muted());
    draw_axis_chip(parent, 56, 123, "NEW", theme::pink());
}

void draw_node_detail_axis_chips(lv_obj_t *parent) noexcept
{
    draw_axis_chip(parent, 294, 99, "+5", theme::lime());
    draw_axis_chip(parent, 288, 133, "-25", theme::text());
    draw_axis_chip(parent, 288, 157, "-80", theme::cyan());
    draw_axis_chip(parent, 282, 189, "-125", theme::text_muted());
}

} // namespace
