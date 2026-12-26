#pragma once

// Everything drawn over that picture: grid, range rings, nodes and labels.

#include "../drawing.h"
#include "../layout.h"
#include "../state.h"
#include "geometry.h"

namespace {

void draw_field_chart(lv_obj_t *parent, lv_coord_t top, lv_coord_t bottom,
                      double origin_lat, double origin_lon,
                      double meters_per_pixel) noexcept
{
    const lv_coord_t width = 320;
    const lv_coord_t height = bottom - top;
    const lv_coord_t cx = 160;
    const lv_coord_t cy = top + height / 2;
    theme::rect(parent, 0, top, width, height,
                (map_satellite && !map_chart) ? lv_color_hex(0x2A3A18) : lv_color_hex(0x0A1018));
    const double lat_rad = origin_lat * 0.017453292519943295;
    const double origin_east = origin_lon * 111320.0 * std::cos(lat_rad);
    const double origin_north = origin_lat * 110540.0;
    const double cell = 120.0;
    const double left = origin_east - static_cast<double>(cx) * meters_per_pixel;
    const double right = origin_east + static_cast<double>(cx) * meters_per_pixel;
    const double north = origin_north + static_cast<double>(cy - top) * meters_per_pixel;
    const double south = origin_north - static_cast<double>(bottom - cy) * meters_per_pixel;
    if (meters_per_pixel > 0.1) {
        const int x0 = static_cast<int>(std::floor(left / cell));
        const int x1 = static_cast<int>(std::ceil(right / cell));
        const int y0 = static_cast<int>(std::floor(south / cell));
        const int y1 = static_cast<int>(std::ceil(north / cell));
        for (int gy = y0; gy <= y1; ++gy) {
            for (int gx = x0; gx <= x1; ++gx) {
                const std::uint32_t cell_hash = map_hash2(gx, gy);
                const lv_coord_t px = cx + static_cast<lv_coord_t>(
                    ((static_cast<double>(gx) * cell - origin_east) / meters_per_pixel));
                const lv_coord_t py = cy - static_cast<lv_coord_t>(
                    ((static_cast<double>(gy) * cell - origin_north) / meters_per_pixel));
                const lv_coord_t block = static_cast<lv_coord_t>(cell / meters_per_pixel);
                if (block < 6 || px > width || py > bottom || px + block < 0 || py + block < top) {
                    continue;
                }
                const bool park = ((cell_hash >> 4U) % 11U) == 0U;
                const bool water = ((cell_hash >> 8U) % 17U) == 0U;
                if (water) {
                    theme::rect(parent, px, py, block, block,
                                (map_satellite && !map_chart) ? lv_color_hex(0x163038)
                                                              : lv_color_hex(0x0C1828));
                } else if (park) {
                    theme::rect(parent, px + 2, py + 2,
                                block > 6 ? block - 4 : block,
                                block > 6 ? block - 4 : block,
                                (map_satellite && !map_chart) ? lv_color_hex(0x2E4E24)
                                                              : lv_color_hex(0x0C1C16));
                }
            }
        }
        const lv_color_t road = (map_satellite && !map_chart) ? lv_color_hex(0x3A3834)
                                                             : lv_color_hex(0x4E5868);
        for (int gx = x0; gx <= x1; ++gx) {
            const lv_coord_t px = cx + static_cast<lv_coord_t>(
                ((static_cast<double>(gx) * cell - origin_east) / meters_per_pixel));
            if (px < 0 || px >= width) continue;
            theme::rect(parent, px, top, 1, height, road);
        }
        for (int gy = y0; gy <= y1; ++gy) {
            const lv_coord_t py = cy - static_cast<lv_coord_t>(
                ((static_cast<double>(gy) * cell - origin_north) / meters_per_pixel));
            if (py < top || py >= bottom) continue;
            theme::rect(parent, 0, py, width, 1, road);
        }
    }
    const double ring_m[] = {100.0, 200.0, 500.0, 1000.0, 2000.0};
    for (double meters : ring_m) {
        if (meters_per_pixel < 0.1) break;
        const lv_coord_t radius = static_cast<lv_coord_t>(meters / meters_per_pixel);
        if (radius < 16 || radius > 130) continue;
        draw_map_ring(parent, cx, cy, radius, (map_satellite && !map_chart)
                                                 ? lv_color_hex(0x6A6040)
                                                 : lv_color_hex(0x2A4050));
        char label[12]{};
        if (meters >= 1000.0) std::snprintf(label, sizeof(label), "%.0fkm", meters / 1000.0);
        else std::snprintf(label, sizeof(label), "%.0fm", meters);
        put_label(parent, label, cx + 4, cy - radius - 1, theme::text(), &font_pixel_6x8);
    }
}

/// The layer currently on screen. The chip is labelled with this and tapping
/// it moves to the next, so one control replaces three and none of them is a
/// word you have to decode.
const char *current_map_layer_name() noexcept
{
    return map_chart ? "GRID" : (map_satellite ? "SAT" : "ROADS");
}

/// Text that reads over imagery without a black bar behind it. The map is the
/// whole point of the map screen, and the full-width plates these replace were
/// taking a seventh of the picture between them.
void put_map_label(lv_obj_t *parent, const char *text, lv_coord_t x, lv_coord_t y,
                   lv_coord_t width, lv_color_t color, const lv_font_t *font) noexcept
{
    if (text == nullptr || text[0] == '\0') return;
    const lv_color_t shadow = lv_color_hex(0x000000);
    put_clipped_label(parent, text, x - 1, y, width, shadow, font);
    put_clipped_label(parent, text, x + 1, y, width, shadow, font);
    put_clipped_label(parent, text, x, y - 1, width, shadow, font);
    put_clipped_label(parent, text, x, y + 1, width, shadow, font);
    put_clipped_label(parent, text, x, y, width, color, font);
}

/// Where the line from the view centre toward an off-screen mark crosses the
/// edge of the map area. Pure, so the clamp arithmetic is testable -- edge
/// markers that drift off the visible area are worse than none.
struct MapEdgePoint {
    lv_coord_t x = 0;
    lv_coord_t y = 0;
};

MapEdgePoint map_edge_point(double dx, double dy, lv_coord_t cx, lv_coord_t cy,
                            lv_coord_t left, lv_coord_t right, lv_coord_t top_edge,
                            lv_coord_t bottom_edge) noexcept
{
    MapEdgePoint out{cx, cy};
    if (dx == 0.0 && dy == 0.0) return out;
    // Scale the direction until it touches the first edge in its own quadrant.
    // Measured from the view centre to that edge, not by half the rect: the
    // centre is not the rect's centre (the HUD eats more of the top than the
    // bottom), and a half-extent scale left the marker floating short of the
    // bezel on the nearer side.
    const double avail_x = dx > 0.0 ? static_cast<double>(right - cx)
                                    : static_cast<double>(cx - left);
    const double avail_y = dy > 0.0 ? static_cast<double>(bottom_edge - cy)
                                    : static_cast<double>(cy - top_edge);
    const double sx = dx != 0.0 ? avail_x / (dx < 0.0 ? -dx : dx) : 1.0e12;
    const double sy = dy != 0.0 ? avail_y / (dy < 0.0 ? -dy : dy) : 1.0e12;
    const double scale = sx < sy ? sx : sy;
    out.x = static_cast<lv_coord_t>(cx + static_cast<lv_coord_t>(dx * scale));
    out.y = static_cast<lv_coord_t>(cy + static_cast<lv_coord_t>(dy * scale));
    if (out.x < left) out.x = left;
    if (out.x > right) out.x = right;
    if (out.y < top_edge) out.y = top_edge;
    if (out.y > bottom_edge) out.y = bottom_edge;
    return out;
}

void plot_field_map(lv_obj_t *parent, const MapMark *marks, std::size_t mark_count,
                    const char *fix_line, const char *detail_line,
                    double meters_per_pixel = 0.0,
                    double origin_lat = 0.0, double origin_lon = 0.0,
                    double you_accuracy_m = 0.0, bool muted = false) noexcept
{
    constexpr lv_coord_t top = 22;
    constexpr lv_coord_t bottom = 226;
    constexpr lv_coord_t width = 320;
    constexpr lv_coord_t height = bottom - top;
    const lv_coord_t cx = 160;
    const lv_coord_t cy = top + height / 2;
    const bool georef = meters_per_pixel > 0.1;
    map_last_origin_lat = origin_lat;
    map_last_origin_lon = origin_lon;
    map_last_origin_valid = georef && !muted;
    bool drew_tiles = false;
    if (muted) {
        map_using_imagery = false;
        theme::rect(parent, 0, top, width, height, lv_color_hex(0x0A1018));
        lv_coord_t step = georef ? static_cast<lv_coord_t>(200.0 / meters_per_pixel)
                                 : static_cast<lv_coord_t>(40);
        if (step < 18) step = 18;
        if (step > 72) step = 72;
        add_grid(parent, 0, top, width, height, step, step);
    } else {
#if !defined(LILYSHARK_DEVICE) || defined(ESP_PLATFORM)
        std::uint16_t *pixels = satellite_pixel_ptr();
        if (georef && satellite_ready && pixels != nullptr) {
            lv_obj_t *canvas = lv_canvas_create(parent);
            theme::reset(canvas);
            lv_canvas_set_buffer(canvas, pixels, kSatelliteWidth, kSatelliteHeight,
                                 LV_COLOR_FORMAT_RGB565);
            lv_obj_set_pos(canvas, 0, top);
            drew_tiles = true;
        }
#endif
        if (!drew_tiles) {
            draw_field_chart(parent, top, bottom, origin_lat, origin_lon, meters_per_pixel);
        }
    }

    // The N/S/E/W boxes and the black bands they sat in are gone. At the zooms
    // this map is actually used at -- one house fills the screen at z20 -- a
    // cardinal tick tells an operator nothing they did not already know, and
    // between them the chrome was eating a seventh of the picture.
    if (map_panned) {
        // Worth drawing only once the view has left the operator: it marks
        // where the screen is centred, not where anybody is standing.
        theme::rect(parent, cx - 8, cy, 17, 1, theme::pink());
        theme::rect(parent, cx, cy - 8, 1, 17, theme::pink());
    }

    double bar_m = 200.0;
    if (georef && meters_per_pixel > 0.0) {
        // A 1-2-5 series taken from the scale actually on screen, so the bar
        // is truthful at every zoom. The fixed candidate list this replaces
        // bottomed out at 50 m: past about z16 nothing fitted the pixel
        // window and it fell through to a hardcoded "200 M" printed over a
        // bar that really measured 34 m at z18 and 8 m at z20.
        const double target = 56.0 * meters_per_pixel;
        const double decade = std::pow(10.0, std::floor(std::log10(target)));
        const double normalised = target / decade;
        const double step = normalised < 1.5 ? 1.0
                          : normalised < 3.5 ? 2.0
                          : normalised < 7.5 ? 5.0
                                             : 10.0;
        bar_m = step * decade;
        if (bar_m < 1.0) bar_m = 1.0;
    } else {
        bar_m = 4800.0 / static_cast<double>(1 << (map_zoom - kMapZoomMin));
        if (bar_m < 200.0) bar_m = 200.0;
    }
    lv_coord_t bar_px = georef ? static_cast<lv_coord_t>(bar_m / meters_per_pixel)
                               : static_cast<lv_coord_t>(56);
    // The 1-2-5 choice lands between about 38 and 75 px by construction, so
    // these bounds are a guard against a degenerate scale, not a clamp that
    // routinely fires and puts the label out of step with the bar again.
    if (bar_px < 18) bar_px = 18;
    if (bar_px > 96) bar_px = 96;
    char scale[16]{};
    format_map_range(scale, sizeof(scale), bar_m);
    theme::rect(parent, 7, bottom - 13, bar_px + 2, 4, lv_color_hex(0x000000));
    theme::rect(parent, 8, bottom - 12, bar_px, 2, theme::text());
    put_map_label(parent, scale, 14 + bar_px, bottom - 18, 80, theme::text(),
                  &font_mono_semibold_12);

    if (fix_line != nullptr && fix_line[0] != '\0') {
        put_map_label(parent, fix_line, 8, bottom - 32, 240, theme::lime(),
                      &font_mono_semibold_12);
    }
    char hud[24]{};
    if (detail_line != nullptr && detail_line[0] != '\0') {
        std::snprintf(hud, sizeof(hud), "Z%d %s%s", map_zoom, detail_line,
                      map_using_imagery ? (map_imagery_edge ? "  BLURRY" : "")
                                        : "  NO IMAGERY");
    } else {
        std::snprintf(hud, sizeof(hud), "Z%d%s", map_zoom,
                      map_using_imagery ? (map_imagery_edge ? "  BLURRY" : "")
                                        : "  NO IMAGERY");
    }
    if (hud[0] != '\0') {
        // Top-left on its own. The position sits in the bottom stack, so the
        // two can each be as long as they need to be.
        put_map_label(parent, hud, 8, top + 4, 200, theme::text(),
                      &font_mono_semibold_12);
    }

    const MapMark *you_mark = nullptr;
    const MapMark *sel_mark = nullptr;
    if (marks != nullptr) {
        for (std::size_t index = 0; index < mark_count; ++index) {
            if (marks[index].you) you_mark = &marks[index];
            else if (marks[index].selected) sel_mark = &marks[index];
        }
    }
    char bearing_line[36]{};
    if (you_mark != nullptr && sel_mark != nullptr) {
        const double de = sel_mark->east_m - you_mark->east_m;
        const double dn = sel_mark->north_m - you_mark->north_m;
        char range[12]{};
        format_map_range(range, sizeof(range), std::hypot(de, dn));
        const char *name = sel_mark->name[0] != '\0' ? sel_mark->name : "NODE";
        std::snprintf(bearing_line, sizeof(bearing_line), "%s  %s  %03.0f",
                      name, range, map_bearing_deg(de, dn));
    } else if (you_accuracy_m > 0.5) {
        char acc[12]{};
        format_map_range(acc, sizeof(acc), you_accuracy_m);
        std::snprintf(bearing_line, sizeof(bearing_line), "YOU  +/-%s", acc);
    }
    if (bearing_line[0] != '\0' && !map_popup.open) {
        put_map_label(parent, bearing_line, 8, bottom - 46, 256, theme::pink(),
                      &font_mono_semibold_12);
    }

    if (muted) {
        put_centered_label(parent, "NO FIX", 108, theme::amber(), &font_pixel_18x24);
    }

    const auto project = [georef, cx, cy, meters_per_pixel](const MapMark &mark,
                                                            lv_coord_t &x,
                                                            lv_coord_t &y) {
        x = cx;
        y = cy;
        if (georef) {
            x = cx + static_cast<lv_coord_t>(mark.east_m / meters_per_pixel);
            y = cy - static_cast<lv_coord_t>(mark.north_m / meters_per_pixel);
        }
    };
    lv_coord_t you_x = cx;
    lv_coord_t you_y = cy;
    if (you_mark != nullptr) {
        project(*you_mark, you_x, you_y);
        if (georef && you_accuracy_m > 0.5) {
            lv_coord_t radius =
                static_cast<lv_coord_t>(you_accuracy_m / meters_per_pixel);
            if (radius < 12) radius = 12;
            if (radius <= 90) {
                const lv_coord_t outer = radius * 2;
                if (outer <= 90) {
                    draw_map_ring(parent, you_x, you_y, outer, lv_color_hex(0x000000), 2);
                    draw_map_ring(parent, you_x, you_y, outer, theme::text_muted(), 1);
                }
                draw_map_ring(parent, you_x, you_y, radius, lv_color_hex(0x000000), 3);
                draw_map_ring(parent, you_x, you_y, radius, theme::pink(), 2);
            }
        }
    }
    // Only while a node card is actually open. A line permanently slicing the
    // map corner to corner towards something off screen is noise.
    if (map_popup.open && you_mark != nullptr && sel_mark != nullptr && georef) {
        lv_coord_t sel_x = cx;
        lv_coord_t sel_y = cy;
        project(*sel_mark, sel_x, sel_y);
        const bool you_in = you_x >= 4 && you_x <= 272 && you_y >= top + 28 &&
                            you_y <= bottom - 20;
        const bool sel_in = sel_x >= 4 && sel_x <= 272 && sel_y >= top + 28 &&
                            sel_y <= bottom - 20;
        if (you_in || sel_in) {
            lv_coord_t x0 = you_x;
            lv_coord_t y0 = you_y;
            lv_coord_t x1 = sel_x;
            lv_coord_t y1 = sel_y;
            if (x0 < 4) x0 = 4;
            if (x0 > 272) x0 = 272;
            if (x1 < 4) x1 = 4;
            if (x1 > 272) x1 = 272;
            if (y0 < top + 28) y0 = top + 28;
            if (y0 > bottom - 20) y0 = bottom - 20;
            if (y1 < top + 28) y1 = top + 28;
            if (y1 > bottom - 20) y1 = bottom - 20;
            draw_map_segment(parent, x0, y0, x1, y1, theme::pink());
            if (!sel_in) {
                draw_map_chevron(parent, x1, y1,
                                 sel_mark->east_m - you_mark->east_m,
                                 sel_mark->north_m - you_mark->north_m);
            }
        }
    }

    map_hit_count = 0;
    // Edge markers are capped: four arrows say "the mesh continues out there";
    // nine say nothing louder.
    constexpr std::size_t kMapEdgeMarkLimit = 4;
    std::size_t edge_marks = 0;
    struct LabelBox {
        lv_coord_t x = 0;
        lv_coord_t y = 0;
        lv_coord_t w = 0;
    };
    std::array<LabelBox, 9> labels{};
    std::size_t label_count = 0;
    for (std::size_t index = 0; index < mark_count; ++index) {
        const MapMark &mark = marks[index];
        lv_coord_t x = cx;
        lv_coord_t y = cy;
        project(mark, x, y);
        if (georef && (x < 4 || x > 272 || y < top + 28 || y > bottom - 20)) {
            // A heard node beyond the view still exists. Point at it from the
            // edge with its name and range, instead of silently pretending
            // the mesh ends at the bezel -- at 100 km between operators, the
            // edge marker IS the map.
            if (!mark.you && edge_marks < kMapEdgeMarkLimit) {
                const MapEdgePoint edge = map_edge_point(
                    static_cast<double>(x - cx), static_cast<double>(y - cy), cx, cy,
                    10, 264, top + 34, bottom - 26);
                char edge_tag[24]{};
                char edge_range[12]{};
                format_map_range(edge_range, sizeof(edge_range),
                                 std::hypot(mark.east_m, mark.north_m));
                std::snprintf(edge_tag, sizeof(edge_tag), "%s %s",
                              mark.name != nullptr && mark.name[0] != '\0' ? mark.name
                                                                            : "NODE",
                              edge_range);
                lv_coord_t tag_x = edge.x + 8;
                const lv_coord_t tag_w =
                    static_cast<lv_coord_t>(std::strlen(edge_tag) * 6);
                if (tag_x + tag_w > 262) tag_x = edge.x - tag_w - 8;
                lv_coord_t tag_y = edge.y - 4;
                if (tag_y < top + 30) tag_y = top + 30;
                if (tag_y > bottom - 18) tag_y = bottom - 18;
                // Several neighbours usually sit the same general direction,
                // and their edge tags all land on the same stretch of bezel.
                // They share the label collision list with the on-screen tags:
                // a tag that would overprint is dropped, chevron and all --
                // one clean arrow beats three unreadable ones.
                bool edge_collide = false;
                for (std::size_t prior = 0; prior < label_count; ++prior) {
                    const LabelBox &box = labels[prior];
                    const lv_coord_t ddx =
                        tag_x > box.x ? tag_x - box.x : box.x - tag_x;
                    const lv_coord_t ddy =
                        tag_y > box.y ? tag_y - box.y : box.y - tag_y;
                    if (ddx < tag_w + 4 && ddy < 10) { edge_collide = true; break; }
                }
                if (!edge_collide) {
                    ++edge_marks;
                    draw_map_chevron(parent, edge.x, edge.y, mark.east_m, -mark.north_m);
                    put_map_label(parent, edge_tag, tag_x, tag_y, tag_w + 8,
                                  mark.selected ? theme::pink() : theme::lime(),
                                  &font_pixel_6x8);
                    if (label_count < labels.size()) {
                        labels[label_count++] = {tag_x, tag_y, tag_w};
                    }
                }
            }
            continue;
        }
        if (map_hit_count < map_hits.size()) {
            map_hits[map_hit_count++] = {x, y, mark.node_index};
        }
        const char *tag = mark.you ? "YOU" : mark.name;
        const lv_coord_t tag_w = static_cast<lv_coord_t>(std::strlen(tag) * 6);
        lv_coord_t tag_x = x + 7;
        lv_coord_t tag_y = ((index % 2U) == 0U) ? y - 5 : y + 5;
        if (tag_x + tag_w > 270) tag_x = x - tag_w - 7;
        if (tag_y < top + 30) tag_y = y + 5;
        if (tag_y > bottom - 16) tag_y = y - 13;
        bool collide = false;
        for (std::size_t prior = 0; prior < label_count; ++prior) {
            const LabelBox &box = labels[prior];
            const lv_coord_t dx = tag_x > box.x ? tag_x - box.x : box.x - tag_x;
            const lv_coord_t dy = tag_y > box.y ? tag_y - box.y : box.y - tag_y;
            if (dx < tag_w + 4 && dy < 10) {
                collide = true;
                break;
            }
        }
        if (mark.you) {
            // A crosshair, not a block. At z20 a 9 px filled square covers
            // about a metre of ground -- precisely the ground the operator
            // opened the map to look at.
            theme::rect(parent, x - 7, y - 1, 15, 3, lv_color_hex(0x000000));
            theme::rect(parent, x - 1, y - 7, 3, 15, lv_color_hex(0x000000));
            theme::rect(parent, x - 6, y, 13, 1, theme::pink());
            theme::rect(parent, x, y - 6, 1, 13, theme::pink());
            theme::rect(parent, x - 1, y - 1, 3, 3, theme::pink());
        } else {
            const lv_color_t color = mark.selected ? theme::pink() : theme::lime();
            theme::rect(parent, x - 3, y - 3, 7, 7, lv_color_hex(0x000000));
            theme::rect(parent, x - 2, y - 2, 5, 5, color);
        }
        if (!collide) {
            // The crosshair used to stand unlabelled on the theory that it
            // was self-evidently you. It read as map furniture instead, and
            // the operator asked why their own node never shows. Everyone on
            // the map gets a name, the operator included.
            put_map_label(parent, tag, tag_x, tag_y, tag_w + 8,
                          mark.you || mark.selected ? theme::pink() : theme::lime(),
                          &font_pixel_6x8);
            if (label_count < labels.size()) {
                labels[label_count++] = {tag_x, tag_y, tag_w};
            }
        }
    }

    // The map controls carry NO outline.
    //
    // They used to be drawn like every other chip in the shell -- a fill and
    // then draw_outline_rect, which is four separate rule_lines. Over a
    // satellite photo that read as four white boxes stuck on the imagery, and
    // it cost six LVGL objects per chip where four will do. The map redraws
    // these on every refresh, so the two are the same complaint: the white
    // box is the ugly part AND four of the six objects.
    //
    // A solid chip on a photograph does not need a border to be found; it
    // needs to not be the same colour as the photograph. So the fill is a
    // near-black that stays distinct from dark imagery rather than
    // disappearing into it the way pure black did, and a one-pixel black edge
    // on the right and bottom lifts it off the map the way a shadow does --
    // two lines instead of four, and nothing white anywhere.
    const auto chip = [parent](lv_coord_t x, lv_coord_t y, const char *label, bool selected,
                               bool enabled = true) {
        const lv_color_t ink = !enabled ? theme::text_muted() :
                               (selected ? theme::pink() : theme::text());
        theme::rect(parent, x, y, kMapCtrlW, kMapCtrlH,
                    selected && enabled ? lv_color_hex(0x180810) : lv_color_hex(0x0A0A0E));
        const lv_color_t edge = lv_color_hex(0x000000);
        theme::rule_line(parent, x + kMapCtrlW - 1, y, 1, kMapCtrlH, edge);
        theme::rule_line(parent, x, y + kMapCtrlH - 1, kMapCtrlW, 1, edge);
        const lv_coord_t text_w = static_cast<lv_coord_t>(std::strlen(label) * 6);
        put_label(parent, label, x + (kMapCtrlW - text_w) / 2, y + 7, ink, &font_pixel_6x8);
    };
    chip(kMapCtrlX, kMapPlusY, "+", false, map_zoom < kMapZoomMax);
    chip(kMapCtrlX, kMapMinusY, "-", false, map_zoom > kMapZoomMin);
    chip(kMapCtrlX, kMapSatY, current_map_layer_name(), false);
    // Only offered when it would do something.
    if (map_panned) chip(kMapCtrlX, kMapMapY, "HERE", false);

    // The card is drawn after every mark and label, so it is opaque: the
    // YOU marker and the peer dots used to punch through it.
    if (map_popup.open) {
        theme::rect(parent, kPopX, kPopY, kPopW, kPopH, lv_color_hex(0x05080C));
        draw_outline_rect(parent, kPopX, kPopY, kPopW, kPopH, theme::pink());

        put_clipped_label(parent, map_popup.name[0] != '\0' ? map_popup.name : "NODE",
                          kPopX + 10, kPopY + 8, kPopCloseX - kPopX - 18, theme::pink(),
                          &font_condensed_bold_16);
        // Close is a real target, not a decoration: 22x18 with the glyph
        // centred. The box around it is gone -- the tap area is decided by
        // the hit test below, not by whether a rectangle is drawn, so the
        // outline bought nothing except another pale box on the map. The
        // glyph is brighter now to carry the affordance on its own.
        put_label(parent, "X", kPopCloseX + 8, kPopCloseY + 5, theme::text(),
                  &font_pixel_6x8);

        char id_line[24]{};
        std::snprintf(id_line, sizeof(id_line), "!%08lx",
                      static_cast<unsigned long>(map_popup.id));
        put_label(parent, id_line, kPopX + 10, kPopY + 30, theme::text_muted(),
                  &font_pixel_6x8);

        char range_line[40]{};
        if (map_popup.has_position) {
            char range[12]{};
            format_map_range(range, sizeof(range), map_popup.range_m);
            // "BRG" is chart shorthand. The card has the width for the word.
            std::snprintf(range_line, sizeof(range_line), "%s AWAY  BEARING %03.0f%s",
                          range, map_popup.bearing_deg,
                          map_popup.via_net ? "  VIA NET" : "");
        } else {
            std::snprintf(range_line, sizeof(range_line), "NO POSITION REPORTED");
        }
        put_clipped_label(parent, range_line, kPopX + 10, kPopY + 44, kPopW - 20,
                          theme::lime(), &font_mono_semibold_12);

        if (map_popup.has_position) {
            char coord_line[44]{};
            std::snprintf(coord_line, sizeof(coord_line), "%.5f %c  %.5f %c",
                          map_popup.lat < 0.0 ? -map_popup.lat : map_popup.lat,
                          map_popup.lat < 0.0 ? 'S' : 'N',
                          map_popup.lon < 0.0 ? -map_popup.lon : map_popup.lon,
                          map_popup.lon < 0.0 ? 'W' : 'E');
            put_clipped_label(parent, coord_line, kPopX + 10, kPopY + 62, kPopW - 20,
                              theme::text(), &font_pixel_6x8);
        }

        draw_outline_rect(parent, kPopMsgX, kPopBtnY, kPopMsgW, kPopBtnH, theme::pink());
        put_label(parent, "MESSAGE", kPopMsgX + 24, kPopBtnY + 7, theme::pink(),
                  &font_pixel_6x8);
        draw_outline_rect(parent, kPopTelX, kPopBtnY, kPopTelW, kPopBtnH, theme::cyan());
        put_label(parent, "TELEMETRY", kPopTelX + 26, kPopBtnY + 7, theme::cyan(),
                  &font_pixel_6x8);
    }
}

} // namespace
