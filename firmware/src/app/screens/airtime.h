#pragma once

// How much of the channel's time is being used.

#include "../drawing.h"
#include "../state.h"
#include "../view_options.h"

namespace {

void build_utilization(lv_obj_t * parent)
{
#if defined(LILYSHARK_DEVICE)
    {
    add_status_bar(parent, "AIRTIME");
    const auto &store = capture_runtime.frames();
    if(store.empty()) {
        draw_outline_rect(parent, 8, 70, 304, 88, theme::pink());
        put_label(parent, "NO AIRTIME SAMPLES", 16, 86, theme::pink(), &font_pixel_6x8);
        put_label(parent, "WAITING FOR RECEIVED LORA FRAMES.", 16, 108,
                  theme::text_muted(), &font_pixel_6x8);
        return;
    }

    const std::uint64_t now_us = static_cast<std::uint64_t>(esp_timer_get_time());
    const std::uint64_t window_start_us = now_us > 60000000ULL ? now_us - 60000000ULL : 0;
    std::uint64_t airtime_us = 0;
    std::uint32_t frame_count = 0;
    std::uint32_t airtime_sample_count = 0;
    std::uint32_t crc_errors = 0;
    std::uint64_t first_timestamp = now_us;
    for(std::size_t index = 0; index < store.size(); ++index) {
        const FrameRecord *record = store.at(index);
        if(record == nullptr || record->raw.rf.timestamp_us < window_start_us) continue;
        if(record->raw.rf.timestamp_us < first_timestamp) first_timestamp = record->raw.rf.timestamp_us;
        if(record->raw.rf.hasField(RfFieldAirtime)) {
            airtime_us += record->raw.rf.airtime_us;
            ++airtime_sample_count;
        }
        if(record->raw.rf.crc == CrcStatus::Invalid) ++crc_errors;
        ++frame_count;
    }
    std::uint64_t observed_us = now_us > first_timestamp ? now_us - first_timestamp : 1000000ULL;
    if(observed_us < 1000000ULL) observed_us = 1000000ULL;
    std::uint32_t utilization = static_cast<std::uint32_t>((airtime_us * 100ULL) / observed_us);
    if(utilization > 100U) utilization = 100U;
    const std::uint32_t packets_per_minute = static_cast<std::uint32_t>(
        (static_cast<std::uint64_t>(frame_count) * 60000000ULL) / observed_us);
    const std::uint32_t crc_percent = frame_count == 0 ? 0 : (crc_errors * 100U) / frame_count;
    const bool airtime_complete = airtime_sample_count == frame_count;
    const bool airtime_available = frame_count == 0 || airtime_sample_count != 0;

    char line[48]{};
    if(airtime_available) {
        std::snprintf(line, sizeof(line), "%lu%%", static_cast<unsigned long>(utilization));
    } else {
        std::snprintf(line, sizeof(line), "--");
    }
    put_label(parent, line, 8, 28, theme::text(), &font_pixel_18x24);
    put_label(parent, airtime_complete ? "AIRTIME  60S" : "PARTIAL", 72, 36,
              airtime_complete ? theme::text_muted() : theme::amber(), &font_pixel_6x8);
    const lv_color_t util_color = !airtime_complete ? theme::amber() :
        (utilization > 60 ? theme::fault() :
         (utilization > 25 ? theme::amber() : theme::lime()));
    draw_linear_gauge(parent, 8, 54, 304, 22,
                      airtime_available ? static_cast<int>(utilization) : 0, 0, 100,
                      util_color);

    put_label(parent, "PKT/M", 8, 90, theme::pink(), &font_pixel_6x8);
    std::snprintf(line, sizeof(line), "%lu", static_cast<unsigned long>(packets_per_minute));
    put_label(parent, line, 48, 88, theme::text(), &font_mono_10);
    put_label(parent, "CRC", 120, 90, theme::pink(), &font_pixel_6x8);
    std::snprintf(line, sizeof(line), "%lu%%", static_cast<unsigned long>(crc_percent));
    put_label(parent, line, 150, 88, crc_percent == 0 ? theme::cyan() : theme::fault(),
              &font_mono_10);
    put_label(parent, "FRAMES", 210, 90, theme::pink(), &font_pixel_6x8);
    std::snprintf(line, sizeof(line), "%lu", static_cast<unsigned long>(frame_count));
    put_label(parent, line, 256, 88, theme::text(), &font_mono_10);

    put_label(parent, "RECENT AIRTIME", 8, 106, theme::pink(), &font_pixel_6x8);
    int air_vals[64]{};
    std::size_t air_count = 0;
    std::uint32_t maximum_airtime = 1;
    const std::size_t visible = store.size() < 64 ? store.size() : 64;
    for(std::size_t index = 0; index < visible; ++index) {
        const FrameRecord *record = store.newest(visible - 1 - index);
        if(record == nullptr || !record->raw.rf.hasField(RfFieldAirtime)) continue;
        air_vals[air_count++] = static_cast<int>(record->raw.rf.airtime_us);
        if(record->raw.rf.airtime_us > maximum_airtime) {
            maximum_airtime = record->raw.rf.airtime_us;
        }
    }
    draw_field_plot(parent, 0, 8, 116, 304, 50, air_vals, air_count, 0,
                    static_cast<int>(maximum_airtime), theme::lime(), theme::text(),
                    false);
    put_label(parent, maximum_airtime >= 1000U ? "MS" : "US", 300, 106,
              theme::text_muted(), &font_pixel_6x8);
    draw_airtime_axis_chips(parent, maximum_airtime);
    theme::rect(parent, 0, 204, 320, 20, lv_color_hex(0x050808));
    put_label(parent, "OLDEST", 8, 210, theme::text_muted(), &font_pixel_6x8);
    put_label(parent, "NEWEST", 268, 210, theme::text_muted(), &font_pixel_6x8);
    return;
    }
#else
    add_simulator_live_status_bar(parent, "AIRTIME");
    const simulator::AirtimeSnapshot &airtime = simulator_live_telemetry.airtime();
    const simulator::ProtocolMixSnapshot &mix = simulator_live_telemetry.protocolMix();
    std::uint32_t crc_failures = 0U;
    for(const std::uint16_t count : mix.crc_failures_last_minute) {
        crc_failures += count;
    }
    const std::uint32_t crc_percent = mix.total_last_minute == 0U ? 0U :
        (crc_failures * 100U) / mix.total_last_minute;
    char metric[24]{};
    std::snprintf(metric, sizeof(metric), "%u%%",
                  static_cast<unsigned>(airtime.utilization_percent));
    put_label(parent, metric, 8, 28, theme::text(), &font_pixel_18x24);
    put_label(parent, "AIRTIME  60S", 72, 36, theme::text_muted(), &font_pixel_6x8);
    const lv_color_t util_color =
        airtime.utilization_percent > 60U ? theme::fault() :
        (airtime.utilization_percent > 35U ? theme::amber() : theme::lime());
    draw_linear_gauge(parent, 8, 54, 304, 22,
                      static_cast<int>(airtime.utilization_percent), 0, 100, util_color);

    put_label(parent, "PKT/M", 8, 90, theme::pink(), &font_pixel_6x8);
    std::snprintf(metric, sizeof(metric), "%u",
                  static_cast<unsigned>(simulator_live_telemetry.traffic().packets_per_minute));
    put_label(parent, metric, 48, 88, theme::text(), &font_mono_10);
    put_label(parent, "CRC", 120, 90, theme::pink(), &font_pixel_6x8);
    std::snprintf(metric, sizeof(metric), "%u%%", static_cast<unsigned>(crc_percent));
    put_label(parent, metric, 150, 88,
              crc_percent == 0U ? theme::cyan() : theme::fault(), &font_mono_10);
    put_label(parent, "FRAMES", 210, 90, theme::pink(), &font_pixel_6x8);
    std::snprintf(metric, sizeof(metric), "%u",
                  static_cast<unsigned>(mix.total_last_minute));
    put_label(parent, metric, 256, 88, theme::text(), &font_mono_10);

    put_label(parent, "RECENT AIRTIME", 8, 106, theme::pink(), &font_pixel_6x8);
    int air_vals[simulator::kAirtimeBarCount]{};
    std::uint32_t maximum_airtime = 1U;
    for(std::size_t index = 0U; index < simulator::kAirtimeBarCount; ++index) {
        air_vals[index] = static_cast<int>(airtime.bars_airtime_us[index]);
        if (airtime.bars_airtime_us[index] > maximum_airtime) {
            maximum_airtime = airtime.bars_airtime_us[index];
        }
    }
    draw_field_plot(parent, 0, 8, 116, 304, 50, air_vals, simulator::kAirtimeBarCount, 0,
                    static_cast<int>(maximum_airtime), theme::lime(), theme::text(),
                    false);
    put_label(parent, maximum_airtime >= 1000U ? "MS" : "US", 300, 106,
              theme::text_muted(), &font_pixel_6x8);
    draw_airtime_axis_chips(parent, maximum_airtime);
    theme::rect(parent, 0, 204, 320, 20, lv_color_hex(0x050808));
    put_label(parent, "OLDEST", 8, 210, theme::text_muted(), &font_pixel_6x8);
    put_label(parent, "NEWEST", 268, 210, theme::text_muted(), &font_pixel_6x8);
#endif
}

} // namespace
