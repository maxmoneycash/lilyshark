#pragma once

// The spectrum sweep.

#include "../drawing.h"
#include "../spectrum_plot.h"
#include "../state.h"
#include "../view_options.h"

namespace {

void build_spectrum(lv_obj_t * parent)
{
#if defined(LILYSHARK_DEVICE)
    {
    add_status_bar(parent, "SPECTRUM");
    if(app_settings.simulate_mode) {
        put_centered_label(parent, "LIVE RF SPECTRUM PAUSED", 72,
                           theme::amber(), &font_pixel_6x8);
        put_centered_label(parent, "SIMULATE MODE GENERATES PACKET TRAFFIC ONLY.", 101,
                           theme::text(), &font_pixel_6x8);
        put_centered_label(parent, "TURN IT OFF FOR AN SX1262 SPECTRAL SWEEP.", 119,
                           theme::text_muted(), &font_pixel_6x8);
        theme::rule_line(parent, 0, 198, 320);
        put_centered_label(parent, "SIMULATED / NOT AN RF MEASUREMENT", 207,
                           theme::amber(), &font_pixel_6x8);
        return;
    }
    const SpectrumSweepStatus &status = radio_service.spectrumStatus();
    const SpectrumSweepResult &result = radio_service.spectrumResult();
    const SpectrumSweepRequest planned_request = spectrum_request_for_profile(
        radio_service.activeProfile(), spectrum_scan_mode);
    constexpr lv_coord_t x = 7;
    constexpr lv_coord_t y = 30;
    constexpr lv_coord_t width = 306;
    constexpr lv_coord_t height = 145;

    if(spectrum_buffer == nullptr) {
        put_label(parent, "SPECTRUM BUFFER UNAVAILABLE", 16, 86,
                  theme::fault(), &font_pixel_6x8);
        put_label(parent, "PACKET CAPTURE REMAINS AVAILABLE", 16, 108,
                  theme::text_muted(), &font_pixel_6x8);
        return;
    }

    if(status.state == SpectrumSweepState::Idle && result.point_count == 0) {
        // Named before anything else on the screen. A band nobody has listened
        // to and a band that was listened to and found quiet are different
        // facts, and the operator has to be able to tell which one this is.
        put_centered_label(parent, "NOT SWEPT YET", 44, theme::amber(), &font_pixel_6x8);
        char title[48]{};
        std::snprintf(title, sizeof(title), "%s SPECTRAL SWEEP", spectrum_scan_mode_label());
        put_centered_label(parent, title, 62, theme::pink(), &font_pixel_6x8);
        char plan[72]{};
        std::snprintf(plan, sizeof(plan), "%.1f - %.1f MHZ  /  %lu KHZ steps",
                      static_cast<double>(planned_request.start_frequency_hz) / 1000000.0,
                      static_cast<double>(planned_request.end_frequency_hz) / 1000000.0,
                      static_cast<unsigned long>(planned_request.step_hz / 1000U));
        put_label(parent, plan, 36, 88, theme::cyan(), &font_mono_10);
        put_label(parent, "PACKET RECEIVE PAUSES WHILE THE SX1262 SCANS", 16, 113,
                  theme::amber(), &font_pixel_6x8);
        put_label(parent, "THE RADIO PROFILE IS RESTORED BEFORE RX RESUMES", 16, 130,
                  theme::text_muted(), &font_pixel_6x8);
        draw_spectrum_action_strip(parent, survey_running ? "SURVEY ACTIVE" : "",
                                   survey_running ? theme::amber() : theme::pink(),
                                   "START", !survey_running, false, !survey_running);
        return;
    }

    if(!status.active() && result.point_count == 0) {
        // A sweep that ended before its first frequency landed has no chart to
        // draw. Drawing the empty one anyway put a full band of heatmap ground
        // on screen, which is what a scanned and silent band looks like.
        put_centered_label(parent, "NO SPECTRUM WAS MEASURED", 52,
                           theme::fault(), &font_pixel_6x8);
        char reason[72]{};
        if(status.state == SpectrumSweepState::Cancelled) {
            std::snprintf(reason, sizeof(reason), "CANCELLED BEFORE THE FIRST FREQUENCY  RX %s",
                          status.restoration_succeeded ? "OK" : "FAILED");
        } else {
            std::snprintf(reason, sizeof(reason), "FAIL %s  RADIO %d  RX %s",
                          spectrum_failure_label(status.failure),
                          status.failure == SpectrumSweepFailure::RestoreFailed
                              ? status.restore_error : status.radio_error,
                          status.restoration_succeeded ? "OK" : "FAILED");
        }
        put_centered_label(parent, reason, 78, theme::amber(), &font_pixel_6x8);
        put_centered_label(parent, "THIS SAYS NOTHING ABOUT WHETHER THE BAND IS BUSY", 106,
                           theme::text_muted(), &font_pixel_6x8);
        put_centered_label(parent, "START THE SWEEP AGAIN TO MEASURE IT", 124,
                           theme::text_muted(), &font_pixel_6x8);
        draw_spectrum_action_strip(parent, survey_running ? "SURVEY ACTIVE" : "NOTHING MEASURED",
                                   survey_running ? theme::amber() : theme::fault(),
                                   "START", !survey_running, false, !survey_running);
        return;
    }

    lv_obj_t *canvas = lv_canvas_create(parent);
    theme::reset(canvas);
    lv_canvas_set_buffer(canvas, spectrum_buffer, width, height, LV_COLOR_FORMAT_RGB565);
    // The heatmap's own ground is painted per measured column below. Starting
    // from the screen background keeps unscanned frequencies visibly outside
    // the measurement rather than inside it at zero.
    lv_canvas_fill_bg(canvas, theme::background(), LV_OPA_COVER);
    lv_obj_set_pos(canvas, x, y);

    std::uint16_t maximum_count = 1;
    for(std::size_t point = 0; point < result.point_count; ++point) {
        for(std::size_t bin = 0; bin < kSpectrumPowerBinCount; ++bin) {
            if(result.points[point].counts[bin] > maximum_count) {
                maximum_count = result.points[point].counts[bin];
            }
        }
    }
    const std::uint16_t planned_point_count = status.points_total != 0U
        ? status.points_total : spectrum_request_point_count(planned_request);
    if(result.point_count > 0 && planned_point_count > 0U) {
        for(lv_coord_t px = 0; px < width; ++px) {
            const std::size_t point = static_cast<std::size_t>(px) * planned_point_count /
                                static_cast<std::size_t>(width);
            // A cancelled/in-progress scan is a partial result. Every unvisited
            // frequency column is hatched rather than filled, instead of
            // stretching the points collected so far across the full range.
            if(point >= result.point_count) {
                hatch_unswept_spectrum(canvas, px, static_cast<lv_coord_t>(px + 1), height);
                continue;
            }
            for(lv_coord_t py = 0; py < height; ++py) {
                std::size_t bin = static_cast<std::size_t>(py) * kSpectrumPowerBinCount /
                                  static_cast<std::size_t>(height);
                if(bin >= kSpectrumPowerBinCount) bin = kSpectrumPowerBinCount - 1;
                const std::uint16_t count = result.points[point].counts[bin];
                // Preserve the scan's full histogram instead of making rare
                // power buckets disappear behind the dominant noise-floor
                // bucket. Every observed bucket gets a cold pixel; repeated
                // samples then increase intensity linearly.
                const std::uint32_t scaled = count == 0 ? 0U :
                    20U + (static_cast<std::uint32_t>(count) * 235U) / maximum_count;
                lv_color_t color = theme::heat_deep();
                if(scaled > 210U) color = theme::heat_peak();
                else if(scaled > 160U) color = theme::heat_hot();
                else if(scaled > 110U) color = theme::heat_bright();
                else if(scaled > 62U) color = theme::heat_mid();
                else if(scaled > 12U) color = theme::heat_cold();
                lv_canvas_set_px(canvas, px, py, color, LV_OPA_COVER);
            }
        }
    }
    const SpectrumTraceStats traces = draw_spectrum_traces(canvas, result, planned_point_count,
                                                           width, height, spectrum_peak_hold);
    lv_obj_invalidate(canvas);
    add_grid(parent, x, y, width, height, 47, 29);
    theme::rule_line(parent, x, y, width);
    theme::rule_line(parent, x, y + height, width);
    draw_spectrum_axes(parent, x, y, width, height, planned_request.start_frequency_hz,
                       planned_request.end_frequency_hz);
    {
        const RadioProfile &tuned = radio_service.activeProfile();
        draw_spectrum_channel_marker(parent, x, y, width, height,
                                     planned_request.start_frequency_hz,
                                     planned_request.end_frequency_hz,
                                     tuned.center_frequency_hz, tuned.bandwidth_hz);
    }

    char line[72]{};
    if(status.active()) {
        const std::uint32_t percent = status.points_total == 0 ? 0 :
            (static_cast<std::uint32_t>(status.points_completed) * 100U) / status.points_total;
        std::snprintf(line, sizeof(line), "SCANNING %u/%u  %lu%%  %.3f MHZ",
                      status.points_completed, status.points_total,
                      static_cast<unsigned long>(percent),
                      static_cast<double>(status.current_frequency_hz) / 1000000.0);
        put_label(parent, line, 16, 189, theme::amber(), &font_pixel_6x8);
        // Loudest so far, while the rest of the band is still hatched as
        // unheard. The half that has been measured is a real measurement, but
        // a sweep that has not reached its first frequency has nothing to say
        // yet and the progress line above already says so.
        if(traces.measured) draw_spectrum_loudest_line(parent, traces, 177, true);
        draw_spectrum_action_strip(parent, "RX PAUSED", theme::text_muted(), "STOP",
                                   true, true, false);
    } else if(status.state == SpectrumSweepState::Failed) {
        const std::int16_t error = status.failure == SpectrumSweepFailure::RestoreFailed
            ? status.restore_error : status.radio_error;
        const bool receive_recovered = status.failure == SpectrumSweepFailure::RestoreFailed &&
                                       radio_service.status().receiving;
        std::snprintf(line, sizeof(line), "FAIL %s  RADIO %d  RX %s",
                      spectrum_failure_label(status.failure), error,
                      status.restoration_succeeded ? "OK" :
                      (receive_recovered ? "RECOVERED" : "FAILED"));
        put_label(parent, line, 16, 177, theme::fault(), &font_pixel_6x8);
        // The frequencies that did land are still measured ground. The failure
        // above says how much of the plan they cover.
        draw_spectrum_loudest_line(parent, traces, 189, true);
        draw_spectrum_action_strip(parent, survey_running ? "SURVEY ACTIVE" : "FAILED",
                                   survey_running ? theme::amber() : theme::fault(),
                                   "START", !survey_running, false, !survey_running);
    } else if(status.state == SpectrumSweepState::Cancelled) {
        std::snprintf(line, sizeof(line), "CANCELLED  %u OF %u BINS MEASURED  RX OK",
                      status.points_completed, status.points_total);
        put_label(parent, line, 16, 177, theme::amber(), &font_pixel_6x8);
        draw_spectrum_loudest_line(parent, traces, 189, true);
        draw_spectrum_action_strip(parent, survey_running ? "SURVEY ACTIVE" : "CANCELLED",
                                   survey_running ? theme::amber() : theme::text_muted(),
                                   "START", !survey_running, false, !survey_running);
    } else {
        // What the sweep measured, as a sentence first. The old footer was
        // four labelled numbers, which is the same data but leaves the reader
        // to work out that the number under AT is where the number under PEAK
        // came from -- and never distinguished a quiet band from a failed one.
        draw_spectrum_loudest_line(parent, traces, 177, false);
        draw_spectrum_floor_line(parent, traces, 189);
        draw_spectrum_action_strip(parent, survey_running ? "SURVEY ACTIVE" : "COMPLETE",
                                   survey_running ? theme::amber() : theme::pink(),
                                   "START", !survey_running, false, !survey_running);
    }
    return;
    }
#else
    add_simulator_live_status_bar(parent, "SPECTRUM");
    constexpr lv_coord_t x = 7;
    constexpr lv_coord_t y = 30;
    constexpr lv_coord_t width = 306;
    constexpr lv_coord_t height = 145;
    lv_obj_t * canvas = lv_canvas_create(parent);
    theme::reset(canvas);
    lv_canvas_set_buffer(canvas, spectrum_buffer, width, height, LV_COLOR_FORMAT_RGB565);
    // Same rule as the deck: the heatmap ground belongs only under frequencies
    // the sweep has actually reached.
    lv_canvas_fill_bg(canvas, theme::background(), LV_OPA_COVER);
    lv_obj_set_pos(canvas, x, y);

    const simulator::SpectrumSnapshot &spectrum = simulator_live_telemetry.spectrum();
    const SpectrumSweepRequest request = simulator_spectrum_request();
    const std::uint16_t total_points = simulator_spectrum_total_points();
    const std::uint32_t elapsed = simulator_live_telemetry.elapsedMilliseconds() -
                                  simulator_spectrum_started_ms;
    const std::uint16_t completed = simulator_spectrum_scanning
        ? static_cast<std::uint16_t>((elapsed / 50U) > total_points
                                        ? total_points : elapsed / 50U)
        : simulator_spectrum_partial_points;
    const lv_coord_t revealed_width = static_cast<lv_coord_t>(
        total_points == 0U ? 0U :
        (static_cast<std::uint32_t>(completed) * width) / total_points);
    using SimulatedSpectrumHistogram =
        std::array<std::array<std::uint16_t, kSpectrumPowerBinCount>,
                   simulator::kSpectrumColumnCount>;
    static SimulatedSpectrumHistogram histogram{};
    for(auto &column : histogram) column.fill(0U);
    std::uint16_t maximum_count = 1U;
    for(std::size_t column = 0U; column < simulator::kSpectrumColumnCount; ++column) {
        for(std::size_t age = 0U; age < simulator::kSpectrumHistoryRowCount; ++age) {
            const std::uint8_t intensity = spectrum.intensity(age, column);
            // Convert the recent time series into the same frequency-by-power
            // histogram the SX1262 returns on-device. A quiet sample clusters
            // near the simulated floor; stronger carriers move upward toward
            // the -11 dBm end of the 33 RadioLib power bins.
            const std::int32_t power_dbm = static_cast<std::int32_t>(
                spectrum.noise_floor_dbm - 6 +
                (static_cast<std::uint32_t>(intensity) * 88U) / 255U);
            std::int32_t power_bin = (-11 - power_dbm) / 4;
            if(power_bin < 0) power_bin = 0;
            if(power_bin >= static_cast<std::int32_t>(kSpectrumPowerBinCount)) {
                power_bin = static_cast<std::int32_t>(kSpectrumPowerBinCount - 1U);
            }
            std::uint16_t &count = histogram[column][static_cast<std::size_t>(power_bin)];
            if(count != UINT16_MAX) ++count;
            if(count > maximum_count) maximum_count = count;
        }
    }
    for(lv_coord_t px = 0; px < revealed_width; ++px) {
        const std::size_t column = static_cast<std::size_t>(px) *
                                   simulator::kSpectrumColumnCount /
                                   static_cast<std::size_t>(width);
        for(lv_coord_t py = 0; py < height; ++py) {
            std::size_t bin = static_cast<std::size_t>(py) * kSpectrumPowerBinCount /
                              static_cast<std::size_t>(height);
            if(bin >= kSpectrumPowerBinCount) bin = kSpectrumPowerBinCount - 1U;
            const std::uint16_t count = histogram[column][bin];
            const std::uint32_t scaled = count == 0U ? 0U :
                20U + (static_cast<std::uint32_t>(count) * 235U) / maximum_count;
            lv_color_t color = theme::heat_deep();
            if(scaled > 210U) color = theme::heat_peak();
            else if(scaled > 160U) color = theme::heat_hot();
            else if(scaled > 110U) color = theme::heat_bright();
            else if(scaled > 62U) color = theme::heat_mid();
            else if(scaled > 12U) color = theme::heat_cold();
            lv_canvas_set_px(canvas, px, py, color, LV_OPA_COVER);
        }
    }
    hatch_unswept_spectrum(canvas, revealed_width, width, height);
    // The same traces the device draws, from the same histogram shape, so the
    // preview shows what the hardware shows rather than an approximation of it.
    static SpectrumSweepResult preview{};
    preview.point_count = 0U;
    preview.request = request;
    const std::uint16_t revealed_columns = static_cast<std::uint16_t>(
        total_points == 0U ? 0U :
        (static_cast<std::uint32_t>(completed) * simulator::kSpectrumColumnCount) / total_points);
    for(std::size_t column = 0U;
        column < revealed_columns && column < simulator::kSpectrumColumnCount &&
        column < kMaxSpectrumSweepPoints;
        ++column) {
        // Columns span the whole request, not one step each: multiplying a
        // column index by step_hz walked the peak frequency clean off the
        // axis the chart was drawing.
        preview.points[column].frequency_hz = request.start_frequency_hz +
            static_cast<std::uint32_t>(
                (static_cast<std::uint64_t>(column) *
                 (request.end_frequency_hz - request.start_frequency_hz)) /
                (simulator::kSpectrumColumnCount > 1U
                     ? simulator::kSpectrumColumnCount - 1U : 1U));
        for(std::size_t bin = 0U; bin < kSpectrumPowerBinCount; ++bin) {
            preview.points[column].counts[bin] = histogram[column][bin];
        }
        preview.point_count = static_cast<std::uint16_t>(column + 1U);
    }
    // The full column plan, not the revealed prefix. Passing the prefix mapped
    // the frequencies scanned so far across the whole chart, so a sweep a
    // tenth of the way through drew traces over nine tenths of a band it had
    // not reached -- and reset the peak hold on every frame, because the hold
    // keys on the plan it is holding.
    const SpectrumTraceStats traces = draw_spectrum_traces(
        canvas, preview, static_cast<std::uint16_t>(simulator::kSpectrumColumnCount),
        width, height, spectrum_peak_hold);
    lv_obj_invalidate(canvas);

    add_grid(parent, x, y, width, height, 24, 16);
    theme::rule_line(parent, x, y, width);
    theme::rule_line(parent, x, y + height, width);
    draw_spectrum_axes(parent, x, y, width, height, request.start_frequency_hz,
                       request.end_frequency_hz);
    {
        const std::size_t profiles = builtinProfileCount();
        if(profiles != 0U) {
            const RadioProfile &tuned =
                builtinProfiles()[simulator_active_profile_index % profiles];
            draw_spectrum_channel_marker(parent, x, y, width, height,
                                         request.start_frequency_hz, request.end_frequency_hz,
                                         tuned.center_frequency_hz, tuned.bandwidth_hz);
        }
    }

    if(simulator_spectrum_scanning) {
        const lv_coord_t cursor = x + static_cast<lv_coord_t>(
            total_points == 0U ? 0U :
            (static_cast<std::uint32_t>(completed) * width) / total_points);
        theme::rule_line(parent, cursor, y, 1, height, theme::cyan());
        for(lv_coord_t tick = y + 7; tick < y + height; tick += 10) {
            theme::rule_line(parent, cursor - 5, tick, 11, 1, theme::cyan());
        }
    }

    if(simulator_spectrum_scanning) {
        theme::rect(parent, 0, 176, 320, 28, theme::background());
        char scan_line[64]{};
        const std::uint32_t percent = total_points == 0U ? 0U :
            (static_cast<std::uint32_t>(completed) * 100U) / total_points;
        const std::uint16_t current_point = total_points == 0U ? 0U
            : (completed < total_points ? completed : total_points - 1U);
        const std::uint32_t frequency_hz = request.start_frequency_hz +
            static_cast<std::uint32_t>(current_point) * request.step_hz;
        std::snprintf(scan_line, sizeof(scan_line), "SCANNING %u/%u  %lu%%  %.3f MHZ",
                      static_cast<unsigned>(completed), static_cast<unsigned>(total_points),
                      static_cast<unsigned long>(percent),
                      static_cast<double>(frequency_hz) / 1000000.0);
        put_label(parent, scan_line, 16, 189, theme::amber(), &font_pixel_6x8);
        if(traces.measured) draw_spectrum_loudest_line(parent, traces, 177, true);
        draw_spectrum_action_strip(parent, "RX PAUSED", theme::text_muted(), "STOP",
                                   true, true, false);
        return;
    }

    if(simulator_spectrum_cancelled) {
        char cancelled[56]{};
        std::snprintf(cancelled, sizeof(cancelled), "CANCELLED  %u OF %u BINS MEASURED",
                      static_cast<unsigned>(completed), static_cast<unsigned>(total_points));
        put_label(parent, cancelled, 16, 177, theme::amber(), &font_pixel_6x8);
        draw_spectrum_loudest_line(parent, traces, 189, true);
        draw_spectrum_action_strip(parent,
                                   simulator_survey_running ? "SURVEY ACTIVE" : "RX RESUMED",
                                   simulator_survey_running ? theme::amber() : theme::text_muted(),
                                   "START", !simulator_survey_running, false,
                                   !simulator_survey_running);
        return;
    }
    if(completed == 0U) {
        // The rule belongs only to this state: the two-line readout the other
        // states draw starts at 177 and a line at 182 runs through its letters.
        theme::rule_line(parent, 7, 182, 306);
        // Not "NO SWEEP CAPTURED", which reads as a sweep that found nothing.
        // Nothing has been measured here at all, and the hatched chart above
        // says the same thing in pixels.
        put_centered_label(parent, "NOT SWEPT YET - NOTHING HAS BEEN MEASURED", 184,
                           theme::amber(), &font_pixel_6x8);
        char mode_line[56]{};
        std::snprintf(mode_line, sizeof(mode_line), "%s  /  %u BINS",
                      spectrum_scan_mode_label(), static_cast<unsigned>(total_points));
        put_centered_label(parent, mode_line, 196, theme::pink(), &font_pixel_6x8);
        draw_spectrum_action_strip(parent,
                                   simulator_survey_running ? "SURVEY ACTIVE" : "",
                                   simulator_survey_running ? theme::amber() : theme::pink(),
                                   "START", !simulator_survey_running, false,
                                   !simulator_survey_running);
        return;
    }
    // The same sentence and the same supporting numbers the deck prints, from
    // the same traces, so the preview and the hardware cannot drift into
    // describing the band differently.
    draw_spectrum_loudest_line(parent, traces, 177, false);
    draw_spectrum_floor_line(parent, traces, 189);
    draw_spectrum_action_strip(parent,
                               simulator_survey_running ? "SURVEY ACTIVE" : "COMPLETE",
                               simulator_survey_running ? theme::amber() : theme::pink(),
                               "START", !simulator_survey_running, false,
                               !simulator_survey_running);
#endif
}

} // namespace
