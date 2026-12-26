#pragma once

// Which protocols are on the air, and how much of each can be read.

#include "../drawing.h"
#include "../state.h"
#include "../view_options.h"

namespace {

constexpr std::array<const char *, 6> protocol_health_labels = {{
    "MESHTASTIC", "MESHCORE", "RETICULUM", "CUSTOM / APP", "UNKNOWN / RAW", "MALFORMED",
}};

struct ProtocolHealthSnapshot {
    std::array<std::uint32_t, 6> rows{};
    std::array<std::uint32_t, 6> crc_bad_by_row{};
    std::array<std::int16_t, 6> mean_snr_db_x10{};
    std::array<bool, 6> health_metrics_available{};
    std::uint32_t total = 0U;
    std::uint32_t decoded = 0U;
    std::uint32_t crc_bad = 0U;
};

ProtocolHealthSnapshot current_protocol_health() noexcept
{
    ProtocolHealthSnapshot snapshot{};
#if defined(LILYSHARK_DEVICE)
    const DiagnosticCounters &counters = rolling_diagnostics.snapshot().counters;
    const DiagnosticProtocolMetrics meshtastic = counters.protocolMetrics(ProtocolId::Meshtastic);
    const DiagnosticProtocolMetrics meshcore = counters.protocolMetrics(ProtocolId::MeshCore);
    const DiagnosticProtocolMetrics reticulum = counters.protocolMetrics(ProtocolId::Reticulum);
    const DiagnosticProtocolMetrics unknown = counters.protocolMetrics(ProtocolId::Unknown);
    const DiagnosticProtocolMetrics custom = counters.protocolMetrics(ProtocolId::Custom);
    snapshot.rows[0] = static_cast<std::uint32_t>(meshtastic.frames - meshtastic.malformed_frames);
    snapshot.rows[1] = static_cast<std::uint32_t>(meshcore.frames - meshcore.malformed_frames);
    snapshot.rows[2] = static_cast<std::uint32_t>(reticulum.frames - reticulum.malformed_frames);
    snapshot.rows[3] = static_cast<std::uint32_t>(custom.frames - custom.malformed_frames);
    snapshot.rows[4] = static_cast<std::uint32_t>(unknown.frames - unknown.malformed_frames);
    snapshot.rows[5] = static_cast<std::uint32_t>(counters.malformed_frames);
    const std::array<DiagnosticProtocolMetrics, 5> metrics = {{
        meshtastic, meshcore, reticulum, custom, unknown,
    }};
    for(std::size_t index = 0U; index < metrics.size(); ++index) {
        snapshot.crc_bad_by_row[index] = static_cast<std::uint32_t>(
            metrics[index].nonmalformed_crc_invalid_frames);
        snapshot.mean_snr_db_x10[index] = metrics[index].nonmalformedMeanSnrDbX10();
        snapshot.health_metrics_available[index] = snapshot.rows[index] != 0U &&
            metrics[index].hasNonmalformedMeanSnr();
    }
    snapshot.total = static_cast<std::uint32_t>(counters.total_frames);
    snapshot.decoded = snapshot.rows[0] + snapshot.rows[1] + snapshot.rows[2] + snapshot.rows[3];
    snapshot.crc_bad = static_cast<std::uint32_t>(counters.crc_invalid_frames);
#else
    const simulator::ProtocolMixSnapshot &mix = simulator_live_telemetry.protocolMix();
    const auto nonmalformed = [&](simulator::SimulatedProtocol protocol) noexcept {
        const std::size_t index = static_cast<std::size_t>(protocol);
        return static_cast<std::uint32_t>(mix.packets_last_minute[index] -
                                          mix.malformed_by_protocol_last_minute[index]);
    };
    snapshot.rows = {{
        nonmalformed(simulator::SimulatedProtocol::Meshtastic),
        nonmalformed(simulator::SimulatedProtocol::MeshCore),
        nonmalformed(simulator::SimulatedProtocol::Reticulum),
        0U,
        nonmalformed(simulator::SimulatedProtocol::Unknown),
        mix.malformed_last_minute,
    }};
    snapshot.total = mix.total_last_minute;
    // "DECODED" means a protocol decoder classified the frame without a
    // structural error. Header-only/opaque protected bodies still count, just
    // as they do on the device; UNKNOWN/RAW and MALFORMED do not.
    snapshot.decoded = snapshot.rows[0] + snapshot.rows[1] + snapshot.rows[2] +
                       snapshot.rows[3];
    for(const std::uint16_t failures : mix.crc_failures_last_minute) {
        snapshot.crc_bad += failures;
    }
    const auto copy_health = [&](std::size_t row,
                                 simulator::SimulatedProtocol protocol) noexcept {
        const std::size_t index = static_cast<std::size_t>(protocol);
        snapshot.crc_bad_by_row[row] =
            mix.nonmalformed_crc_failures_last_minute[index];
        snapshot.mean_snr_db_x10[row] = mix.nonmalformed_mean_snr_db_x10[index];
        snapshot.health_metrics_available[row] = snapshot.rows[row] != 0U;
    };
    copy_health(0U, simulator::SimulatedProtocol::Meshtastic);
    copy_health(1U, simulator::SimulatedProtocol::MeshCore);
    copy_health(2U, simulator::SimulatedProtocol::Reticulum);
    copy_health(4U, simulator::SimulatedProtocol::Unknown);
#endif
    return snapshot;
}

void build_protocols(lv_obj_t *parent)
{
#if defined(LILYSHARK_DEVICE)
    add_status_bar(parent, "PROTOCOLS", "BAT 100%", "GPS LOCK", "60 SEC");
#else
    add_simulator_live_status_bar(parent, "PROTOCOLS");
#endif
    const ProtocolHealthSnapshot snapshot = current_protocol_health();
    char line[64]{};
    const std::uint32_t decoded_percent = snapshot.total == 0U ? 0U :
        (snapshot.decoded * 100U) / snapshot.total;
    put_label(parent, "FRAMES", 8, 28, theme::pink(), &font_pixel_6x8);
    std::snprintf(line, sizeof(line), "%lu", static_cast<unsigned long>(snapshot.total));
    put_label(parent, line, 56, 28, theme::text(), &font_pixel_6x8);
    put_label(parent, "DEC", 120, 28, theme::pink(), &font_pixel_6x8);
    std::snprintf(line, sizeof(line), "%lu%%", static_cast<unsigned long>(decoded_percent));
    put_label(parent, line, 146, 28, theme::lime(), &font_pixel_6x8);
    put_label(parent, "CRC", 210, 28, theme::pink(), &font_pixel_6x8);
    std::snprintf(line, sizeof(line), "%lu", static_cast<unsigned long>(snapshot.crc_bad));
    put_label(parent, line, 236, 28,
              snapshot.crc_bad == 0U ? theme::cyan() : theme::amber(), &font_pixel_6x8);
    put_label(parent, "/60S", 280, 28, theme::text_muted(), &font_pixel_6x8);
    theme::rule_line(parent, 6, 42, 308, 1, theme::pink());

    const std::array<lv_color_t, 6> colors = {{
        theme::lime(), theme::cyan(), theme::pink(), theme::amber(),
        theme::text_muted(), theme::fault(),
    }};
    std::uint32_t largest = 1U;
    for(const std::uint32_t count : snapshot.rows) if(count > largest) largest = count;
    for(std::size_t index = 0; index < protocol_health_labels.size(); ++index) {
        const lv_coord_t y = 51 + static_cast<lv_coord_t>(index) * 26;
        const bool selected = index == protocols_selection;
        if(selected) {
            theme::rect(parent, 3, y - 1, 314, 24, lv_color_hex(0x0C1A18));
            theme::rect(parent, 3, y - 1, 3, 24, theme::pink());
        }
        const lv_color_t text_color = selected ? theme::pink() : theme::text();
        put_label(parent, protocol_health_labels[index], 9, y + 6, text_color, &font_pixel_6x8);
        theme::rect(parent, 113, y + 4, 102, 10,
                    selected ? theme::rule() : theme::surface());
        const lv_coord_t fill = static_cast<lv_coord_t>(
            (static_cast<std::uint64_t>(snapshot.rows[index]) * 98ULL) / largest);
        if(fill > 0) theme::rect(parent, 115, y + 6, fill, 6,
                                 selected ? theme::pink() : colors[index]);
        const std::uint32_t percent = snapshot.total == 0U ? 0U :
            (snapshot.rows[index] * 100U) / snapshot.total;
        std::snprintf(line, sizeof(line), "%3lu  %2lu%%",
                      static_cast<unsigned long>(snapshot.rows[index]),
                      static_cast<unsigned long>(percent));
        put_label(parent, line, 230, y + 6, text_color, &font_pixel_6x8);
        theme::rule_line(parent, 6, y + 23, 308, 1, theme::grid());
    }
}

void protocol_detail_activity(std::array<std::uint16_t, 30> &activity) noexcept
{
    const std::size_t selected = protocols_selection % protocol_health_labels.size();
#if defined(LILYSHARK_DEVICE)
    for(std::size_t index = 0U; index < activity.size(); ++index) {
        const std::size_t older_age = (activity.size() - 1U - index) * 2U + 1U;
        std::uint64_t count = 0U;
        for(std::size_t pair = 0U; pair < 2U; ++pair) {
            const DiagnosticBucket *bucket = rolling_diagnostics.newest(older_age - pair);
            if(bucket == nullptr) continue;
            if(selected == 5U) {
                count += bucket->counters.malformed_frames;
                continue;
            }
            const ProtocolId protocol = selected == 0U ? ProtocolId::Meshtastic :
                (selected == 1U ? ProtocolId::MeshCore :
                 (selected == 2U ? ProtocolId::Reticulum :
                  (selected == 3U ? ProtocolId::Custom : ProtocolId::Unknown)));
            const DiagnosticProtocolMetrics metrics = bucket->protocolMetrics(protocol);
            count += metrics.frames - metrics.malformed_frames;
        }
        activity[index] = static_cast<std::uint16_t>(count > 0xffffU ? 0xffffU : count);
    }
#else
    if(selected == 3U) return;
    for(std::size_t index = 0U; index < activity.size(); ++index) {
        const std::size_t older_age = (activity.size() - 1U - index) * 2U + 1U;
        std::uint32_t count = 0U;
        for(std::size_t pair = 0U; pair < 2U; ++pair) {
            if(selected == 5U) {
                count += simulator_live_telemetry.timelineOutcomeFrames(
                    simulator::SimulatedDecodeOutcome::Malformed, older_age - pair);
            } else {
                const simulator::SimulatedProtocol protocol = selected == 0U
                    ? simulator::SimulatedProtocol::Meshtastic
                    : (selected == 1U ? simulator::SimulatedProtocol::MeshCore
                       : (selected == 2U ? simulator::SimulatedProtocol::Reticulum
                          : simulator::SimulatedProtocol::Unknown));
                const simulator::RfTimelineProtocolBucket bucket =
                    simulator_live_telemetry.timelineProtocolBucket(protocol, older_age - pair);
                count += bucket.frames - bucket.malformed_frames;
            }
        }
        activity[index] = static_cast<std::uint16_t>(count);
    }
#endif
}

void build_protocol_detail(lv_obj_t *parent)
{
#if defined(LILYSHARK_DEVICE)
    add_status_bar(parent, "PROTO", "BAT 100%", "GPS LOCK", "60 SEC");
#else
    add_simulator_live_status_bar(parent, "PROTO");
#endif
    const ProtocolHealthSnapshot snapshot = current_protocol_health();
    const std::size_t selected = protocols_selection % protocol_health_labels.size();
    const std::uint32_t frames = snapshot.rows[selected];
    const std::uint32_t share = snapshot.total == 0U ? 0U :
        (frames * 100U) / snapshot.total;
    const std::uint32_t bad = snapshot.crc_bad_by_row[selected];
    const bool health_available = snapshot.health_metrics_available[selected];
    const std::uint32_t valid = frames == 0U ? 0U :
        ((frames > bad ? frames - bad : 0U) * 100U) / frames;
    char line[64]{};
    put_label(parent, protocol_health_labels[selected], 8, 28, theme::pink(),
              &font_pixel_6x8);
    put_label(parent, "FRAMES", 8, 46, theme::pink(), &font_pixel_6x8);
    std::snprintf(line, sizeof(line), "%lu", static_cast<unsigned long>(frames));
    put_label(parent, line, 8, 56, theme::cyan(), &font_pixel_18x24);
    std::snprintf(line, sizeof(line), "%lu%%", static_cast<unsigned long>(share));
    put_label(parent, "SHARE", 120, 46, theme::pink(), &font_pixel_6x8);
    put_label(parent, line, 120, 56, theme::text(), &font_pixel_18x24);
    put_label(parent, "CRC", 200, 46, theme::pink(), &font_pixel_6x8);
    if (health_available) {
        std::snprintf(line, sizeof(line), "%lu%%", static_cast<unsigned long>(valid));
    } else {
        std::snprintf(line, sizeof(line), "--");
    }
    put_label(parent, line, 200, 56,
              !health_available ? theme::text_muted() :
              (valid < 90U ? theme::fault() : theme::lime()),
              &font_pixel_18x24);
    if (health_available) {
        std::snprintf(line, sizeof(line), "MEAN  %+.1f DB",
                      static_cast<double>(snapshot.mean_snr_db_x10[selected]) / 10.0);
    } else {
        std::snprintf(line, sizeof(line), "MEAN  --");
    }
    put_label(parent, line, 8, 86, theme::cyan(), &font_pixel_6x8);
    put_label(parent, "ACTIVITY / 60S", 8, 98, theme::text_muted(), &font_pixel_6x8);
    add_grid(parent, 7, 107, 306, 68, 50, 22);
    std::array<std::uint16_t, 30> activity{};
    protocol_detail_activity(activity);
    std::uint16_t maximum = 1U;
    for(const std::uint16_t count : activity) if(count > maximum) maximum = count;
    for(std::size_t index = 0U; index < activity.size(); ++index) {
        const lv_coord_t height = static_cast<lv_coord_t>(
            (static_cast<std::uint32_t>(activity[index]) * 56U) / maximum);
        if(height > 0) {
            theme::rect(parent, 12 + static_cast<lv_coord_t>(index) * 10,
                        169 - height, 6, height,
                        selected == 5U ? theme::fault() : theme::lime());
        }
    }
    char scale[8]{};
    std::snprintf(scale, sizeof(scale), "%u", static_cast<unsigned>(maximum));
    const lv_color_t count_ink = selected == 5U ? theme::fault() : theme::lime();
    draw_axis_chip(parent, 8, 108, scale, count_ink);
    draw_axis_chip(parent, 8, 158, "0", theme::text());
    draw_axis_chip(parent, 8, 176, "-60S", theme::text_muted());
    draw_axis_chip(parent, 284, 176, "NOW", theme::pink());
    constexpr std::array<const char *, 6> explanations = {{
        "HEADERS, ROUTES, HOPS, CHANNEL.",
        "TRANSPORT, PATH, PROTECTED BODY.",
        "HEADERS, CONTEXT, HOPS, IFAC.",
        "APP DECODERS AND CAPTURE POINTERS.",
        "RAW BYTES, NO MATCHING DECODER.",
        "FAILED STRUCTURE OR CRC CHECK.",
    }};
    draw_back_strip(parent, explanations[selected]);
}

} // namespace
