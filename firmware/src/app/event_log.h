#pragma once

// Recording what happened: the event log, and the marker it leaves on the timeline.

#if defined(LILYSHARK_DEVICE)

#include "layout.h"
#include "state.h"

namespace {

const char *runtime_event_type_label(RuntimeEventType type) noexcept
{
    switch(type) {
        case RuntimeEventType::System: return "SYSTEM";
        case RuntimeEventType::Radio: return "RADIO";
        case RuntimeEventType::Profile: return "PROFILE";
        case RuntimeEventType::Capture: return "CAPTURE";
        case RuntimeEventType::Storage: return "STORAGE";
        case RuntimeEventType::Spectrum: return "SPECTRUM";
        case RuntimeEventType::Screenshot: return "SCREENSHOT";
        case RuntimeEventType::Survey: return "SURVEY";
        case RuntimeEventType::Hardware: return "HARDWARE";
        case RuntimeEventType::Security: return "SECURITY";
        case RuntimeEventType::Count: default: return "EVENT";
    }
}

lv_color_t runtime_event_color(RuntimeEventSeverity severity) noexcept
{
    switch(severity) {
        case RuntimeEventSeverity::Success: return theme::lime();
        case RuntimeEventSeverity::Warning: return theme::amber();
        case RuntimeEventSeverity::Error: return theme::fault();
        case RuntimeEventSeverity::Info:
        case RuntimeEventSeverity::Count:
        default: return theme::cyan();
    }
}

void record_runtime_event(RuntimeEventSeverity severity, RuntimeEventType type,
                          const char *message) noexcept
{
    DiagnosticObservation marker{};
    marker.timestamp_ms = static_cast<std::uint32_t>(esp_timer_get_time() / 1000ULL);
    marker.has_frame = false;
    marker.event_marker_count = 1U;
    (void)rolling_diagnostics.ingest(marker);
    const RuntimeEventAppendResult result = runtime_event_history.append(
        static_cast<std::uint64_t>(esp_timer_get_time()), severity, type, message);
    if(result != RuntimeEventAppendResult::Invalid &&
       app_shell.route() == ShellRoute::Analyzer && current_screen == Screen::events &&
       (events_scroll_offset > 0U || event_detail_open)) {
        constexpr std::size_t maximum_visible = kEventsVisible;
        const std::size_t maximum_offset = event_detail_open
            ? (runtime_event_history.empty() ? 0U : runtime_event_history.size() - 1U)
            : (runtime_event_history.size() > maximum_visible
                ? runtime_event_history.size() - maximum_visible : 0U);
        events_scroll_offset = events_scroll_offset < maximum_offset
            ? events_scroll_offset + 1U : maximum_offset;
    }
    live_data_dirty = true;
}

} // namespace

#endif // LILYSHARK_DEVICE
