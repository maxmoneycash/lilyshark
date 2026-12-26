#pragma once

// What happened and when: the log, one event in full, and the way into WATCH.

#include "../drawing.h"
#include "../event_log.h"
#include "../layout.h"
#include "../simulator/traffic.h"
#include "../state.h"

namespace {

#if !defined(LILYSHARK_DEVICE)
const char *simulator_event_kind_label(simulator::SimulatedEventKind kind) noexcept
{
    switch(kind) {
        case simulator::SimulatedEventKind::NodeAppeared: return "NEW NODE";
        case simulator::SimulatedEventKind::HighUtilization: return "HIGH UTIL";
        case simulator::SimulatedEventKind::NodeSilent: return "NODE LOST";
        case simulator::SimulatedEventKind::Interference: return "STRONG INT";
        case simulator::SimulatedEventKind::TrafficBurst: return "RF BURST";
        case simulator::SimulatedEventKind::CaptureReady: return "CAPTURE";
        case simulator::SimulatedEventKind::SurveyComplete: return "SURVEY";
        default: return "EVENT";
    }
}

lv_color_t simulator_event_color(simulator::SimulatedEventSeverity severity) noexcept
{
    switch(severity) {
        case simulator::SimulatedEventSeverity::Success: return theme::lime();
        case simulator::SimulatedEventSeverity::Warning: return theme::amber();
        case simulator::SimulatedEventSeverity::Error: return theme::fault();
        case simulator::SimulatedEventSeverity::Info:
        default: return theme::cyan();
    }
}

void format_simulator_event_message(char *output, std::size_t capacity,
                                    const simulator::EventSample &event) noexcept
{
    switch(event.kind) {
        case simulator::SimulatedEventKind::NodeAppeared:
            std::snprintf(output, capacity, "%s APPEARED WITH SNR %+.1f DB",
                          simulator_node_name(event.node), static_cast<double>(event.value) / 10.0);
            break;
        case simulator::SimulatedEventKind::HighUtilization:
            std::snprintf(output, capacity, "CHANNEL UTILIZATION REACHED %ld%%",
                          static_cast<long>(event.value));
            break;
        case simulator::SimulatedEventKind::NodeSilent:
            std::snprintf(output, capacity, "%s SILENT FOR %ld MINUTES",
                          simulator_node_name(event.node), static_cast<long>(event.value));
            break;
        case simulator::SimulatedEventKind::Interference:
            std::snprintf(output, capacity, "INTERFERENCE SPIKE NEAR %.3f MHZ",
                          static_cast<double>(event.value) / 1000.0);
            break;
        case simulator::SimulatedEventKind::TrafficBurst:
            std::snprintf(output, capacity, "TRAFFIC BURST REACHED %ld PKT/MIN",
                          static_cast<long>(event.value));
            break;
        case simulator::SimulatedEventKind::SurveyComplete:
            std::snprintf(output, capacity, "60-SECOND SURVEY CAPTURED %ld FRAMES",
                          static_cast<long>(event.value));
            break;
        case simulator::SimulatedEventKind::CaptureReady:
        default:
            std::snprintf(output, capacity, "NATIVE CAPTURE AND PCAP WRITERS ARE READY");
            break;
    }
}
#endif

void build_event_detail(lv_obj_t *parent)
{
#if defined(LILYSHARK_DEVICE)
    add_status_bar(parent, "EVENT");
#else
    add_simulator_live_status_bar(parent, "EVENT");
#endif
    const char *time = "--:--";
    const char *kind = "EVENT";
    const char *message = "EVENT IS NO LONGER AVAILABLE.";
    lv_color_t color = theme::text_muted();
    char position[20]{};
#if !defined(LILYSHARK_DEVICE)
    char simulator_time[16]{};
    char simulator_message[112]{};
#endif
#if defined(LILYSHARK_DEVICE)
    const RuntimeEvent *event = runtime_event_history.newest(events_scroll_offset);
    if(event != nullptr) {
        const std::uint64_t uptime_seconds = event->timestamp_us / 1000000ULL;
        static char event_time[16]{};
        std::snprintf(event_time, sizeof(event_time), "%02llu:%02llu:%02llu",
                      static_cast<unsigned long long>((uptime_seconds / 3600ULL) % 100ULL),
                      static_cast<unsigned long long>((uptime_seconds / 60ULL) % 60ULL),
                      static_cast<unsigned long long>(uptime_seconds % 60ULL));
        time = event_time;
        kind = runtime_event_type_label(event->type);
        message = event->message;
        color = runtime_event_color(event->severity);
    }
    std::snprintf(position, sizeof(position), "EVENT %u OF %u",
                  static_cast<unsigned>(events_scroll_offset + 1U),
                  static_cast<unsigned>(runtime_event_history.size()));
#else
    const simulator::EventsSnapshot &events = simulator_live_telemetry.events();
    if(events.size == 0U) events_scroll_offset = 0U;
    else if(events_scroll_offset >= events.size) events_scroll_offset = events.size - 1U;
    const simulator::EventSample *event = events.newest(events_scroll_offset);
    if(event != nullptr) {
        format_simulator_clock(simulator_time, sizeof(simulator_time),
                               event->timestamp_seconds_of_day);
        format_simulator_event_message(simulator_message, sizeof(simulator_message), *event);
        time = simulator_time;
        kind = simulator_event_kind_label(event->kind);
        message = simulator_message;
        color = simulator_event_color(event->severity);
    }
    std::snprintf(position, sizeof(position), "EVENT %u OF %u",
                  static_cast<unsigned>(events_scroll_offset + 1U),
                  static_cast<unsigned>(events.size));
#endif

    put_label(parent, position, 8, 31, theme::pink(), &font_pixel_6x8);
    put_label(parent, time, 8, 46, color, &font_pixel_18x24);
    const lv_coord_t kind_x = 8 + static_cast<lv_coord_t>(std::strlen(time) * 18) + 10;
    put_label(parent, kind, kind_x > 200 ? 200 : kind_x, 56, color, &font_pixel_6x8);
    theme::rule_line(parent, 6, 76, 308, 1, theme::pink());
    char body[120]{};
    ascii_upper(body, sizeof(body), message);
    lv_obj_t *detail = theme::label(parent, body, theme::text(), &font_mono_10);
    lv_obj_set_pos(detail, 8, 88);
    lv_obj_set_size(detail, 304, 108);
    lv_label_set_long_mode(detail, LV_LABEL_LONG_WRAP);
    lv_obj_set_style_text_line_space(detail, 4, 0);
    draw_back_strip(parent);
    draw_outline_rect(parent, 72, kEventBackY, 32, kEventBackH, theme::pink());
    put_label(parent, "UP", 82, kEventBackY + 5, theme::pink(), &font_pixel_6x8);
    draw_outline_rect(parent, 112, kEventBackY, 40, kEventBackH, theme::pink());
    put_label(parent, "DOWN", 120, kEventBackY + 5, theme::pink(), &font_pixel_6x8);
}

void draw_events_range_footer(lv_obj_t *parent, std::size_t first, std::size_t visible,
                              std::size_t count) noexcept
{
    if (count <= kEventsVisible) return;
    char line[24]{};
    std::snprintf(line, sizeof(line), "%u-%u / %u",
                  static_cast<unsigned>(first + 1U),
                  static_cast<unsigned>(first + visible),
                  static_cast<unsigned>(count));
    theme::rect(parent, 0, kEventsFooterY, 320, 20, lv_color_hex(0x050808));
    put_label(parent, line, 8, kEventsFooterY + 6, theme::pink(), &font_pixel_6x8);
    draw_up_down_chips(parent, kEventsFooterY + 4, first > 0U, first + visible < count);
}

#if !defined(LILYSHARK_DEVICE)
void stage_simulated_watch() noexcept;
#endif

/// The way into WATCH from Events, by touch or by W. Coloured by what is
/// waiting there.
void draw_watch_chip(lv_obj_t *parent) noexcept
{
#if !defined(LILYSHARK_DEVICE)
    stage_simulated_watch();
#endif
    const IdentityWatch *watch = identity_watch();
    const IdentityAlert *worst = watch == nullptr ? nullptr : watch->alert(0U);
    const lv_color_t color = worst == nullptr ? theme::text_muted()
                             : worst->weight == IdentityWeight::Alert ? theme::fault()
                                                                      : theme::amber();
    put_label(parent, "W WATCH", 264, 26, color, &font_pixel_6x8);
}

void build_events(lv_obj_t * parent)
{
    if(event_detail_open) {
        build_event_detail(parent);
        return;
    }
#if defined(LILYSHARK_DEVICE)
    {
    add_status_bar(parent, "EVENTS");
    if(runtime_event_history.empty()) {
        draw_watch_chip(parent);
        draw_outline_rect(parent, 8, 70, 304, 88, theme::pink());
        put_label(parent, "NO EVENTS YET", 16, 86, theme::pink(), &font_pixel_6x8);
        put_label(parent, "HARDWARE AND ANALYZER ACTIONS APPEAR HERE.", 16, 108,
                  theme::text_muted(), &font_pixel_6x8);
        return;
    }

    const std::size_t maximum_offset = runtime_event_history.size() > kEventsVisible
        ? runtime_event_history.size() - kEventsVisible : 0U;
    if(events_scroll_offset > maximum_offset) events_scroll_offset = maximum_offset;
    const std::size_t remaining = runtime_event_history.size() - events_scroll_offset;
    const std::size_t visible = remaining < kEventsVisible ? remaining : kEventsVisible;
    put_label(parent, "TIME", 7, 26, theme::pink(), &font_pixel_6x8);
    put_label(parent, "KIND", 57, 26, theme::pink(), &font_pixel_6x8);
    draw_watch_chip(parent);
    theme::rule_line(parent, 6, 36, 308, 1, theme::pink());
    for(std::size_t index = 0; index < visible; ++index) {
        const RuntimeEvent *event = runtime_event_history.newest(events_scroll_offset + index);
        if(event == nullptr) continue;
        const std::uint64_t uptime_seconds = event->timestamp_us / 1000000ULL;
        char time[12]{};
        std::snprintf(time, sizeof(time), "%02llu:%02llu",
                      static_cast<unsigned long long>((uptime_seconds / 3600ULL) % 100ULL),
                      static_cast<unsigned long long>((uptime_seconds / 60ULL) % 60ULL));
        const lv_color_t color = runtime_event_color(event->severity);
        const lv_coord_t y = kEventsFirstY + static_cast<lv_coord_t>(index) * kEventsRowH;
        const bool selected = index == 0U;
        if(selected) {
            theme::rect(parent, 0, y - 2, 320, kEventsRowH, lv_color_hex(0x0C1A18));
            theme::rect(parent, 0, y - 2, 3, kEventsRowH, theme::pink());
        }
        const lv_color_t row_color = selected ? theme::pink() : color;
        put_label(parent, time, 7, y, row_color, &font_mono_10);
        put_label(parent, runtime_event_type_label(event->type), 57, y, row_color,
                  &font_pixel_6x8);
        char body[120]{};
        ascii_upper(body, sizeof(body), event->message);
        put_clipped_label(parent, body, 7, y + 15, 296,
                          selected ? theme::text() : theme::text(), &font_mono_10);
        if(selected) put_label(parent, ">", 306, y + 14, theme::pink(), &font_pixel_6x8);
        theme::rule_line(parent, 6, y + 28, 308, 1, theme::grid());
    }
    draw_events_range_footer(parent, events_scroll_offset, visible,
                             runtime_event_history.size());
    return;
    }
#else
    add_simulator_live_status_bar(parent, "EVENTS");
    const simulator::EventsSnapshot &events = simulator_live_telemetry.events();
    if (events.size == 0U) {
        draw_outline_rect(parent, 8, 70, 304, 88, theme::pink());
        put_label(parent, "NO EVENTS YET", 16, 86, theme::pink(), &font_pixel_6x8);
        put_label(parent, "HARDWARE AND ANALYZER ACTIONS APPEAR HERE.", 16, 108,
                  theme::text_muted(), &font_pixel_6x8);
        return;
    }
    const std::size_t maximum_offset = events.size > kEventsVisible
        ? events.size - kEventsVisible : 0U;
    if(events_scroll_offset > maximum_offset) events_scroll_offset = maximum_offset;
    const std::size_t remaining = events.size - events_scroll_offset;
    const std::size_t visible = remaining < kEventsVisible ? remaining : kEventsVisible;
    put_label(parent, "TIME", 7, 26, theme::pink(), &font_pixel_6x8);
    put_label(parent, "KIND", 61, 26, theme::pink(), &font_pixel_6x8);
    draw_watch_chip(parent);
    theme::rule_line(parent, 6, 36, 308, 1, theme::pink());
    for(std::size_t index = 0U; index < visible; ++index) {
        const simulator::EventSample *event = events.newest(events_scroll_offset + index);
        if(event == nullptr) continue;
        const lv_coord_t y = kEventsFirstY + static_cast<lv_coord_t>(index) * kEventsRowH;
        const bool selected = index == 0U;
        if(selected) {
            theme::rect(parent, 0, y - 2, 320, kEventsRowH, lv_color_hex(0x0C1A18));
            theme::rect(parent, 0, y - 2, 3, kEventsRowH, theme::pink());
        }
        const lv_color_t row_color = selected ? theme::pink() :
                                                simulator_event_color(event->severity);
        char time[16]{};
        char detail[112]{};
        format_simulator_clock(time, sizeof(time), event->timestamp_seconds_of_day);
        format_simulator_event_message(detail, sizeof(detail), *event);
        ascii_upper(detail, sizeof(detail), detail);
        put_label(parent, time, 7, y, row_color, &font_mono_10);
        put_label(parent, simulator_event_kind_label(event->kind), 61, y,
                  row_color, &font_pixel_6x8);
        put_clipped_label(parent, detail, 7, y + 15, 296, theme::text(), &font_mono_10);
        if(selected) put_label(parent, ">", 306, y + 14, theme::pink(), &font_pixel_6x8);
        theme::rule_line(parent, 6, y + 28, 308, 1, theme::grid());
    }
    draw_events_range_footer(parent, events_scroll_offset, visible, events.size);
#endif
}

} // namespace
