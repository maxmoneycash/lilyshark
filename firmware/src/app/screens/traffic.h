#pragma once

// The live list of captured frames, and the filter over it.

#include "../drawing.h"
#include "../layout.h"
#include "../nodes.h"
#include "../radio_labels.h"
#include "../simulator/traffic.h"
#include "../state.h"

namespace {

void build_protocols(lv_obj_t *parent);
void build_timeline(lv_obj_t *parent);

void remember_primary_screen(Screen screen) noexcept;

void draw_radio_headers(lv_obj_t *parent) noexcept
{
    put_label(parent, "TIME", kRadioTimeX, kRadioHeadY, theme::pink(), &font_pixel_6x8);
    put_label(parent, "SRC", kRadioSrcX, kRadioHeadY, theme::pink(), &font_pixel_6x8);
    put_label(parent, "DST", kRadioDstX, kRadioHeadY, theme::pink(), &font_pixel_6x8);
    put_label(parent, "PR", kRadioPrX, kRadioHeadY, theme::pink(), &font_pixel_6x8);
    put_label(parent, "KIND", kRadioKindX, kRadioHeadY, theme::pink(), &font_pixel_6x8);
    put_label(parent, "H", kRadioHX, kRadioHeadY, theme::pink(), &font_pixel_6x8);
    put_label(parent, "SNR", kRadioSnrX, kRadioHeadY, theme::pink(), &font_pixel_6x8);
    theme::rule_line(parent, 6, 35, 308, 1, theme::pink());
}

void draw_radio_range_footer(lv_obj_t *parent, std::size_t first, std::size_t visible,
                             std::size_t count) noexcept
{
    if (count <= kRadioVisible) return;
    char line[24]{};
    std::snprintf(line, sizeof(line), "%u-%u / %u",
                  static_cast<unsigned>(first + 1U),
                  static_cast<unsigned>(first + visible),
                  static_cast<unsigned>(count));
    theme::rect(parent, 0, kRadioFooterY, 320, 18, lv_color_hex(0x050808));
    put_label(parent, line, 8, kRadioFooterY + 5, theme::pink(), &font_pixel_6x8);
    draw_up_down_chips(parent, kRadioFooterY + 3, first > 0U, first + visible < count);
}

void draw_radio_listen_card(lv_obj_t *parent, const char *title, lv_color_t title_color,
                            const RadioProfile &profile, const char *hint) noexcept
{
    draw_outline_rect(parent, 8, 40, 304, 148, theme::pink());
    put_label(parent, title, 16, 48, title_color, &font_pixel_6x8);
    put_clipped_label(parent, home_profile_tag(profile), 16, 64, 280, theme::text(),
                      &font_pixel_6x8);
    char freq[16]{};
    std::snprintf(freq, sizeof(freq), "%.3f",
                  static_cast<double>(profile.center_frequency_hz) / 1000000.0);
    put_label(parent, freq, 16, 78, theme::cyan(), &font_pixel_18x24);
    put_label(parent, "MHZ", 152, 90, theme::text_muted(), &font_pixel_6x8);
    char params[48]{};
    std::snprintf(params, sizeof(params), "BW %uK  SF%u  CR 4/%u  SYNC %04X",
                  static_cast<unsigned>(profile.bandwidth_hz / 1000U),
                  profile.spreading_factor, profile.coding_rate_denominator,
                  profile.sync_word);
    put_label(parent, params, 16, 110, theme::text(), &font_pixel_6x8);
    put_label(parent, hint, 16, 164, theme::text_muted(), &font_pixel_6x8);
}

void draw_radio_tools(lv_obj_t *parent) noexcept
{
    theme::rect(parent, 0, kRadioToolY, 320, 20, lv_color_hex(0x050808));
    const auto chip = [parent](lv_coord_t x, const char *label, bool selected = false) {
        draw_mode_chip(parent, x, kRadioToolY, kRadioToolW, kRadioToolH, label,
                       selected, true);
    };
    chip(4, "SPECTRUM");
    chip(66, "SURVEY");
    chip(128, "AIRTIME");
    chip(190, "EVENTS");
    chip(252, "FILTER", traffic_filter.active());
}

void open_radio_tool(Screen screen) noexcept
{
    current_screen = screen;
    if (screen == Screen::events) {
        events_scroll_offset = 0U;
        event_detail_open = false;
    }
    field_tab = FieldTab::Radio;
    app_shell.closeToAnalyzer();
    remember_primary_screen(current_screen);
    build_current_screen();
}

void build_traffic(lv_obj_t * parent)
{
#if defined(LILYSHARK_DEVICE)
    add_status_bar(parent, traffic_filter.active() ? "RADIO *" : "RADIO");
    constexpr lv_coord_t first_y = kRadioFirstY;
    constexpr lv_coord_t row_height = kRadioRowH;
    const auto &store = capture_runtime.frames();

    if(store.empty()) {
        draw_radio_listen_card(parent,
                               app_settings.simulate_mode ? "GENERATING SYNTHETIC FRAMES" :
                                                            "LISTENING FOR FRAMES",
                               app_settings.simulate_mode ? theme::amber() : theme::lime(),
                               radio_service.activeProfile(),
                               "NAMES APPEAR AFTER A PACKET LANDS.");
        draw_radio_tools(parent);
        return;
    }

    const TrafficFilterSnapshot filtered = trafficFilterSnapshot(store, traffic_filter);
    if(filtered.matching_frames == 0U) {
        put_centered_label(parent, "NO FRAMES MATCH THIS FILTER", 86,
                           theme::amber(), &font_pixel_6x8);
        char summary[64]{};
        (void)formatTrafficFilterSummary(summary, sizeof(summary), traffic_filter);
        put_centered_label(parent, summary, 108, theme::text_muted(), &font_mono_10);
        draw_radio_tools(parent);
        return;
    }
    draw_radio_headers(parent);
    const std::size_t selected_offset = resolve_traffic_selection();
    const std::size_t maximum_visible = filtered.matching_frames < kRadioVisible
        ? filtered.matching_frames : kRadioVisible;
    const std::size_t first_offset = selected_offset < maximum_visible
        ? 0 : selected_offset - maximum_visible + 1;
    const std::size_t visible = (filtered.matching_frames - first_offset) < maximum_visible
        ? filtered.matching_frames - first_offset : maximum_visible;
    for(std::size_t index = 0; index < visible; ++index) {
        const std::size_t offset = first_offset + index;
        const FrameRecord *record = newestMatchingFrame(store, traffic_filter, offset);
        if(record == nullptr) continue;
        const lv_coord_t y = first_y + static_cast<lv_coord_t>(index) * row_height;
        const bool selected = offset == selected_offset;
        if(selected) {
            theme::rect(parent, 0, y - 1, 320, row_height, lv_color_hex(0x0C1A18));
            theme::rect(parent, 0, y - 1, 3, row_height, theme::pink());
        }

        const bool malformed = record->decoded.state == DecodeState::Malformed;
        const lv_color_t row_color = selected ? theme::text() :
            ((record->raw.rf.crc == CrcStatus::Invalid || malformed)
                 ? theme::fault() : theme::lime());
        char time[12]{};
        char source[12]{};
        char destination[12]{};
        char hops[5]{};
        char snr[10]{};
        format_capture_time(time, sizeof(time), record->raw.rf.timestamp_us);
        format_radio_field_node(source, sizeof(source), record->decoded, FieldSource);
        format_radio_field_node(destination, sizeof(destination), record->decoded, FieldDestination);
        if(record->decoded.hasField(FieldHopStart) && record->decoded.hasField(FieldHopLimit) &&
           record->decoded.hop_start >= record->decoded.hop_limit) {
            std::snprintf(hops, sizeof(hops), "%u", record->decoded.hop_start - record->decoded.hop_limit);
        } else {
            std::snprintf(hops, sizeof(hops), "-");
        }
        std::snprintf(snr, sizeof(snr), "%+.1f", static_cast<double>(record->raw.rf.snr_db_x10) / 10.0);

        put_label(parent, time, kRadioTimeX, y, row_color, &font_mono_10);
        if(record->raw.rf.origin == FrameOrigin::Synthetic) {
            put_label(parent, "S", kRadioSrcX - 8, y,
                      selected ? theme::text() : theme::pink(), &font_mono_10);
        }
        put_clipped_label(parent, source, kRadioSrcX, y, kRadioSrcW, row_color, &font_mono_10);
        put_clipped_label(parent, destination, kRadioDstX, y, kRadioDstW, row_color,
                          &font_mono_10);
        put_label(parent, home_protocol_tag(record->decoded.protocol), kRadioPrX, y,
                  selected ? theme::pink() : theme::cyan(), &font_mono_10);
        put_label(parent, packetKindLabel(record->decoded), kRadioKindX, y, row_color,
                  &font_mono_10);
        put_label(parent, hops, kRadioHX, y, row_color, &font_mono_10);
        put_label(parent, snr, kRadioSnrX, y, row_color, &font_mono_10);
    }
    draw_radio_range_footer(parent, first_offset, visible, filtered.matching_frames);
    draw_radio_tools(parent);
#else
    add_simulator_live_status_bar(parent, traffic_filter.active() ? "RADIO *" : "RADIO");
    constexpr lv_coord_t first_y = kRadioFirstY;
    constexpr lv_coord_t row_height = kRadioRowH;
    const std::size_t matching_count = simulator_matching_sample_count();
    if(matching_count == 0U) {
        draw_radio_listen_card(parent,
                               traffic_filter.active() ? "NO FRAMES MATCH THIS FILTER" :
                                                         "LISTENING FOR FRAMES",
                               traffic_filter.active() ? theme::amber() : theme::lime(),
                               shell_active_profile(),
                               traffic_filter.active() ?
                                   "CLEAR THE FILTER TO SEE EVERY CAPTURED FRAME." :
                                   "NAMES APPEAR AFTER A PACKET LANDS.");
        draw_radio_tools(parent);
        return;
    }
    draw_radio_headers(parent);
    const std::size_t selected_offset = resolve_simulator_traffic_selection();
    const std::size_t maximum_visible = matching_count < kRadioVisible ? matching_count : kRadioVisible;
    const std::size_t first_offset = selected_offset < maximum_visible
        ? 0U : selected_offset - maximum_visible + 1U;
    const std::size_t visible = (matching_count - first_offset) < maximum_visible
        ? matching_count - first_offset : maximum_visible;
    for(std::size_t index = 0U; index < visible; ++index) {
        const std::size_t offset = first_offset + index;
        const simulator::TrafficSample *sample = simulator_matching_sample(offset);
        if(sample == nullptr) continue;
        const lv_coord_t y = first_y + static_cast<lv_coord_t>(index) * row_height;
        const bool selected = offset == selected_offset;
        if(selected) {
            theme::rect(parent, 0, y - 1, 320, row_height, lv_color_hex(0x0C1A18));
            theme::rect(parent, 0, y - 1, 3, row_height, theme::pink());
        }

        const bool malformed =
            sample->decode_outcome == simulator::SimulatedDecodeOutcome::Malformed;
        const lv_color_t row_color = selected ? theme::text() :
            ((!sample->crc_valid || malformed) ? theme::fault() :
             (sample->protocol == simulator::SimulatedProtocol::Unknown
                  ? theme::text_muted() : theme::lime()));
        char time[12]{};
        char source[12]{};
        char destination[12]{};
        char hops[5]{};
        char snr[10]{};
        const bool has_decoded_route =
            sample->source_node != simulator::kNoNode &&
            sample->decode_outcome != simulator::SimulatedDecodeOutcome::Raw &&
            sample->decode_outcome != simulator::SimulatedDecodeOutcome::Malformed;
        format_simulator_clock(time, sizeof(time), sample->timestamp_seconds_of_day);
        format_radio_endpoint(source, sizeof(source), sample->source_node, has_decoded_route);
        format_radio_endpoint(destination, sizeof(destination), sample->destination_node,
                              has_decoded_route);
        if(has_decoded_route) {
            std::snprintf(hops, sizeof(hops), "%u", static_cast<unsigned>(sample->hops));
        } else {
            std::snprintf(hops, sizeof(hops), "-");
        }
        std::snprintf(snr, sizeof(snr), "%+.1f",
                      static_cast<double>(sample->snr_db_x10) / 10.0);
        put_label(parent, time, kRadioTimeX, y, row_color, &font_mono_10);
        put_clipped_label(parent, source, kRadioSrcX, y, kRadioSrcW, row_color, &font_mono_10);
        put_clipped_label(parent, destination, kRadioDstX, y, kRadioDstW, row_color,
                          &font_mono_10);
        const char *pr = simulator_protocol_label(sample->protocol);
        if (std::strcmp(pr, "UNKNOWN") == 0) pr = "RF";
        put_label(parent, pr, kRadioPrX, y,
                  selected ? theme::pink() : theme::cyan(), &font_mono_10);
        put_label(parent, simulator_packet_kind_label(*sample), kRadioKindX, y,
                  row_color, &font_mono_10);
        put_label(parent, hops, kRadioHX, y, row_color, &font_mono_10);
        put_label(parent, snr, kRadioSnrX, y, row_color, &font_mono_10);
    }
    draw_radio_range_footer(parent, first_offset, visible, matching_count);
    draw_radio_tools(parent);
#endif
}

void build_traffic_filter(lv_obj_t *parent)
{
#if defined(LILYSHARK_DEVICE)
    add_status_bar(parent, "FILTER");
    const TrafficFilterSnapshot snapshot = trafficFilterSnapshot(
        capture_runtime.frames(), traffic_filter);
    const std::size_t retained = snapshot.retained_frames;
    const std::size_t matching = snapshot.matching_frames;
#else
    add_simulator_live_status_bar(parent, "FILTER");
    const std::size_t retained = simulator_live_telemetry.traffic().size;
    const std::size_t matching = simulator_matching_sample_count();
#endif
    char line[40]{};
    std::snprintf(line, sizeof(line), "MATCH  %u / %u",
                  static_cast<unsigned>(matching), static_cast<unsigned>(retained));
    put_label(parent, line, 8, 28,
              matching == 0U ? theme::amber() : theme::lime(), &font_pixel_6x8);
    put_label(parent, "CAPTURE FILES STAY COMPLETE.", 8, 40,
              theme::text_muted(), &font_pixel_6x8);

    struct FilterRow { const char *label; const char *value; };
    const std::array<FilterRow, 3> rows = {{
        {"PROTOCOL", trafficProtocolPredicateLabel(traffic_filter.protocol)},
        {"DECODE", trafficDecodePredicateLabel(traffic_filter.decode)},
        {"CRC", trafficCrcPredicateLabel(traffic_filter.crc)},
    }};
    for (std::size_t index = 0U; index < rows.size(); ++index) {
        const lv_coord_t y = kFiltFirstY + static_cast<lv_coord_t>(index) * kFiltRowH;
        const bool selected = traffic_filter_selection == index;
        if (selected) {
            theme::rect(parent, 0, y, 320, kFiltRowH, lv_color_hex(0x0C1A18));
            theme::rect(parent, 0, y, 3, kFiltRowH, theme::pink());
        }
        put_label(parent, rows[index].label, 10, y + 8,
                  selected ? theme::pink() : theme::text(), &font_pixel_6x8);
        lv_obj_t *value = theme::label(parent, rows[index].value,
            selected ? theme::lime() : theme::text_muted(), &font_mono_10);
        lv_obj_align_to(value, parent, LV_ALIGN_TOP_RIGHT, -8, y + 8);
        theme::rule_line(parent, 6, y + kFiltRowH - 1, 308, 1, theme::grid());
    }
    theme::rect(parent, 0, kToolStripY, 320, 20, lv_color_hex(0x050808));
    draw_outline_rect(parent, 8, kToolStripY, kEventBackW, kEventBackH, theme::pink());
    put_label(parent, "BACK", 12, kToolStripY + 5, theme::pink(), &font_pixel_6x8);
    put_label(parent, traffic_filter.active() ? "ACTIVE" : "ALL",
              72, kToolStripY + 6,
              traffic_filter.active() ? theme::pink() : theme::text_muted(),
              &font_pixel_6x8);
    put_label(parent, "L / R", 148, kToolStripY + 6, theme::text_muted(),
              &font_pixel_6x8);
    draw_outline_rect(parent, kToolChipX, kToolStripY, kToolChipW, kToolChipH, theme::pink());
    put_label(parent, "CLEAR", kToolChipX + 17, kToolStripY + 5, theme::pink(),
              &font_pixel_6x8);
}

} // namespace
