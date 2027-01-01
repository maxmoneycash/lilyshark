#pragma once

// Turning positions into pixels, and the marks the map and the compass are
// drawn with.

#include "../drawing.h"
#include "../layout.h"
#include "../state.h"

namespace {

// The unit circle a ring is drawn from, as exact float literals.
//
// These points become an anti-aliased LVGL line, so a last-ulp difference in
// std::cos does not merely move a point -- it changes the coverage the
// rasteriser computes, and therefore the intensity of neighbouring pixels. On
// a test that hashes exact pixels that is the difference between passing on
// macOS and failing on Linux, which is precisely what Home's compass was
// doing. Literals parse identically everywhere; libm does not.
constexpr std::size_t kRingSegments = 36;
constexpr float kRingCos[kRingSegments + 1] = {
    1.0f, 0.9848077297210693f, 0.9396926164627075f, 0.8660253882408142f,
    0.7660444378852844f, 0.6427876353263855f, 0.5f, 0.3420201539993286f,
    0.1736481785774231f, 6.123234262925839e-17f, -0.1736481785774231f,
    -0.3420201539993286f, -0.5f, -0.6427876353263855f, -0.7660444378852844f,
    -0.8660253882408142f, -0.9396926164627075f, -0.9848077297210693f, -1.0f,
    -0.9848077297210693f, -0.9396926164627075f, -0.8660253882408142f, -0.7660444378852844f,
    -0.6427876353263855f, -0.5f, -0.3420201539993286f, -0.1736481785774231f,
    -1.8369701465288538e-16f, 0.1736481785774231f, 0.3420201539993286f, 0.5f,
    0.6427876353263855f, 0.7660444378852844f, 0.8660253882408142f, 0.9396926164627075f,
    0.9848077297210693f, 1.0f
};
constexpr float kRingSin[kRingSegments + 1] = {
    0.0f, 0.1736481785774231f, 0.3420201539993286f, 0.5f, 0.6427876353263855f,
    0.7660444378852844f, 0.8660253882408142f, 0.9396926164627075f, 0.9848077297210693f,
    1.0f, 0.9848077297210693f, 0.9396926164627075f, 0.8660253882408142f,
    0.7660444378852844f, 0.6427876353263855f, 0.5f, 0.3420201539993286f,
    0.1736481785774231f, 1.2246468525851679e-16f, -0.1736481785774231f,
    -0.3420201539993286f, -0.5f, -0.6427876353263855f, -0.7660444378852844f,
    -0.8660253882408142f, -0.9396926164627075f, -0.9848077297210693f, -1.0f,
    -0.9848077297210693f, -0.9396926164627075f, -0.8660253882408142f, -0.7660444378852844f,
    -0.6427876353263855f, -0.5f, -0.3420201539993286f, -0.1736481785774231f,
    -2.4492937051703357e-16f
};

void draw_map_ring(lv_obj_t *parent, lv_coord_t cx, lv_coord_t cy, lv_coord_t radius,
                   lv_color_t color, lv_coord_t width = 1) noexcept
{
    if (radius < 3 || trace_buffer_index >= trace_buffers.size()) return;
    auto &points = trace_buffers[trace_buffer_index++];
    constexpr std::size_t kSeg = kRingSegments;
    for (std::size_t index = 0; index <= kSeg; ++index) {
        points[index].x = static_cast<float>(cx) + static_cast<float>(radius) * kRingCos[index];
        points[index].y = static_cast<float>(cy) + static_cast<float>(radius) * kRingSin[index];
    }
    lv_obj_t *line = lv_line_create(parent);
    theme::reset(line);
    lv_line_set_points(line, points.data(), static_cast<std::uint32_t>(kSeg + 1U));
    lv_obj_set_pos(line, 0, 0);
    lv_obj_set_style_line_color(line, color, 0);
    lv_obj_set_style_line_width(line, width < 1 ? 1 : width, 0);
}

void draw_map_segment(lv_obj_t *parent, lv_coord_t x0, lv_coord_t y0, lv_coord_t x1,
                      lv_coord_t y1, lv_color_t color) noexcept
{
    if (trace_buffer_index >= trace_buffers.size()) return;
    auto &points = trace_buffers[trace_buffer_index++];
    points[0].x = static_cast<float>(x0);
    points[0].y = static_cast<float>(y0);
    points[1].x = static_cast<float>(x1);
    points[1].y = static_cast<float>(y1);
    lv_obj_t *line = lv_line_create(parent);
    theme::reset(line);
    lv_line_set_points(line, points.data(), 2U);
    lv_obj_set_pos(line, 0, 0);
    lv_obj_set_style_line_color(line, color, 0);
    lv_obj_set_style_line_width(line, 1, 0);
}

void draw_map_chevron(lv_obj_t *parent, lv_coord_t x, lv_coord_t y, double east_m,
                      double north_m) noexcept
{
    const double len = std::hypot(east_m, north_m);
    if (len < 1.0) return;
    const double ux = east_m / len;
    const double uy = -north_m / len;
    const lv_coord_t ax = static_cast<lv_coord_t>(std::lround(static_cast<double>(x) - ux * 7.0 + uy * 4.0));
    const lv_coord_t ay = static_cast<lv_coord_t>(std::lround(static_cast<double>(y) - uy * 7.0 - ux * 4.0));
    const lv_coord_t bx = static_cast<lv_coord_t>(std::lround(static_cast<double>(x) - ux * 7.0 - uy * 4.0));
    const lv_coord_t by = static_cast<lv_coord_t>(std::lround(static_cast<double>(y) - uy * 7.0 + ux * 4.0));
    draw_map_segment(parent, ax, ay, x, y, theme::pink());
    draw_map_segment(parent, bx, by, x, y, theme::pink());
}

/// A raw 1 Hz fix wanders by metres even when standing still, and at a zoom
/// where the screen is forty metres across that wander is the whole picture.
/// This averages the recent fixes so the marker sits still, and snaps to the
/// new position when the jump is too large to be noise — that is walking, not
/// jitter.
void map_smooth_position(double raw_lat, double raw_lon, double &out_lat,
                         double &out_lon) noexcept
{
    static double smooth_lat = 0.0;
    static double smooth_lon = 0.0;
    static bool have_smooth = false;

    if (!have_smooth) {
        smooth_lat = raw_lat;
        smooth_lon = raw_lon;
        have_smooth = true;
    } else {
        const double lat_rad = smooth_lat * 0.017453292519943295;
        const double de = (raw_lon - smooth_lon) * 111320.0 * std::cos(lat_rad);
        const double dn = (raw_lat - smooth_lat) * 110540.0;
        if (std::hypot(de, dn) > 15.0) {
            smooth_lat = raw_lat;
            smooth_lon = raw_lon;
        } else {
            constexpr double kBlend = 0.25;
            smooth_lat += (raw_lat - smooth_lat) * kBlend;
            smooth_lon += (raw_lon - smooth_lon) * kBlend;
        }
    }
    out_lat = smooth_lat;
    out_lon = smooth_lon;
}

double map_fix_accuracy_m(float hdop, std::uint8_t satellites) noexcept
{
    double meters = 0.0;
    if (hdop > 0.05f) {
        meters = static_cast<double>(hdop) * 5.0;
    } else if (satellites > 0U) {
        const int extra = satellites > 4U ? static_cast<int>(satellites) - 4 : 0;
        meters = 25.0 - static_cast<double>(extra) * 2.0;
        if (meters < 8.0) meters = 8.0;
    } else {
        return 0.0;
    }
    if (meters < 5.0) meters = 5.0;
    if (meters > 120.0) meters = 120.0;
    return meters;
}

void format_map_range(char *output, std::size_t capacity, double meters) noexcept
{
    if (output == nullptr || capacity == 0U) return;
    if (meters < 1.0) {
        std::snprintf(output, capacity, "<1M");
    } else if (meters >= 10000.0) {
        std::snprintf(output, capacity, "%.0fKM", meters / 1000.0);
    } else if (meters >= 1000.0) {
        std::snprintf(output, capacity, "%.1fKM", meters / 1000.0);
    } else {
        std::snprintf(output, capacity, "%.0fM", meters);
    }
}

void format_hemisphere_fix(char *output, std::size_t capacity, double lat,
                           double lon) noexcept
{
    if (output == nullptr || capacity == 0U) return;
    std::snprintf(output, capacity, "%.4f %c  %.3f %c",
                  std::abs(lat), lat >= 0.0 ? 'N' : 'S',
                  std::abs(lon), lon >= 0.0 ? 'E' : 'W');
}

double map_bearing_deg(double east_m, double north_m) noexcept
{
    double deg = std::atan2(east_m, north_m) * (180.0 / 3.141592653589793);
    if (deg < 0.0) deg += 360.0;
    return deg;
}

void field_local_meters(double from_lat, double from_lon, double to_lat, double to_lon,
                        double &east_m, double &north_m) noexcept
{
    const double lat_rad = from_lat * 0.017453292519943295;
    east_m = (to_lon - from_lon) * 111320.0 * std::cos(lat_rad);
    north_m = (to_lat - from_lat) * 110540.0;
}

bool field_peer_fix(std::size_t raw_index, double &lat, double &lon) noexcept
{
    if (raw_index >= kFieldPeers.size()) return false;
    lat = kFieldPeers[raw_index].lat;
    lon = kFieldPeers[raw_index].lon;
    return true;
}

#if !defined(LILYSHARK_DEVICE)
// A deterministic circle for the synthetic demo walk.
//
// This fed std::sin and std::cos into coordinates printed with %.4f and %.3f,
// and the walk's own radius puts those digits astride a rounding boundary:
// the longitude swings +/-0.0008 degrees around -122.4194, so 122.4195 sits
// inside its range. A last-ulp disagreement between Apple's libm and glibc
// therefore flipped a printed digit, and the pixel-exact render test failed on
// Linux while passing on macOS -- invisibly, because the render stage only
// starts running in CI once the device-shell suite ahead of it passes.
//
// The motion here is invented, so it owes nothing to real trigonometry; it
// owes the test bit-identical results on every platform. Sixty-four points
// around a circle as exact decimal literals give that, since IEEE-754 parsing
// of a decimal literal is specified and does not vary by library.
constexpr std::size_t kSimulatorWalkSteps = 64;
constexpr double kSimulatorWalkSin[kSimulatorWalkSteps] = {
    0.0, 0.0980171403295606, 0.19509032201612825, 0.29028467725446233, 0.3826834323650898,
    0.47139673682599764, 0.5555702330196022, 0.6343932841636455, 0.7071067811865475,
    0.773010453362737, 0.8314696123025452, 0.8819212643483549, 0.9238795325112867,
    0.9569403357322088, 0.9807852804032304, 0.9951847266721968, 1.0, 0.9951847266721969,
    0.9807852804032304, 0.9569403357322089, 0.9238795325112867, 0.881921264348355,
    0.8314696123025453, 0.7730104533627371, 0.7071067811865476, 0.6343932841636455,
    0.5555702330196022, 0.47139673682599786, 0.3826834323650899, 0.2902846772544624,
    0.1950903220161286, 0.09801714032956083, 1.2246467991473532e-16, -0.09801714032956059,
    -0.19509032201612836, -0.2902846772544621, -0.38268343236508967, -0.47139673682599764,
    -0.555570233019602, -0.6343932841636453, -0.7071067811865475, -0.7730104533627367,
    -0.8314696123025452, -0.8819212643483549, -0.9238795325112865, -0.9569403357322088,
    -0.9807852804032303, -0.9951847266721969, -1.0, -0.9951847266721969,
    -0.9807852804032304, -0.9569403357322089, -0.9238795325112866, -0.881921264348355,
    -0.8314696123025455, -0.7730104533627369, -0.7071067811865477, -0.6343932841636459,
    -0.5555702330196022, -0.471396736825998, -0.3826834323650904, -0.2902846772544625,
    -0.19509032201612872, -0.0980171403295605
};
constexpr double kSimulatorWalkCos[kSimulatorWalkSteps] = {
    1.0, 0.9951847266721969, 0.9807852804032304, 0.9569403357322088, 0.9238795325112867,
    0.881921264348355, 0.8314696123025452, 0.773010453362737, 0.7071067811865476,
    0.6343932841636455, 0.5555702330196023, 0.4713967368259978, 0.38268343236508984,
    0.29028467725446233, 0.19509032201612833, 0.09801714032956077, 6.123233995736766e-17,
    -0.09801714032956065, -0.1950903220161282, -0.29028467725446216, -0.3826834323650897,
    -0.4713967368259977, -0.555570233019602, -0.6343932841636454, -0.7071067811865475,
    -0.773010453362737, -0.8314696123025453, -0.8819212643483549, -0.9238795325112867,
    -0.9569403357322088, -0.9807852804032304, -0.9951847266721968, -1.0,
    -0.9951847266721969, -0.9807852804032304, -0.9569403357322089, -0.9238795325112868,
    -0.881921264348355, -0.8314696123025455, -0.7730104533627371, -0.7071067811865477,
    -0.6343932841636458, -0.5555702330196022, -0.4713967368259979, -0.38268343236509034,
    -0.29028467725446244, -0.19509032201612866, -0.09801714032956045,
    -1.8369701987210297e-16, 0.09801714032956009, 0.1950903220161283, 0.29028467725446205,
    0.38268343236509, 0.4713967368259976, 0.5555702330196018, 0.6343932841636456,
    0.7071067811865474, 0.7730104533627367, 0.8314696123025452, 0.8819212643483548,
    0.9238795325112865, 0.9569403357322088, 0.9807852804032303, 0.9951847266721969
};

void simulator_you_latlon(double &lat, double &lon) noexcept
{
    constexpr double origin_lat = 37.77490;
    constexpr double origin_lon = -122.41940;
    const std::uint32_t phase =
        static_cast<std::uint32_t>(simulator_live_telemetry.tick() / 4U);
    const std::size_t step = static_cast<std::size_t>(phase) % kSimulatorWalkSteps;
    const double you_east = 70.0 * kSimulatorWalkCos[step];
    const double you_north = 70.0 * kSimulatorWalkSin[step];
    // Metres per degree of longitude at the demo origin, as a literal. This
    // was 111320.0 * std::cos(origin_lat in radians), and that libm call is
    // the last thing standing between this walk and the same longitude on
    // every platform -- it divides you_east, and the printed digit sits on a
    // rounding boundary.
    constexpr double metres_per_degree_lon = 87989.93705403568;
    lat = origin_lat + you_north / 110540.0;
    lon = origin_lon + you_east / metres_per_degree_lon;
}

bool simulator_node_fix(const simulator::NodeSnapshot &node, double &lat,
                        double &lon) noexcept
{
    const auto &snapshot = simulator_live_telemetry.nodes();
    for (std::size_t index = 0; index < snapshot.nodes.size(); ++index) {
        if (snapshot.nodes[index].id != node.id) continue;
        return field_peer_fix(index, lat, lon);
    }
    return false;
}
#endif

void draw_node_fix_strip(lv_obj_t *parent, double lat, double lon, bool have_you,
                         double you_lat, double you_lon) noexcept
{
    char line[40]{};
    format_hemisphere_fix(line, sizeof(line), lat, lon);
    put_label(parent, line, 136, 64, theme::pink(), &font_pixel_6x8);
    if (!have_you) return;
    double east_m = 0.0;
    double north_m = 0.0;
    field_local_meters(you_lat, you_lon, lat, lon, east_m, north_m);
    char range[12]{};
    format_map_range(range, sizeof(range), std::hypot(east_m, north_m));
    std::snprintf(line, sizeof(line), "%s  BEARING %03.0f", range,
                  map_bearing_deg(east_m, north_m));
    put_label(parent, line, 136, 74, theme::pink(), &font_pixel_6x8);
}

struct MapMark {
    const char *name = "";
    double east_m = 0.0;
    double north_m = 0.0;
    bool you = false;
    bool selected = false;
    int node_index = -1;
};

double map_meters_per_pixel_at(double latitude_degrees, int zoom) noexcept
{
    return 156543.03392804097 * std::cos(latitude_degrees * 0.017453292519943295) /
           static_cast<double>(1 << zoom);
}

double map_meters_per_pixel(double latitude_degrees) noexcept
{
    return map_meters_per_pixel_at(latitude_degrees, map_zoom);
}

const lv_color_t kMapNoImageryGround = lv_color_hex(0x0A1018);
const lv_color_t kMapNoImageryLine = lv_color_hex(0x1C2A38);

/// A round number of metres, 1-2-5, close to `meters`.
double map_round_distance(double meters) noexcept
{
    const double decade = std::pow(10.0, std::floor(std::log10(meters)));
    const double normalised = meters / decade;
    return decade * (normalised < 1.5 ? 1.0 : normalised < 3.5 ? 2.0
                     : normalised < 7.5 ? 5.0 : 10.0);
}

/// Where a grid pinned to the ground falls on the screen.
struct MapGroundGrid {
    double step_px = 48.0;
    /// Pixels from the view centre to the nearest line west of it and north of it.
    double west_px = 0.0;
    double north_px = 0.0;

    double first_x(int centre) const noexcept
    {
        return std::fmod(static_cast<double>(centre) - west_px, step_px);
    }
    double first_y(int centre) const noexcept
    {
        return std::fmod(static_cast<double>(centre) - north_px, step_px);
    }
};

MapGroundGrid map_ground_grid(double latitude_degrees, double longitude_degrees,
                              double meters_per_pixel) noexcept
{
    MapGroundGrid grid{};
    if (meters_per_pixel <= 0.0) return grid;
    const double step_m = map_round_distance(48.0 * meters_per_pixel);
    const double east = longitude_degrees * 111320.0 *
                        std::cos(latitude_degrees * 0.017453292519943295);
    const double north = latitude_degrees * 110540.0;
    grid.step_px = step_m / meters_per_pixel;
    grid.west_px = (east - std::floor(east / step_m) * step_m) / meters_per_pixel;
    grid.north_px = (std::ceil(north / step_m) * step_m - north) / meters_per_pixel;
    return grid;
}

} // namespace
