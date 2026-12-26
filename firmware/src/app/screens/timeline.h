#pragma once

// Traffic over time.

#include "../drawing.h"
#include "../layout.h"
#include "../state.h"
#include "../view_options.h"

namespace {

struct TimelineBucketView {
    std::uint16_t frames = 0U;
    std::uint16_t crc_bad = 0U;
    std::int32_t snr_sum_x10 = 0;
    std::uint16_t snr_samples = 0U;
    bool event_marker = false;
};

void current_timeline(std::array<TimelineBucketView, 60> &buckets) noexcept
{
#if defined(LILYSHARK_DEVICE)
    for(std::size_t index = 0U; index < buckets.size(); ++index) {
        const std::size_t older_age = buckets.size() - 1U - index;
        for(std::size_t pair = 0U; pair < 1U; ++pair) {
            const DiagnosticBucket *source = rolling_diagnostics.newest(older_age - pair);
            if(source == nullptr) continue;
            std::uint64_t frames = source->counters.total_frames;
            std::uint64_t crc_bad = source->counters.crc_invalid_frames;
            std::int64_t snr_sum = source->counters.snr_sum_db_x10;
            std::uint64_t snr_samples = source->counters.snr_sample_count;
            if(timeline_filter_selection != 0U) {
                DiagnosticProtocolMetrics metrics{};
                if(timeline_filter_selection == 1U) {
                    metrics = source->protocolMetrics(ProtocolId::Meshtastic);
                } else if(timeline_filter_selection == 2U) {
                    metrics = source->protocolMetrics(ProtocolId::MeshCore);
                } else if(timeline_filter_selection == 3U) {
                    metrics = source->protocolMetrics(ProtocolId::Reticulum);
                } else {
                    const DiagnosticProtocolMetrics unknown =
                        source->protocolMetrics(ProtocolId::Unknown);
                    const DiagnosticProtocolMetrics custom =
                        source->protocolMetrics(ProtocolId::Custom);
                    metrics.frames = unknown.frames + custom.frames;
                    metrics.crc_invalid_frames = unknown.crc_invalid_frames +
                                                 custom.crc_invalid_frames;
                    metrics.snr_sum_db_x10 = unknown.snr_sum_db_x10 + custom.snr_sum_db_x10;
                    metrics.snr_sample_count = unknown.snr_sample_count +
                                               custom.snr_sample_count;
                }
                frames = metrics.frames;
                crc_bad = metrics.crc_invalid_frames;
                snr_sum = metrics.snr_sum_db_x10;
                snr_samples = metrics.snr_sample_count;
            }
            buckets[index].frames = static_cast<std::uint16_t>(
                buckets[index].frames + frames);
            buckets[index].crc_bad = static_cast<std::uint16_t>(
                buckets[index].crc_bad + crc_bad);
            buckets[index].snr_sum_x10 += static_cast<std::int32_t>(snr_sum);
            buckets[index].snr_samples = static_cast<std::uint16_t>(
                buckets[index].snr_samples + snr_samples);
            buckets[index].event_marker = buckets[index].event_marker ||
                                           source->counters.event_marker_count != 0U;
        }
    }
#else
    const simulator::RfTimelineSnapshot &timeline = simulator_live_telemetry.timeline();
    for(std::size_t index = 0U; index < buckets.size(); ++index) {
        const std::size_t older_age = buckets.size() - 1U - index;
        for(std::size_t pair = 0U; pair < 1U; ++pair) {
            const std::size_t age = older_age - pair;
            const simulator::RfTimelineBucket *sample = timeline.newest(age);
            if(sample == nullptr) continue;
            if(timeline_filter_selection == 0U) {
                buckets[index].frames = static_cast<std::uint16_t>(
                    buckets[index].frames + sample->packets_per_second);
                buckets[index].crc_bad = static_cast<std::uint16_t>(
                    buckets[index].crc_bad + sample->crc_failures);
                buckets[index].snr_sum_x10 += sample->snr_sum_db_x10;
                buckets[index].snr_samples = static_cast<std::uint16_t>(
                    buckets[index].snr_samples + sample->snr_sample_count);
            } else {
                const simulator::SimulatedProtocol protocol =
                    timeline_filter_selection == 1U ? simulator::SimulatedProtocol::Meshtastic :
                    (timeline_filter_selection == 2U ? simulator::SimulatedProtocol::MeshCore :
                     (timeline_filter_selection == 3U ? simulator::SimulatedProtocol::Reticulum :
                                                       simulator::SimulatedProtocol::Unknown));
                const simulator::RfTimelineProtocolBucket filtered =
                    simulator_live_telemetry.timelineProtocolBucket(protocol, age);
                buckets[index].frames = static_cast<std::uint16_t>(
                    buckets[index].frames + filtered.frames);
                buckets[index].crc_bad = static_cast<std::uint16_t>(
                    buckets[index].crc_bad + filtered.crc_failures);
                buckets[index].snr_sum_x10 += filtered.snr_sum_db_x10;
                buckets[index].snr_samples = static_cast<std::uint16_t>(
                    buckets[index].snr_samples + filtered.snr_sample_count);
            }
            buckets[index].event_marker = buckets[index].event_marker ||
                sample->markers != simulator::TimelineMarker::None;
        }
    }
#endif
}

void build_timeline(lv_obj_t *parent)
{
#if defined(LILYSHARK_DEVICE)
    add_status_bar(parent, "TIMELINE", "BAT 100%", "GPS LOCK", "60 SEC");
#else
    add_simulator_live_status_bar(parent, "TIMELINE");
#endif
    constexpr std::array<const char *, 5> filters = {{
        // The filter is where a reader learns what the short tag in the traffic
        // table means, so it spends its 58 px on the whole protocol name.
        "ALL", "MESH", "MESHCORE", "RETICULUM", "RAW",
    }};
    for (std::size_t index = 0; index < filters.size(); ++index) {
        const lv_coord_t x = kTlChipX0 + static_cast<lv_coord_t>(index) * kTlChipGap;
        const bool selected = index == (timeline_filter_selection % filters.size());
        if (selected) {
            theme::rect(parent, x, kTlChipY, kTlChipW, kTlChipH, theme::pink());
            const lv_coord_t text_w = static_cast<lv_coord_t>(std::strlen(filters[index]) * 6);
            put_label(parent, filters[index], x + (kTlChipW - text_w) / 2, kTlChipY + 3,
                      theme::on_accent(), &font_pixel_6x8);
        } else {
            draw_outline_rect(parent, x, kTlChipY, kTlChipW, kTlChipH, theme::pink());
            const lv_coord_t text_w = static_cast<lv_coord_t>(std::strlen(filters[index]) * 6);
            put_label(parent, filters[index], x + (kTlChipW - text_w) / 2, kTlChipY + 3,
                      theme::pink(), &font_pixel_6x8);
        }
    }

    std::array<TimelineBucketView, 60> buckets{};
    current_timeline(buckets);
    constexpr lv_coord_t chart_x = 8;
    constexpr lv_coord_t chart_width = 300;
    put_label(parent, "PKT", 10, 44, theme::cyan(), &font_pixel_6x8);
    put_label(parent, "SNR", 10, 90, theme::lime(), &font_pixel_6x8);
    put_label(parent, "CRC", 10, 136, theme::fault(), &font_pixel_6x8);

    std::uint16_t max_frames = 1U;
    std::uint32_t total_frames = 0U;
    std::uint32_t total_crc = 0U;
    std::int64_t total_snr = 0;
    std::uint32_t total_snr_samples = 0U;
    int snr_vals[60]{};
    for(std::size_t index = 0; index < buckets.size(); ++index) {
        if(buckets[index].frames > max_frames) max_frames = buckets[index].frames;
        total_frames += buckets[index].frames;
        total_crc += buckets[index].crc_bad;
        total_snr += buckets[index].snr_sum_x10;
        total_snr_samples += buckets[index].snr_samples;
        if (buckets[index].snr_samples > 0U) {
            snr_vals[index] = buckets[index].snr_sum_x10 /
                              static_cast<int>(buckets[index].snr_samples);
        }
    }
    theme::rect(parent, chart_x, 54, chart_width, 34, lv_color_hex(0x040C0B));
    for (std::size_t index = 0; index < buckets.size(); ++index) {
        const lv_coord_t bx = chart_x + static_cast<lv_coord_t>(index) * 5;
        const lv_coord_t packet_height = static_cast<lv_coord_t>(
            (static_cast<std::uint32_t>(buckets[index].frames) * 32U) / max_frames);
        if (packet_height > 0) {
            theme::rect(parent, bx, 88 - packet_height, 4, packet_height, theme::cyan());
        }
        if (buckets[index].event_marker) {
            theme::rect(parent, bx + 1, 54, 2, 3, theme::amber());
        }
    }
    draw_field_plot(parent, 0, chart_x, 98, chart_width, 36, snr_vals, buckets.size(),
                    -250, 50, theme::lime(), theme::text(), true);
    theme::rect(parent, chart_x, 138, chart_width, 32, lv_color_hex(0x040C0B));
    std::uint16_t max_crc = 1U;
    for (const TimelineBucketView &bucket : buckets) {
        if (bucket.crc_bad > max_crc) max_crc = bucket.crc_bad;
    }
    for (std::size_t index = 0; index < buckets.size(); ++index) {
        if (buckets[index].crc_bad == 0U) continue;
        const lv_coord_t bx = chart_x + static_cast<lv_coord_t>(index) * 5;
        const lv_coord_t crc_height = static_cast<lv_coord_t>(
            2U + (static_cast<std::uint32_t>(buckets[index].crc_bad) * 28U) / max_crc);
        theme::rect(parent, bx, 170 - crc_height, 4, crc_height, theme::fault());
    }

    char scale[12]{};
    std::snprintf(scale, sizeof(scale), "%u", static_cast<unsigned>(max_frames));
    draw_axis_chip(parent, chart_x + 2, 55, scale, theme::cyan());
    draw_axis_chip(parent, chart_x + 2, 77, "0", theme::text());
    draw_axis_chip(parent, chart_x + 2, 99, "+5", theme::lime());
    draw_axis_chip(parent, chart_x + 2, 123, "-25", theme::text());
    std::snprintf(scale, sizeof(scale), "%u", static_cast<unsigned>(max_crc));
    draw_axis_chip(parent, chart_x + 2, 139, scale, theme::fault());
    draw_axis_chip(parent, chart_x + 2, 159, "0", theme::text());
    draw_axis_chip(parent, chart_x + 36, 160, "-60S", theme::text_muted());
    draw_axis_chip(parent, chart_x + chart_width - 28, 160, "NOW", theme::pink());

    char line[24]{};
    theme::rect(parent, 0, 204, 320, 20, lv_color_hex(0x050808));
    put_label(parent, "RATE", 8, 210, theme::pink(), &font_pixel_6x8);
    std::snprintf(line, sizeof(line), "%lu/MIN", static_cast<unsigned long>(total_frames));
    put_label(parent, line, 38, 209, theme::text(), &font_mono_10);
    put_label(parent, "MEAN", 110, 210, theme::pink(), &font_pixel_6x8);
    const double mean_snr = total_snr_samples == 0U ? 0.0 :
        static_cast<double>(total_snr) / (10.0 * static_cast<double>(total_snr_samples));
    std::snprintf(line, sizeof(line), "%+.1f DB", mean_snr);
    put_label(parent, line, 140, 209, theme::lime(), &font_mono_10);
    put_label(parent, "CRC", 230, 210, theme::pink(), &font_pixel_6x8);
    const std::uint32_t crc_percent = total_frames == 0U ? 0U :
        (total_crc * 100U) / total_frames;
    std::snprintf(line, sizeof(line), "%lu%%", static_cast<unsigned long>(crc_percent));
    put_label(parent, line, 254, 209,
              crc_percent == 0U ? theme::cyan() : theme::fault(), &font_mono_10);
}

} // namespace
