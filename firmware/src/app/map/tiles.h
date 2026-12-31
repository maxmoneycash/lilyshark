#pragma once

// The picture under the map: tiles from a file, tiles baked into the firmware,
// or a plain distance grid when there is neither.

#include "../layout.h"
#include "../state.h"
#include "geometry.h"

namespace {

/// Ground with no picture of it: a plain grid, and nothing else.
///
/// This used to draw invented terrain -- hills, water, parks and streets, all
/// from a hash of the coordinates -- which looked like a map of wherever you
/// were standing and was a map of nowhere. The grid is anchored to the ground,
/// so it moves with you and its spacing is a real distance.
void paint_field_pixels(std::uint16_t *pixels, double origin_lat, double origin_lon,
                        double meters_per_pixel) noexcept
{
    if (pixels == nullptr || meters_per_pixel <= 0.0) return;
    const std::uint16_t ground = lv_color_to_u16(kMapNoImageryGround);
    const std::uint16_t line = lv_color_to_u16(kMapNoImageryLine);
    const std::size_t total = static_cast<std::size_t>(kSatelliteWidth) *
                              static_cast<std::size_t>(kSatelliteHeight);
    for (std::size_t index = 0; index < total; ++index) pixels[index] = ground;

    const MapGroundGrid grid = map_ground_grid(origin_lat, origin_lon, meters_per_pixel);
    for (double x = grid.first_x(kSatelliteWidth / 2); x < kSatelliteWidth; x += grid.step_px) {
        const int column = static_cast<int>(std::lround(x));
        if (column < 0 || column >= kSatelliteWidth) continue;
        for (lv_coord_t y = 0; y < kSatelliteHeight; ++y) {
            pixels[static_cast<std::size_t>(y) * kSatelliteWidth +
                   static_cast<std::size_t>(column)] = line;
        }
    }
    for (double y = grid.first_y(kSatelliteHeight / 2); y < kSatelliteHeight;
         y += grid.step_px) {
        const int row = static_cast<int>(std::lround(y));
        if (row < 0 || row >= kSatelliteHeight) continue;
        for (lv_coord_t x = 0; x < kSatelliteWidth; ++x) {
            pixels[static_cast<std::size_t>(row) * kSatelliteWidth +
                   static_cast<std::size_t>(x)] = line;
        }
    }
}

#if !defined(LILYSHARK_DEVICE) || defined(ESP_PLATFORM)
bool load_map_pixels_from_file(const char *path, std::uint16_t *dest) noexcept
{
    if (path == nullptr || path[0] == '\0' || dest == nullptr) return false;
#if defined(ESP_PLATFORM)
    if (!sd_mounted) return false;
    fs::File file = SD.open(path);
    if (!file) return false;
    const std::size_t want =
        static_cast<std::size_t>(kSatelliteWidth * kSatelliteHeight) * sizeof(std::uint16_t);
    const std::size_t got = file.read(reinterpret_cast<std::uint8_t *>(dest), want);
    file.close();
    return got == want;
#else
    FILE *file = std::fopen(path, "rb");
    if (file == nullptr) return false;
    const std::size_t want =
        static_cast<std::size_t>(kSatelliteWidth * kSatelliteHeight) * sizeof(std::uint16_t);
    const std::size_t got = std::fread(dest, 1, want, file);
    std::fclose(file);
    return got == want;
#endif
}

double map_cell_coord(double degrees) noexcept
{
    return std::round(degrees * 1000.0) / 1000.0;
}

void blit_map_tile(const std::uint16_t *src, std::uint16_t *dest, int offset_x,
                   int offset_y) noexcept
{
    if (src == nullptr || dest == nullptr) return;
    for (lv_coord_t y = 0; y < kSatelliteHeight; ++y) {
        const int dy = static_cast<int>(y) + offset_y;
        if (dy < 0 || dy >= kSatelliteHeight) continue;
        for (lv_coord_t x = 0; x < kSatelliteWidth; ++x) {
            const int dx = static_cast<int>(x) + offset_x;
            if (dx < 0 || dx >= kSatelliteWidth) continue;
            dest[static_cast<std::size_t>(dy) * kSatelliteWidth + static_cast<std::size_t>(dx)] =
                src[static_cast<std::size_t>(y) * kSatelliteWidth + static_cast<std::size_t>(x)];
        }
    }
}

// A microSD tile pyramid, so the map works away from the baked location.
//
// Tiles baked into flash cover one spot. Drive out of it and the imagery is
// gone, and putting it back means a rebuild and a reflash. Card tiles are laid
// out on the Web Mercator pixel grid instead: tile (i, j) at zoom z is exactly
// the world pixels [i*320, i*320+320) by [j*204, j*204+204), so they tile the
// plane with no gaps and no overlap. The 0.001-degree cell scheme cannot do
// that -- a cell is 55 m by 87 m while a z20 tile spans only 37 m, so at deep
// zoom neighbouring cells fall short of each other and leave holes.
constexpr double kMapBasePx = 256.0;

double map_world_span_px(int zoom) noexcept
{
    return kMapBasePx * static_cast<double>(1UL << static_cast<unsigned>(zoom));
}

double map_world_px_x(double longitude_degrees, int zoom) noexcept
{
    return (longitude_degrees + 180.0) / 360.0 * map_world_span_px(zoom);
}

double map_world_px_y(double latitude_degrees, int zoom) noexcept
{
    const double sine = std::sin(latitude_degrees * 0.017453292519943295);
    const double clamped = sine > 0.9999 ? 0.9999 : (sine < -0.9999 ? -0.9999 : sine);
    return (0.5 - std::log((1.0 + clamped) / (1.0 - clamped)) /
                     (4.0 * 3.14159265358979323846)) *
           map_world_span_px(zoom);
}

// Where the card is mounted on device. On the host the same layout lives in
// the working tree, so the arithmetic can be exercised without a card.
#if defined(ESP_PLATFORM)
constexpr const char *kMapCardRoot = "/maps";
#else
constexpr const char *kMapCardRoot = "assets/maps/card";
#endif

double map_lon_at_world_px(double px, int zoom) noexcept
{
    return px / map_world_span_px(zoom) * 360.0 - 180.0;
}

double map_lat_at_world_px(double py, int zoom) noexcept
{
    const double n = 3.14159265358979323846 * (1.0 - 2.0 * py / map_world_span_px(zoom));
    return std::atan(std::sinh(n)) * 57.29577951308232;
}

/// Which card tiles cover this view, and where the first one lands. Split out
/// from the blit so the arithmetic is testable with no card present -- getting
/// an offset sign wrong here is exactly what put the imagery off screen before.
struct MapCardPlacement {
    long first_x = 0;
    long last_x = 0;
    long first_y = 0;
    long last_y = 0;
    int offset_x = 0;
    int offset_y = 0;
};

MapCardPlacement map_card_placement(double latitude_degrees, double longitude_degrees,
                                    int zoom) noexcept
{
    const double left_px = map_world_px_x(longitude_degrees, zoom) -
                           static_cast<double>(kSatelliteWidth) / 2.0;
    const double top_px = map_world_px_y(latitude_degrees, zoom) -
                          static_cast<double>(kSatelliteHeight) / 2.0;
    MapCardPlacement placement{};
    placement.first_x = static_cast<long>(std::floor(left_px / kSatelliteWidth));
    placement.last_x = static_cast<long>(
        std::floor((left_px + kSatelliteWidth - 1.0) / kSatelliteWidth));
    placement.first_y = static_cast<long>(std::floor(top_px / kSatelliteHeight));
    placement.last_y = static_cast<long>(
        std::floor((top_px + kSatelliteHeight - 1.0) / kSatelliteHeight));
    placement.offset_x = static_cast<int>(
        std::lround(static_cast<double>(placement.first_x) * kSatelliteWidth - left_px));
    placement.offset_y = static_cast<int>(
        std::lround(static_cast<double>(placement.first_y) * kSatelliteHeight - top_px));
    return placement;
}

bool load_map_grid_tile(int zoom, long tile_x, long tile_y, std::uint16_t *dest) noexcept
{
    const char *kind = map_satellite ? "sat" : "dark";
    char path[128]{};
    std::snprintf(path, sizeof(path), "%s/%s/z%d/%ld_%ld.rgb565", kMapCardRoot, kind,
                  zoom, tile_x, tile_y);
    return load_map_pixels_from_file(path, dest);
}

/// Paint whatever the card holds for this view. True if any tile landed;
/// missing neighbours leave the chart underneath showing, which is what you
/// want at the edge of the area you prepared rather than a black band.
bool blit_map_card(std::uint16_t *pixels, std::uint16_t *scratch,
                   double latitude_degrees, double longitude_degrees, int zoom,
                   bool *fully_covered = nullptr) noexcept
{
    if (fully_covered != nullptr) *fully_covered = false;
    if (pixels == nullptr || scratch == nullptr) return false;
    const MapCardPlacement placement =
        map_card_placement(latitude_degrees, longitude_degrees, zoom);
    long wanted = 0;
    long loaded = 0;
    for (long tile_y = placement.first_y; tile_y <= placement.last_y; ++tile_y) {
        for (long tile_x = placement.first_x; tile_x <= placement.last_x; ++tile_x) {
            ++wanted;
            if (!load_map_grid_tile(zoom, tile_x, tile_y, scratch)) continue;
            ++loaded;
            const int offset_x =
                placement.offset_x +
                static_cast<int>(tile_x - placement.first_x) * kSatelliteWidth;
            const int offset_y =
                placement.offset_y +
                static_cast<int>(tile_y - placement.first_y) * kSatelliteHeight;
            blit_map_tile(scratch, pixels, offset_x, offset_y);
        }
    }
    if (fully_covered != nullptr) *fully_covered = loaded == wanted && wanted > 0;
    return loaded > 0;
}

bool try_load_map_cell(double cell_lat, double cell_lon, std::uint16_t *dest) noexcept
{
    if (dest == nullptr) return false;
    const char *kind = map_satellite ? "sat" : "dark";
#if !defined(LILYSHARK_DEVICE)
    char bundled[256]{};
    std::snprintf(bundled, sizeof(bundled),
                  "assets/maps/%s_%.3f_%.3f_z%d.rgb565",
                  kind, cell_lat, cell_lon, map_zoom);
    if (map_bundled_tiles_only) return load_map_pixels_from_file(bundled, dest);
    char cached[256]{};
    std::snprintf(cached, sizeof(cached),
                  "/tmp/lilyshark-%s-%.3f_%.3f_z%d.rgb565",
                  kind, cell_lat, cell_lon, map_zoom);
    return load_map_pixels_from_file(cached, dest) ||
           load_map_pixels_from_file(bundled, dest);
#else
    // microSD first so a card can always override or extend the imagery.
    char sd_path[96]{};
    std::snprintf(sd_path, sizeof(sd_path), "/maps/%s_%.3f_%.3f_z%d.rgb565",
                  kind, cell_lat, cell_lon, map_zoom);
    if (load_map_pixels_from_file(sd_path, dest)) return true;
    // Then the tiles baked into flash, so a device with no card still shows
    // a real map instead of an empty grid.
    const std::uint16_t *baked = ::lilyshark::bakedMapTile(kind, cell_lat, cell_lon, map_zoom);
    if (baked != nullptr) {
        std::memcpy(dest, baked,
                    static_cast<std::size_t>(kSatelliteWidth) *
                        static_cast<std::size_t>(kSatelliteHeight) * sizeof(std::uint16_t));
        return true;
    }
    // Past the deepest imagery, magnify the closest tile rather than dropping
    // to the bare grid. The picture gains no detail — the source has none —
    // but the marks keep spreading apart, which is the point of zooming in on
    // two operators standing together.
    const int deepest =
        ::lilyshark::bakedMapTileZoomAtOrBelow(kind, cell_lat, cell_lon, map_zoom);
    if (deepest > 0 && deepest < map_zoom) {
        const std::uint16_t *coarse =
            ::lilyshark::bakedMapTile(kind, cell_lat, cell_lon, deepest);
        if (coarse != nullptr) {
            const int factor = 1 << (map_zoom - deepest);
            for (lv_coord_t y = 0; y < kSatelliteHeight; ++y) {
                // Sample about the tile centre so magnifying does not drift.
                const int sy = kSatelliteHeight / 2 +
                               ((static_cast<int>(y) - kSatelliteHeight / 2) / factor);
                for (lv_coord_t x = 0; x < kSatelliteWidth; ++x) {
                    const int sx = kSatelliteWidth / 2 +
                                   ((static_cast<int>(x) - kSatelliteWidth / 2) / factor);
                    dest[static_cast<std::size_t>(y) * kSatelliteWidth +
                         static_cast<std::size_t>(x)] =
                        coarse[static_cast<std::size_t>(sy) * kSatelliteWidth +
                               static_cast<std::size_t>(sx)];
                }
            }
            return true;
        }
    }
    return false;
#endif
}

bool fetch_map_cell(double cell_lat, double cell_lon, std::uint16_t *dest) noexcept
{
#if !defined(LILYSHARK_DEVICE)
    if (map_bundled_tiles_only) return false;
    const char *skip = std::getenv("LILYSHARK_SATELLITE_FETCH");
    if (skip != nullptr && std::strcmp(skip, "0") == 0) return false;
    const char *kind = map_satellite ? "sat" : "dark";
    char cached[256]{};
    std::snprintf(cached, sizeof(cached),
                  "/tmp/lilyshark-%s-%.3f_%.3f_z%d.rgb565",
                  kind, cell_lat, cell_lon, map_zoom);
    char command[768]{};
    std::snprintf(command, sizeof(command),
                  "python3 ../scripts/maps/fetch_satellite_map.py --lat %.6f --lon %.6f "
                  "--zoom %d --style %s --width %d --height %d --out %s >/dev/null 2>&1",
                  cell_lat, cell_lon, map_zoom,
                  map_satellite ? "satellite" : "dark",
                  kSatelliteWidth, kSatelliteHeight, cached);
    return std::system(command) == 0 && load_map_pixels_from_file(cached, dest);
#else
    (void)cell_lat;
    (void)cell_lon;
    (void)dest;
    return false;
#endif
}

#if defined(LILYSHARK_DEVICE)
/// Cover the view with baked imagery even when the view has walked away from
/// the tile it was baked for.
///
/// A tile is a fixed 320x204 window on the ground, so the deeper the zoom the
/// less ground it spans: at z20 it is 37 m across. Standing 46 m from where
/// the tiles were baked put every fine tile entirely off screen and the map
/// fell back to a bare chart. This walks out to coarser zooms until it finds a
/// tile wide enough to contain the view, then magnifies it into place. Coarser
/// means blurrier, never blank.
bool blit_baked_coverage(std::uint16_t *pixels, double view_lat, double view_lon,
                         double mpp, int *used_zoom = nullptr) noexcept
{
    if (pixels == nullptr || !::lilyshark::hasBakedMapTiles()) return false;
    const char *kind = map_chart ? "cht" : (map_satellite ? "sat" : "dark");
    if (map_chart) return false;

    const double baked_lat = ::lilyshark::bakedMapTileLat();
    const double baked_lon = ::lilyshark::bakedMapTileLon();
    const double lat_rad = view_lat * 0.017453292519943295;
    // Offset of the tile centre from the view centre, in metres.
    const double de = (baked_lon - view_lon) * 111320.0 * std::cos(lat_rad);
    const double dn = (baked_lat - view_lat) * 110540.0;

    const double view_half_w = mpp * kSatelliteWidth * 0.5;
    const double view_half_h = mpp * kSatelliteHeight * 0.5;

    for (int zoom = map_zoom; zoom >= kMapZoomMin; --zoom) {
        const std::uint16_t *tile =
            ::lilyshark::bakedMapTile(kind, baked_lat, baked_lon, zoom);
        if (tile == nullptr) continue;
        const double tile_mpp = map_meters_per_pixel_at(view_lat, zoom);
        const double tile_half_w = tile_mpp * kSatelliteWidth * 0.5;
        const double tile_half_h = tile_mpp * kSatelliteHeight * 0.5;
        // Require the tile to contain the whole view, not merely overlap it,
        // so the screen never ends up half imagery and half nothing.
        if (std::fabs(de) + view_half_w > tile_half_w) continue;
        if (std::fabs(dn) + view_half_h > tile_half_h) continue;

        // The source column for a screen column does not depend on the row.
        // Computed per pixel this was 65 280 double divisions and lrounds a
        // frame, on a chip with no hardware double; per axis it is 524.
        std::array<int, static_cast<std::size_t>(kSatelliteWidth)> source_x{};
        for (lv_coord_t x = 0; x < kSatelliteWidth; ++x) {
            const double east_m =
                (static_cast<double>(x) - static_cast<double>(kSatelliteWidth) * 0.5) * mpp;
            source_x[static_cast<std::size_t>(x)] = static_cast<int>(std::lround(
                static_cast<double>(kSatelliteWidth) * 0.5 + (east_m - de) / tile_mpp));
        }
        for (lv_coord_t y = 0; y < kSatelliteHeight; ++y) {
            const double north_m = (static_cast<double>(kSatelliteHeight) * 0.5 -
                                    static_cast<double>(y)) * mpp;
            const int sy = static_cast<int>(std::lround(
                static_cast<double>(kSatelliteHeight) * 0.5 - (north_m - dn) / tile_mpp));
            if (sy < 0 || sy >= kSatelliteHeight) continue;
            const std::uint16_t *source_row =
                tile + static_cast<std::size_t>(sy) * kSatelliteWidth;
            std::uint16_t *dest_row = pixels + static_cast<std::size_t>(y) * kSatelliteWidth;
            for (lv_coord_t x = 0; x < kSatelliteWidth; ++x) {
                const int sx = source_x[static_cast<std::size_t>(x)];
                if (sx < 0 || sx >= kSatelliteWidth) continue;
                dest_row[static_cast<std::size_t>(x)] =
                    source_row[static_cast<std::size_t>(sx)];
            }
        }
        if (used_zoom != nullptr) *used_zoom = zoom;
        return true;
    }
    return false;
}
#endif

bool ensure_field_map(double latitude_degrees, double longitude_degrees) noexcept
{
    std::uint16_t *pixels = satellite_pixel_ptr();
    if (pixels == nullptr) return false;
    const char *kind = map_chart ? "cht" : (map_satellite ? "sat" : "dark");
    const double mpp = map_meters_per_pixel(latitude_degrees);
    const double lat_rad = latitude_degrees * 0.017453292519943295;
    const double m_per_lon = 111320.0 * std::cos(lat_rad);
    const int qe = static_cast<int>(std::lround((longitude_degrees * m_per_lon) / mpp));
    const int qn = static_cast<int>(std::lround((latitude_degrees * 110540.0) / mpp));
    char key[56]{};
    std::snprintf(key, sizeof(key), "%d_%d_z%d_%s", qe, qn, map_zoom, kind);
    if (satellite_ready && std::strcmp(key, satellite_cache_key) == 0) {
        return map_using_imagery;
    }

    map_using_imagery = false;
    map_imagery_edge = false;
    if (map_chart) {
        paint_field_pixels(pixels, latitude_degrees, longitude_degrees, mpp);
        std::snprintf(satellite_cache_key, sizeof(satellite_cache_key), "%s", key);
        satellite_ready = true;
        return false;
    }

    const double cell_lat = map_cell_coord(latitude_degrees);
    const double cell_lon = map_cell_coord(longitude_degrees);
    std::uint16_t *scratch = satellite_scratch_ptr();
    if (scratch == nullptr) {
        paint_field_pixels(pixels, latitude_degrees, longitude_degrees, mpp);
        if (try_load_map_cell(cell_lat, cell_lon, pixels) ||
            fetch_map_cell(cell_lat, cell_lon, pixels)) {
            map_using_imagery = true;
        }
        std::snprintf(satellite_cache_key, sizeof(satellite_cache_key), "%s", key);
        satellite_ready = true;
        return map_using_imagery;
    }

    // Imagery that covers the whole frame is tried before anything is drawn.
    // A redraw happens on every tap, zoom step and pan, so nothing is painted
    // that imagery is about to hide.
    //
    // The card outranks flash: it is the only imagery that follows you off the
    // baked spot.
    bool card_covered_everything = false;
    if (blit_map_card(pixels, scratch, latitude_degrees, longitude_degrees, map_zoom,
                      &card_covered_everything) &&
        card_covered_everything) {
        map_using_imagery = true;
        std::snprintf(satellite_cache_key, sizeof(satellite_cache_key), "%s", key);
        satellite_ready = true;
        return true;
    }
#if defined(LILYSHARK_DEVICE)
    {
        int covered_zoom = 0;
        if (blit_baked_coverage(pixels, latitude_degrees, longitude_degrees, mpp,
                                &covered_zoom)) {
            map_using_imagery = true;
            // Only an edge if it had to reach for a coarser tile to fill the view.
            map_imagery_edge = covered_zoom != map_zoom;
            std::snprintf(satellite_cache_key, sizeof(satellite_cache_key), "%s", key);
            satellite_ready = true;
            return true;
        }
    }
#endif

    // Nothing covers the whole frame, so what is missing shows as bare grid.
    paint_field_pixels(pixels, latitude_degrees, longitude_degrees, mpp);
    if (blit_map_card(pixels, scratch, latitude_degrees, longitude_degrees, map_zoom,
                      nullptr)) {
        map_using_imagery = true;
        map_imagery_edge = true;
    }

    if (!try_load_map_cell(cell_lat, cell_lon, scratch)) {
        (void)fetch_map_cell(cell_lat, cell_lon, scratch);
    }

    const auto blit_cell = [&](double tlat, double tlon) noexcept {
        // Where it lands first, and only then whether to pay for it. Loading a
        // cell can magnify a whole 320x204 tile, and at deep zoom every one of
        // the eight neighbours is off screen -- cells sit 55 m to 87 m apart
        // while the screen spans 37 m. Deciding after the fact meant eight
        // full-frame magnifies and eight full-frame blits per redraw, all of
        // it painting nothing, on every single tap.
        const int offset_x = static_cast<int>(std::lround(
            ((tlon - longitude_degrees) * m_per_lon) / mpp));
        const int offset_y = static_cast<int>(std::lround(
            ((latitude_degrees - tlat) * 110540.0) / mpp));
        if (offset_x <= -kSatelliteWidth || offset_x >= kSatelliteWidth) return;
        if (offset_y <= -kSatelliteHeight || offset_y >= kSatelliteHeight) return;
        if (!try_load_map_cell(tlat, tlon, scratch)) return;
        blit_map_tile(scratch, pixels, offset_x, offset_y);
        map_using_imagery = true;
        if (offset_x != 0 || offset_y != 0) map_imagery_edge = true;
    };
    for (int dlat = -1; dlat <= 1; ++dlat) {
        for (int dlon = -1; dlon <= 1; ++dlon) {
            if (dlat == 0 && dlon == 0) continue;
            blit_cell(cell_lat + static_cast<double>(dlat) * 0.001,
                      cell_lon + static_cast<double>(dlon) * 0.001);
        }
    }
#if defined(LILYSHARK_DEVICE)
    // Cells are 0.001 deg (~55 m at this latitude) but a tile covers well over
    // a kilometre, so imagery baked for one cell still fills the screen from
    // several cells away. Try it wherever the view is: blit_cell georeferences
    // it by its own centre, and blit_map_tile clips it if it lands off screen.
    blit_cell(::lilyshark::bakedMapTileLat(), ::lilyshark::bakedMapTileLon());
#endif
    blit_cell(cell_lat, cell_lon);

    std::snprintf(satellite_cache_key, sizeof(satellite_cache_key), "%s", key);
    satellite_ready = true;
    return map_using_imagery;
}

#endif

} // namespace
