#pragma once

// Drawing a sweep: the trace, its peak hold, the noise floor and the channel.

#include "drawing.h"
#include "state.h"
#include "view_options.h"

namespace {

/// The strongest thing ever seen at each frequency of one band, kept across
/// sweeps.
///
/// A single sweep is a snapshot a few hundred milliseconds wide. A neighbour
/// who keys up between two of them leaves no mark on either, so the screen can
/// show a clean band all evening while the channel is in fact contested.
/// Holding the maximum per frequency is the one thing a spectrum display does
/// that a still picture cannot, and this deck was not doing it.
struct SpectrumPeakHold {
    // Bin indices, in which a LOWER index is a STRONGER signal. The sentinel
    // is one past the last real bin: "nothing has been heard here yet", which
    // is a different fact from bin 32, a real reading of -139 dBm or below.
    static constexpr std::uint8_t kUnheard = static_cast<std::uint8_t>(kSpectrumPowerBinCount);

    std::uint32_t start_frequency_hz = 0;
    std::uint32_t end_frequency_hz = 0;
    std::uint16_t point_count = 0;
    // Indexed by sweep point, so a held mark stays over the frequency it was
    // measured at without a second frequency convention to drift out of step
    // with the one the sweep result already carries.
    std::array<std::uint8_t, kMaxSpectrumSweepPoints> strongest_bin{};

    SpectrumPeakHold() noexcept { strongest_bin.fill(kUnheard); }
};

/// The live peak-hold trace. One band at a time: retuning restarts it, because
/// marks from the old plan would sit at frequencies nobody scanned.
SpectrumPeakHold spectrum_peak_hold{};

/// One power bin is 4 dB wide. A frequency counts as carrying signal only when
/// something at it landed at least this far above a noise floor -- either its
/// own modal bin or the band's. Testing against the point's own floor alone
/// misses a carrier steady enough to fill its whole histogram; testing against
/// the band floor alone misses a weak signal where the floor is uneven.
constexpr std::uint8_t kSpectrumSignalMarginBins = 2;

/// Tenths of a dBm to whole dBm. These readings are negative and C++ division
/// truncates toward zero, which would report every fractional floor a decibel
/// hotter than it measured.
int spectrum_whole_dbm(std::int16_t dbm_x10) noexcept
{
    return static_cast<int>((dbm_x10 - (dbm_x10 < 0 ? 5 : -5)) / 10);
}

/// Traces over the density heatmap: the strongest return at each frequency,
/// the noise floor under it, and the peak hold above it.
///
/// The sweep already carries a full 33-bin power histogram per frequency, and
/// the heatmap renders all of it -- but density alone does not answer the two
/// questions an operator actually has, which are "how strong is the strongest
/// thing here" and "how far above the floor is it". summarizeSpectrumBins
/// computes both per point and the display was throwing them away.
struct SpectrumTraceStats {
    // At least one scanned frequency reported samples. False with points
    // collected means the scanner ran and returned empty histograms, which is
    // a fault report, not a quiet band.
    bool measured = false;
    // At least one of those frequencies rose above the noise floor. False is
    // the honest "swept, heard nothing" -- not the same as never swept.
    bool heard_signal = false;
    std::uint16_t measured_points = 0;
    std::int16_t peak_dbm_x10 = 0;
    std::uint32_t peak_hz = 0;
    std::int16_t floor_dbm_x10 = 0;
    std::uint32_t occupied_permille = 0;
    // The loudest level the hold has ever carried on this band. Where it was
    // heard is the amber trace's own position on the chart, which is why no
    // frequency is carried here.
    bool hold_valid = false;
    std::int16_t hold_dbm_x10 = 0;
};

SpectrumTraceStats draw_spectrum_traces(lv_obj_t *canvas, const SpectrumSweepResult &result,
                                        std::uint16_t planned_point_count, lv_coord_t width,
                                        lv_coord_t height, SpectrumPeakHold &hold) noexcept
{
    SpectrumTraceStats stats{};
    if (canvas == nullptr || result.point_count == 0U || planned_point_count == 0U) return stats;
    const std::size_t measured_points = result.point_count < planned_point_count
        ? result.point_count : planned_point_count;

    // Pass one: the band's own noise floor, from the frequencies actually
    // scanned. Accumulating this over pixel columns instead would weight the
    // points that happen to be drawn twice as wide.
    std::int32_t floor_sum_x10 = 0;
    std::int32_t floor_bin_sum = 0;
    std::uint32_t floor_terms = 0;
    std::uint64_t above_floor = 0;
    std::uint64_t total = 0;
    for (std::size_t point = 0; point < measured_points; ++point) {
        const SpectrumBinSummary summary = summarizeSpectrumBins(result.points[point].counts);
        if (!summary.has_samples) continue;
        total += summary.total_samples;
        // Stronger than the measured floor, not merely out of the catch-all
        // bin. Bin 0 is -11 dBm and bin 32 is the -139 floor, so a stronger
        // signal is a *lower* index than the modal one. Counting anything
        // outside bin 32 called a band with any noise floor at all 100% busy.
        for (std::size_t bin = 0; bin < summary.modal_bin; ++bin) {
            above_floor += result.points[point].counts[bin];
        }
        floor_sum_x10 += spectrumBinDbmX10(summary.modal_bin);
        floor_bin_sum += summary.modal_bin;
        ++floor_terms;
    }
    if (floor_terms == 0U) return stats;
    stats.measured = true;
    stats.measured_points = static_cast<std::uint16_t>(floor_terms);
    stats.floor_dbm_x10 = static_cast<std::int16_t>(floor_sum_x10 /
                                                    static_cast<std::int32_t>(floor_terms));
    stats.occupied_permille = total == 0U ? 0U :
        static_cast<std::uint32_t>((above_floor * 1000ULL) / total);
    const std::int32_t band_floor_bin = floor_bin_sum / static_cast<std::int32_t>(floor_terms);

    // A retune is not more of the same measurement.
    const std::uint16_t hold_points = planned_point_count > kMaxSpectrumSweepPoints
        ? static_cast<std::uint16_t>(kMaxSpectrumSweepPoints) : planned_point_count;
    if (hold.start_frequency_hz != result.request.start_frequency_hz ||
        hold.end_frequency_hz != result.request.end_frequency_hz ||
        hold.point_count != hold_points) {
        hold = SpectrumPeakHold{};
        hold.start_frequency_hz = result.request.start_frequency_hz;
        hold.end_frequency_hz = result.request.end_frequency_hz;
        hold.point_count = hold_points;
    }

    // Pass two: which frequencies carry signal, what the loudest of them is,
    // and what the hold has ever seen. Folding the same finished sweep in
    // again is harmless because a maximum is idempotent, which matters because
    // the screen redraws far more often than the radio finishes a pass.
    std::int16_t best_dbm_x10 = 0;
    for (std::size_t point = 0; point < measured_points; ++point) {
        const SpectrumBinSummary summary = summarizeSpectrumBins(result.points[point].counts);
        if (!summary.has_above_floor_samples) continue;
        const std::int32_t strongest = summary.strongest_nonzero_bin;
        if (strongest + kSpectrumSignalMarginBins > summary.modal_bin &&
            strongest + kSpectrumSignalMarginBins > band_floor_bin) {
            continue;
        }
        const std::int16_t dbm_x10 = spectrumBinDbmX10(summary.strongest_nonzero_bin);
        if (!stats.heard_signal || dbm_x10 > best_dbm_x10) {
            best_dbm_x10 = dbm_x10;
            stats.peak_hz = result.points[point].frequency_hz;
        }
        stats.heard_signal = true;
        if (summary.strongest_nonzero_bin < hold.strongest_bin[point]) {
            hold.strongest_bin[point] = summary.strongest_nonzero_bin;
        }
    }
    stats.peak_dbm_x10 = stats.heard_signal ? best_dbm_x10 : stats.floor_dbm_x10;
    for (std::size_t point = 0; point < hold.point_count; ++point) {
        if (hold.strongest_bin[point] >= SpectrumPeakHold::kUnheard) continue;
        const std::int16_t dbm_x10 = spectrumBinDbmX10(hold.strongest_bin[point]);
        if (!stats.hold_valid || dbm_x10 > stats.hold_dbm_x10) {
            stats.hold_dbm_x10 = dbm_x10;
            stats.hold_valid = true;
        }
    }

    // A bin index maps to a row the same way the heatmap maps it, so the
    // trace lands on the band it describes rather than beside it.
    const auto row_for_bin = [height](std::size_t bin) noexcept {
        lv_coord_t row = static_cast<lv_coord_t>(bin * static_cast<std::size_t>(height) /
                                                 kSpectrumPowerBinCount);
        if (row < 0) row = 0;
        if (row >= height) row = static_cast<lv_coord_t>(height - 1);
        return row;
    };
    // Joined to the previous column, so a trace crossing several rows in one
    // step reads as a line rather than a dotted stack.
    const auto vertical = [canvas, height](lv_coord_t column, lv_coord_t from,
                                           lv_coord_t to, lv_color_t ink) noexcept {
        lv_coord_t lo = from < to ? from : to;
        lv_coord_t hi = from < to ? to : from;
        if (lo < 0) lo = 0;
        if (hi >= height) hi = static_cast<lv_coord_t>(height - 1);
        for (lv_coord_t row = lo; row <= hi; ++row) {
            lv_canvas_set_px(canvas, column, row, ink, LV_OPA_COVER);
        }
    };

    // Pass three: the drawing. The hold is drawn only where it stands above
    // what is arriving right now. Drawn everywhere it would either bury the
    // live trace under history or, where the two agree, be buried by it --
    // either way showing nothing. A floating amber mark over the white trace
    // is the whole message: something louder than this was here.
    lv_coord_t previous_hold_y = -1;
    lv_coord_t previous_peak_y = -1;
    lv_coord_t previous_floor_y = -1;
    for (lv_coord_t px = 0; px < width; ++px) {
        const std::size_t point = static_cast<std::size_t>(px) * planned_point_count /
                                  static_cast<std::size_t>(width);
        if (point >= measured_points) continue;
        const SpectrumBinSummary summary = summarizeSpectrumBins(result.points[point].counts);
        if (!summary.has_samples) {
            previous_peak_y = -1;
            previous_floor_y = -1;
            previous_hold_y = -1;
            continue;
        }
        const lv_coord_t peak_y = row_for_bin(summary.strongest_nonzero_bin);
        const lv_coord_t floor_y = row_for_bin(summary.modal_bin);
        if (summary.has_above_floor_samples) {
            vertical(px, previous_peak_y < 0 ? peak_y : previous_peak_y, peak_y, theme::text());
            previous_peak_y = peak_y;
        } else {
            previous_peak_y = -1;
        }
        vertical(px, previous_floor_y < 0 ? floor_y : previous_floor_y, floor_y, theme::cyan());
        previous_floor_y = floor_y;

        const std::uint8_t held = point < hold.point_count ? hold.strongest_bin[point]
                                                           : SpectrumPeakHold::kUnheard;
        if (held < summary.strongest_nonzero_bin) {
            const lv_coord_t hold_y = row_for_bin(held);
            vertical(px, previous_hold_y < 0 ? hold_y : previous_hold_y, hold_y, theme::amber());
            previous_hold_y = hold_y;
        } else {
            previous_hold_y = -1;
        }
    }
    return stats;
}

/// Every frequency column the sweep has not reached, marked as unmeasured.
///
/// The heatmap's own empty colour is what a scanned frequency with no returns
/// looks like, so leaving the unscanned part of the band in it drew a
/// measurement of silence over ground nobody had listened to. A diagonal hatch
/// in the grid ink cannot be mistaken for a reading.
void hatch_unswept_spectrum(lv_obj_t *canvas, lv_coord_t from_column, lv_coord_t end_column,
                            lv_coord_t height) noexcept
{
    if (canvas == nullptr) return;
    for (lv_coord_t px = from_column < 0 ? 0 : from_column; px < end_column; ++px) {
        for (lv_coord_t py = (px % 8); py < height; py += 8) {
            lv_canvas_set_px(canvas, px, py, theme::grid(), LV_OPA_COVER);
        }
    }
}

/// What is loudest and where, in a sentence, with no arithmetic left for the
/// operator. Shared by the deck and the desktop preview so the two cannot
/// describe the same band differently.
void draw_spectrum_loudest_line(lv_obj_t *parent, const SpectrumTraceStats &traces,
                                lv_coord_t y, bool partial) noexcept
{
    char line[72]{};
    if (!traces.measured) {
        put_label(parent, "SWEPT, BUT THE SCANNER RETURNED NO SAMPLES", 16, y,
                  theme::fault(), &font_pixel_6x8);
        return;
    }
    if (!traces.heard_signal) {
        std::snprintf(line, sizeof(line), "SWEPT %u BINS - NOTHING ABOVE THE %d DBM FLOOR",
                      static_cast<unsigned>(traces.measured_points),
                      spectrum_whole_dbm(traces.floor_dbm_x10));
        put_label(parent, line, 16, y, theme::cyan(), &font_pixel_6x8);
        return;
    }
    if (partial) {
        std::snprintf(line, sizeof(line), "PARTIAL: LOUDEST %.3f MHZ  %d DBM",
                      static_cast<double>(traces.peak_hz) / 1000000.0,
                      spectrum_whole_dbm(traces.peak_dbm_x10));
    } else {
        std::snprintf(line, sizeof(line), "LOUDEST %.3f MHZ  %d DBM  %d DB OVER FLOOR",
                      static_cast<double>(traces.peak_hz) / 1000000.0,
                      spectrum_whole_dbm(traces.peak_dbm_x10),
                      spectrum_whole_dbm(static_cast<std::int16_t>(traces.peak_dbm_x10 -
                                                                   traces.floor_dbm_x10)));
    }
    put_label(parent, line, 16, y, theme::text(), &font_pixel_6x8);
}

/// The supporting numbers, each in the colour of the trace it belongs to.
void draw_spectrum_floor_line(lv_obj_t *parent, const SpectrumTraceStats &traces,
                              lv_coord_t y) noexcept
{
    if (!traces.measured) return;
    char line[48]{};
    std::snprintf(line, sizeof(line), "FLOOR %d DBM  IN USE %lu.%lu%%",
                  spectrum_whole_dbm(traces.floor_dbm_x10),
                  static_cast<unsigned long>(traces.occupied_permille / 10U),
                  static_cast<unsigned long>(traces.occupied_permille % 10U));
    put_label(parent, line, 16, y, theme::cyan(), &font_pixel_6x8);
    if (!traces.hold_valid) return;
    std::snprintf(line, sizeof(line), "HOLD %d DBM", spectrum_whole_dbm(traces.hold_dbm_x10));
    put_label(parent, line, 196, y, theme::amber(), &font_pixel_6x8);
}

/// Where the radio is actually configured to talk, marked on the sweep. The
/// question a spectral scan is run to answer is almost always "is my channel
/// clear", and that needs the channel drawn on the same axis as the noise.
void draw_spectrum_channel_marker(lv_obj_t *parent, lv_coord_t x, lv_coord_t y,
                                  lv_coord_t width, lv_coord_t height,
                                  std::uint32_t start_hz, std::uint32_t end_hz,
                                  std::uint32_t center_hz, std::uint32_t bandwidth_hz) noexcept
{
    if (end_hz <= start_hz || center_hz < start_hz || center_hz > end_hz) return;
    const std::uint32_t span_hz = end_hz - start_hz;
    const auto column = [&](std::uint32_t hz) noexcept {
        if (hz <= start_hz) return x;
        if (hz >= end_hz) return static_cast<lv_coord_t>(x + width - 1);
        return static_cast<lv_coord_t>(
            x + static_cast<lv_coord_t>((static_cast<std::uint64_t>(hz - start_hz) *
                                         static_cast<std::uint64_t>(width)) / span_hz));
    };
    const std::uint32_t half = bandwidth_hz / 2U;
    const lv_coord_t left = column(center_hz > half ? center_hz - half : start_hz);
    const lv_coord_t right = column(center_hz + half);
    theme::rect(parent, left, y, 1, height, theme::pink());
    theme::rect(parent, right, y, 1, height, theme::pink());
    const lv_coord_t label_x = left + 2 > x + width - 24 ? x + width - 24 : left + 2;
    draw_axis_chip(parent, label_x, y + 1, "YOU", theme::pink());
}

void draw_spectrum_axes(lv_obj_t *parent, lv_coord_t x, lv_coord_t y, lv_coord_t width,
                        lv_coord_t height, std::uint32_t start_hz,
                        std::uint32_t end_hz) noexcept
{
    const auto chip = [parent](lv_coord_t lx, lv_coord_t ly, const char *text,
                               lv_color_t ink) {
        draw_axis_chip(parent, lx, ly, text, ink);
    };
    chip(x + 2, y + 1, "-11", theme::text());
    chip(x + 2, y + height - 11, "-139", theme::text());
    char lo[12]{};
    char hi[16]{};
    std::snprintf(lo, sizeof(lo), "%.3f", static_cast<double>(start_hz) / 1000000.0);
    std::snprintf(hi, sizeof(hi), "%.3f", static_cast<double>(end_hz) / 1000000.0);
    chip(x + 36, y + height - 11, lo, theme::text());
    const lv_coord_t hi_w = static_cast<lv_coord_t>(std::strlen(hi) * 6 + 4);
    chip(x + width - hi_w - 2, y + height - 11, hi, theme::text());
}

SpectrumSweepRequest spectrum_request_for_profile(const RadioProfile &profile,
                                                   SpectrumScanMode mode) noexcept
{
    SpectrumSweepRequest request{};
    if(mode == SpectrumScanMode::FastNarrow) {
        request.samples_per_frequency = 64U;
        std::uint32_t step_hz = profile.bandwidth_hz / 4U;
        if(step_hz < 25000U) step_hz = 25000U;
        const std::uint32_t radius_hz = step_hz * 5U;
        request.start_frequency_hz = profile.center_frequency_hz > radius_hz
            ? profile.center_frequency_hz - radius_hz : profile.center_frequency_hz;
        request.end_frequency_hz = profile.center_frequency_hz + radius_hz;
        if(request.end_frequency_hz > 960000000U) request.end_frequency_hz = 960000000U;
        request.step_hz = step_hz;
        return request;
    }
    request.samples_per_frequency = 512;
    if(profile.center_frequency_hz >= 902000000U && profile.center_frequency_hz <= 928000000U) {
        request.start_frequency_hz = 902000000U;
        request.end_frequency_hz = 928000000U;
        request.step_hz = 200000U;
    } else if(profile.center_frequency_hz >= 863000000U && profile.center_frequency_hz <= 870000000U) {
        request.start_frequency_hz = 863000000U;
        request.end_frequency_hz = 870000000U;
        request.step_hz = 100000U;
    } else {
        constexpr std::uint32_t radius_hz = 3000000U;
        request.start_frequency_hz = profile.center_frequency_hz > radius_hz
            ? profile.center_frequency_hz - radius_hz : profile.center_frequency_hz;
        request.end_frequency_hz = profile.center_frequency_hz < 957000000U
            ? profile.center_frequency_hz + radius_hz : 960000000U;
        request.step_hz = 100000U;
    }
    return request;
}

std::uint16_t spectrum_request_point_count(const SpectrumSweepRequest &request) noexcept
{
    if(request.step_hz == 0U || request.end_frequency_hz < request.start_frequency_hz) return 0U;
    const std::uint32_t points =
        ((request.end_frequency_hz - request.start_frequency_hz) / request.step_hz) + 1U;
    return static_cast<std::uint16_t>(points > 160U ? 160U : points);
}

#if !defined(LILYSHARK_DEVICE)
SpectrumSweepRequest simulator_spectrum_request() noexcept
{
    const std::size_t count = builtinProfileCount();
    if(count == 0U) return SpectrumSweepRequest{};
    const RadioProfile &profile = builtinProfiles()[simulator_active_profile_index % count];
    return spectrum_request_for_profile(profile, spectrum_scan_mode);
}

std::uint16_t simulator_spectrum_total_points() noexcept
{
    return spectrum_request_point_count(simulator_spectrum_request());
}

std::uint32_t simulator_spectrum_duration_ms() noexcept
{
    return static_cast<std::uint32_t>(simulator_spectrum_total_points()) * 50U;
}

std::uint32_t simulator_spectrum_metric_frequency_hz(
    const SpectrumSweepRequest &request, std::uint32_t telemetry_frequency_khz) noexcept
{
    // LiveTelemetry supplies a deterministic activity pattern over its canonical
    // 902-928 MHz canvas. Reproject that relative position into the request the
    // selected radio profile actually scans so EU and custom profiles never show
    // fabricated US-band frequencies.
    constexpr std::uint32_t source_start_khz = 902000U;
    constexpr std::uint32_t source_span_khz = 26000U;
    const std::uint32_t bounded_khz = telemetry_frequency_khz < source_start_khz
        ? source_start_khz
        : (telemetry_frequency_khz > source_start_khz + source_span_khz
               ? source_start_khz + source_span_khz : telemetry_frequency_khz);
    const std::uint64_t request_span = request.end_frequency_hz >= request.start_frequency_hz
        ? static_cast<std::uint64_t>(request.end_frequency_hz - request.start_frequency_hz) : 0U;
    return request.start_frequency_hz + static_cast<std::uint32_t>(
        (request_span * (bounded_khz - source_start_khz)) / source_span_khz);
}
#endif

#if defined(LILYSHARK_DEVICE)
const char *spectrum_failure_label(SpectrumSweepFailure failure) noexcept
{
    switch(failure) {
        case SpectrumSweepFailure::InvalidRequest: return "INVALID REQUEST";
        case SpectrumSweepFailure::RadioUnavailable: return "RADIO UNAVAILABLE";
        case SpectrumSweepFailure::StandbyFailed: return "STANDBY";
        case SpectrumSweepFailure::FskInitializationFailed: return "FSK INIT";
        case SpectrumSweepFailure::PatchUploadFailed: return "PATCH UPLOAD";
        case SpectrumSweepFailure::ScanConfigurationFailed: return "SCAN CONFIG";
        case SpectrumSweepFailure::FrequencySetFailed: return "FREQUENCY";
        case SpectrumSweepFailure::ScanStartFailed: return "SCAN START";
        case SpectrumSweepFailure::ScanReadFailed: return "SCAN READ";
        case SpectrumSweepFailure::Timeout: return "TIMEOUT";
        case SpectrumSweepFailure::Cancelled: return "CANCELLED";
        case SpectrumSweepFailure::RestoreFailed: return "RX RESTORE";
        case SpectrumSweepFailure::None: default: return "UNKNOWN";
    }
}
#endif

} // namespace
