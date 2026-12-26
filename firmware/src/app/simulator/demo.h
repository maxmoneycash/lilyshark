#pragma once

// The scripted demo, and moving the simulated radio forward in time.

#if !defined(LILYSHARK_DEVICE)

#include "../current_screen.h"
#include "../input/touch.h"
#include "../layout.h"
#include "../spectrum_plot.h"
#include "../state.h"
#include "traffic.h"

namespace {

bool simulator_screen_from_name(const char *name, Screen &screen) noexcept
{
    struct NamedScreen {
        const char *name;
        Screen screen;
    };
    constexpr std::array<NamedScreen, static_cast<std::size_t>(Screen::count)> named = {{
        {"traffic", Screen::traffic},
        {"traffic-filter", Screen::traffic_filter},
        {"protocols", Screen::protocols},
        {"protocol-detail", Screen::protocol_detail},
        {"spectrum", Screen::spectrum},
        {"nodes", Screen::nodes},
        {"node-detail", Screen::node_detail},
        {"packet-detail", Screen::packet_detail},
        {"map", Screen::map},
        {"survey", Screen::survey},
        {"airtime", Screen::utilization},
        {"timeline", Screen::timeline},
        {"events", Screen::events},
        {"watch", Screen::identity},
    }};
    for(const NamedScreen &candidate : named) {
        if(std::strcmp(name, candidate.name) != 0) continue;
        screen = candidate.screen;
        return true;
    }
    return false;
}

struct SimulatorDemoStep {
    std::uint32_t key;
    std::uint32_t hold_ms;
    const char *label;
};

constexpr SimulatorDemoStep simulator_demo_steps[] = {
    {LV_KEY_ENTER, 2200U, "First-run welcome"},
    {LV_KEY_ENTER, 2400U, "What Lilyshark can diagnose"},
    {LV_KEY_ENTER, 2200U, "Choose a mesh network"},
    {LV_KEY_DOWN, 1000U, "Select MeshCore"},
    {LV_KEY_ENTER, 2200U, "Choose a radio profile"},
    {LV_KEY_RIGHT, 1000U, "Compare matching presets"},
    {LV_KEY_ENTER, 2400U, "Learn the field controls"},
    {LV_KEY_ENTER, 2400U, "Device readiness check"},
    {LV_KEY_ENTER, 2600U, "Home"},
    {'P', 2200U, "Radio profile picker"},
    {LV_KEY_UP, 1000U, "Select matching US profile"},
    {LV_KEY_ENTER, 1800U, "Apply the profile"},
    {'M', 1800U, "Back to Home"},
    {'8', 2400U, "Settings"},
    {LV_KEY_ENTER, 2200U, "Settings: Radio profiles"},
    {LV_KEY_ESC, 1200U, "Back to Settings"},
    {LV_KEY_DOWN, 700U, "Select Capture & Storage"},
    {LV_KEY_ENTER, 2400U, "Capture & Storage"},
    {LV_KEY_ENTER, 1500U, "Stop capture"},
    {LV_KEY_ENTER, 1800U, "Restart capture"},
    {LV_KEY_ESC, 1200U, "Back to Settings"},
    {LV_KEY_DOWN, 700U, "Select Device Status"},
    {LV_KEY_ENTER, 2400U, "Device Status"},
    {LV_KEY_ESC, 1200U, "Back to Settings"},
    {LV_KEY_DOWN, 700U, "Select Display & Input"},
    {LV_KEY_ENTER, 2200U, "Display & Input"},
    {LV_KEY_RIGHT, 900U, "Adjust display brightness"},
    {LV_KEY_DOWN, 600U, "Select keyboard light"},
    {LV_KEY_RIGHT, 900U, "Adjust keyboard light"},
    {LV_KEY_DOWN, 600U, "Select optional GPS"},
    {0U, 900U, "Keep optional GPS enabled"},
    {LV_KEY_DOWN, 600U, "Select startup view"},
    {LV_KEY_RIGHT, 1200U, "Resume the last analyzer view"},
    {LV_KEY_ESC, 1200U, "Back to Settings"},
    {LV_KEY_DOWN, 700U, "Select Help"},
    {LV_KEY_ENTER, 2400U, "Help"},
    {LV_KEY_RIGHT, 2400U, "About Lilyshark"},
    {LV_KEY_LEFT, 1400U, "Back to Help"},
    {LV_KEY_ESC, 1200U, "Back to Settings"},
    {LV_KEY_DOWN, 700U, "Select About"},
    {LV_KEY_ENTER, 2200U, "About Lilyshark"},
    {LV_KEY_ESC, 1200U, "Back to Settings"},
    {LV_KEY_DOWN, 700U, "Select Run Setup Again"},
    {LV_KEY_ENTER, 2200U, "Guarded setup reset"},
    {LV_KEY_ESC, 1500U, "Cancel reset"},
    {'M', 1800U, "Back to Home"},
    {'1', 2600U, "Live Traffic"},
    {LV_KEY_DOWN, 800U, "Select a packet"},
    {LV_KEY_ENTER, 2200U, "Packet inspector: summary"},
    {LV_KEY_RIGHT, 2000U, "Packet inspector: RF metadata"},
    {LV_KEY_RIGHT, 2000U, "Packet inspector: decoder analysis"},
    {LV_KEY_RIGHT, 1800U, "Packet inspector: hex bytes"},
    {LV_KEY_DOWN, 1800U, "Packet hex bytes: next page"},
    {LV_KEY_DOWN, 1800U, "Packet hex bytes: final page"},
    {LV_KEY_RIGHT, 2000U, "Packet inspector: current writer state"},
    {LV_KEY_ESC, 1200U, "Back to Traffic"},
    {'9', 3000U, "Protocol health: rolling decoder mix"},
    {LV_KEY_DOWN, 1800U, "Inspect MeshCore activity"},
    {LV_KEY_ENTER, 2600U, "MeshCore protocol health detail"},
    {LV_KEY_ENTER, 2200U, "Filter Traffic to MeshCore"},
    {'X', 2400U, "Traffic Filter tool"},
    {LV_KEY_RIGHT, 1600U, "Compare another protocol predicate"},
    {'R', 1200U, "Reset the Traffic filter"},
    {LV_KEY_ENTER, 1600U, "Return to the complete Traffic list"},
    {'2', 2600U, "Spectrum"},
    {LV_KEY_ENTER, 2200U, "Spectrum ownership warning"},
    {LV_KEY_DOWN, 900U, "Confirm spectrum scan"},
    {LV_KEY_ENTER, 2600U, "Spectrum scan running"},
    {LV_KEY_ENTER, 1400U, "Spectrum scan cancelled"},
    {LV_KEY_UP, 900U, "Switch to fast narrow scan"},
    {LV_KEY_ENTER, 900U, "Fast narrow scan running"},
    {0U, 1600U, "Fast narrow result complete"},
    {'3', 2400U, "Observed Nodes"},
    {LV_KEY_DOWN, 800U, "Select a node"},
    {LV_KEY_ENTER, 2400U, "Node Detail"},
    {LV_KEY_ESC, 1000U, "Back to Nodes"},
    {'4', 2600U, "Map"},
    {'5', 2200U, "Survey"},
    {LV_KEY_ENTER, 2600U, "Survey running"},
    {'6', 2600U, "Airtime"},
    {'T', 3200U, "RF Timeline: rate, SNR, CRC and events"},
    {LV_KEY_DOWN, 1800U, "Timeline filtered to Meshtastic"},
    {'7', 2800U, "Events"},
    {LV_KEY_ENTER, 2600U, "Full event message"},
    {LV_KEY_DOWN, 1800U, "Next event detail"},
    {LV_KEY_ESC, 1600U, "Back to Events"},
    {'M', 2600U, "Tour complete: Home"},
};
constexpr std::size_t simulator_demo_step_count =
    sizeof(simulator_demo_steps) / sizeof(simulator_demo_steps[0]);

void reset_simulator_demo() noexcept
{
    app_shell = AppShell{};
    app_settings = defaultAppSettings();
    onboarding_complete = false;
    onboarding_save_failed = false;
    onboarding_network_selection = 0U;
    onboarding_profile_selection = 0U;
    display_input_selection = 0U;
    reset_confirmation_yes = false;
    spectrum_confirmation_selection = 1U;
    spectrum_scan_mode = SpectrumScanMode::FastNarrow;
    shell_notice[0] = '\0';
    simulator_active_profile_index = 0U;
    simulator_traffic_selection = 5U;
    simulator_traffic_selected_sequence = 0U;
    simulator_packet_detail_selection = 5U;
    simulator_packet_detail_sample_valid = false;
    simulator_node_selection = 2U;
    simulator_node_selected_id = 0U;
    simulator_node_selection_valid = false;
    simulator_node_detail_id = 0U;
    simulator_node_detail_selection_valid = false;
    map_zoom = kMapZoomDefault;
    map_satellite = true;
    map_chart = false;
    packet_detail_byte_offset = 0U;
    packet_detail_tab = 0U;
    events_scroll_offset = 0U;
    simulator_spectrum_scanning = false;
    simulator_spectrum_started_ms = 0U;
    simulator_spectrum_partial_points = 0U;
    simulator_spectrum_cancelled = false;
    simulator_survey_running = false;
    simulator_live_telemetry.reset();
    traffic_filter = TrafficFilter{};
    traffic_filter_selection = 0U;
    focus_simulator_inspector_packet();
    protocols_selection = 0U;
    timeline_filter_selection = 0U;
    current_screen = Screen::traffic;
    build_current_screen();
}

bool validate_simulator_demo_step(std::size_t index, bool after_hold) noexcept
{
    const ShellRoute route = app_shell.route();
    bool valid = true;
    switch(index) {
        case 0U: valid = route == ShellRoute::OnboardingWelcome; break;
        case 1U: valid = route == ShellRoute::OnboardingCapabilities; break;
        case 2U: case 3U: valid = route == ShellRoute::OnboardingNetwork; break;
        case 4U: case 5U: valid = route == ShellRoute::OnboardingProfile; break;
        case 6U: valid = route == ShellRoute::OnboardingControls; break;
        case 7U: valid = route == ShellRoute::OnboardingReadiness; break;
        case 8U: valid = route == ShellRoute::Home; break;
        case 9U: case 10U: case 11U:
            valid = route == ShellRoute::RadioProfiles;
            if(index == 11U) {
                valid = valid && simulator_active_profile_index == 1U &&
                    simulator_live_telemetry.activeProtocol() ==
                        simulator::SimulatedProtocol::MeshCore;
            }
            break;
        case 12U: valid = route == ShellRoute::Home; break;
        case 13U: case 15U: case 16U: case 20U: case 21U: case 23U: case 24U:
        case 33U: case 34U: case 38U: case 39U: case 41U: case 42U: case 44U:
            valid = route == ShellRoute::Settings; break;
        case 14U: valid = route == ShellRoute::RadioProfiles; break;
        case 17U: case 18U: case 19U: valid = route == ShellRoute::Storage; break;
        case 22U: valid = route == ShellRoute::DeviceStatus; break;
        case 25U: case 26U: case 27U: case 28U: case 29U: case 30U: case 31U: case 32U:
            valid = route == ShellRoute::DisplayInput;
            if(index == 30U) valid = valid && app_settings.gps_enabled;
            break;
        case 35U: case 37U: valid = route == ShellRoute::Help; break;
        case 36U: case 40U: valid = route == ShellRoute::About; break;
        case 43U: valid = route == ShellRoute::ResetConfirmation; break;
        case 45U: valid = route == ShellRoute::Home; break;
        case 46U: case 47U: case 55U: case 59U: case 63U:
            valid = route == ShellRoute::Analyzer && current_screen == Screen::traffic;
            if(index == 59U) valid = valid && traffic_filter.active();
            if(index == 63U) valid = valid && !traffic_filter.active();
            break;
        case 48U: case 49U: case 50U: case 51U: case 52U: case 53U: case 54U:
            valid = route == ShellRoute::Analyzer && current_screen == Screen::packet_detail &&
                    packet_detail_tab == (index < 52U ? index - 48U :
                                          (index < 54U ? 3U : 4U));
            break;
        case 56U: case 57U:
            valid = route == ShellRoute::Analyzer && current_screen == Screen::protocols; break;
        case 58U:
            valid = route == ShellRoute::Analyzer && current_screen == Screen::protocol_detail;
            break;
        case 60U: case 61U: case 62U:
            valid = route == ShellRoute::Analyzer && current_screen == Screen::traffic_filter;
            break;
        case 64U:
            valid = route == ShellRoute::Analyzer && current_screen == Screen::spectrum; break;
        case 65U: case 66U:
            valid = route == ShellRoute::SpectrumConfirmation; break;
        case 67U:
            valid = route == ShellRoute::Analyzer && current_screen == Screen::spectrum &&
                    simulator_spectrum_scanning &&
                    spectrum_scan_mode == SpectrumScanMode::DeepBand;
            break;
        case 68U:
            valid = route == ShellRoute::Analyzer && current_screen == Screen::spectrum &&
                    !simulator_spectrum_scanning && simulator_spectrum_cancelled;
            break;
        case 69U:
            valid = route == ShellRoute::Analyzer && current_screen == Screen::spectrum &&
                    spectrum_scan_mode == SpectrumScanMode::FastNarrow &&
                    !simulator_spectrum_cancelled && simulator_spectrum_partial_points == 0U;
            break;
        case 70U:
            valid = route == ShellRoute::Analyzer && current_screen == Screen::spectrum &&
                    spectrum_scan_mode == SpectrumScanMode::FastNarrow &&
                    (after_hold ? !simulator_spectrum_scanning : simulator_spectrum_scanning);
            break;
        case 71U:
            valid = route == ShellRoute::Analyzer && current_screen == Screen::spectrum &&
                    !simulator_spectrum_scanning && !simulator_spectrum_cancelled &&
                    simulator_spectrum_partial_points == simulator_spectrum_total_points();
            break;
        case 72U: case 73U: case 75U:
            valid = route == ShellRoute::Analyzer && current_screen == Screen::nodes; break;
        case 74U:
            valid = route == ShellRoute::Analyzer && current_screen == Screen::node_detail; break;
        case 76U:
            valid = route == ShellRoute::Analyzer && current_screen == Screen::map &&
                    app_settings.gps_enabled; break;
        case 77U:
            valid = route == ShellRoute::Analyzer && current_screen == Screen::survey; break;
        case 78U:
            valid = route == ShellRoute::Analyzer && current_screen == Screen::survey &&
                    simulator_survey_running && !simulator_spectrum_scanning; break;
        case 79U:
            valid = route == ShellRoute::Analyzer && current_screen == Screen::utilization; break;
        case 80U: case 81U:
            valid = route == ShellRoute::Analyzer && current_screen == Screen::timeline; break;
        case 82U: case 85U:
            valid = route == ShellRoute::Analyzer && current_screen == Screen::events &&
                    !event_detail_open; break;
        case 83U: case 84U:
            valid = route == ShellRoute::Analyzer && current_screen == Screen::events &&
                    event_detail_open; break;
        case 86U: valid = route == ShellRoute::Home; break;
        default: valid = false; break;
    }
    if(!valid) {
        std::fprintf(stderr, "UI tour state mismatch at %02zu/%02zu (%s, %s hold)\n",
                     index + 1U, simulator_demo_step_count,
                     simulator_demo_steps[index].label, after_hold ? "after" : "before");
    }
    return valid;
}

bool simulator_screen_changed(simulator::TelemetryChange changes, Screen screen) noexcept
{
    using simulator::TelemetryChange;
    switch(screen) {
        case Screen::traffic:
        case Screen::traffic_filter:
        case Screen::packet_detail:
            return simulator::changed(changes, TelemetryChange::Traffic);
        case Screen::protocols:
        case Screen::protocol_detail:
            return simulator::changed(changes, TelemetryChange::ProtocolMix);
        case Screen::spectrum:
            return simulator_spectrum_scanning &&
                   simulator::changed(changes, TelemetryChange::Spectrum);
        case Screen::nodes:
        case Screen::node_detail:
        case Screen::map:
            return simulator::changed(changes, TelemetryChange::Nodes);
        case Screen::survey:
            return simulator::changed(changes, TelemetryChange::Survey);
        case Screen::utilization:
            return simulator::changed(changes, TelemetryChange::Airtime);
        case Screen::timeline:
            return simulator::changed(changes, TelemetryChange::Timeline);
        case Screen::events:
            return simulator::changed(changes, TelemetryChange::Events);
        case Screen::messages:
            return simulator::changed(changes, TelemetryChange::Traffic);
        case Screen::identity:
            return false; // a staged scene, the same on every frame
        case Screen::count:
        default:
            return false;
    }
}

void advance_simulator_live_data(std::uint32_t elapsed_ms) noexcept
{
    bool force_redraw = false;
    const simulator::TrafficSample *previous_newest_traffic =
        simulator_matching_sample(0U);
    const bool follow_newest_traffic = simulator_traffic_selected_sequence == 0U ||
        (previous_newest_traffic != nullptr &&
         previous_newest_traffic->sequence == simulator_traffic_selected_sequence);
    const std::uint64_t previous_event_generation =
        simulator_live_telemetry.events().generation;
    simulator::TelemetryChange changes = simulator_live_telemetry.advance(elapsed_ms);
    if(simulator::changed(changes, simulator::TelemetryChange::Traffic)) {
        if(follow_newest_traffic) {
            const simulator::TrafficSample *newest = simulator_matching_sample(0U);
            simulator_traffic_selection = 0U;
            simulator_traffic_selected_sequence = newest == nullptr ? 0U : newest->sequence;
        } else {
            (void)resolve_simulator_traffic_selection();
        }
    }
    const simulator::EventsSnapshot &events = simulator_live_telemetry.events();
    if(events.generation != previous_event_generation &&
       (events_scroll_offset > 0U || event_detail_open)) {
        constexpr std::size_t maximum_visible = kEventsVisible;
        const std::size_t maximum_offset = event_detail_open
            ? (events.size == 0U ? 0U : events.size - 1U)
            : (events.size > maximum_visible ? events.size - maximum_visible : 0U);
        if(events_scroll_offset < maximum_offset) ++events_scroll_offset;
    }
    if(simulator_survey_running && !simulator_live_telemetry.survey().running) {
        simulator_survey_running = false;
        changes |= simulator::TelemetryChange::Survey;
    }
    if(simulator_spectrum_scanning) {
        const std::uint32_t elapsed = simulator_live_telemetry.elapsedMilliseconds() -
                                      simulator_spectrum_started_ms;
        if(elapsed >= simulator_spectrum_duration_ms()) {
            simulator_spectrum_scanning = false;
            simulator_spectrum_partial_points = simulator_spectrum_total_points();
            simulator_spectrum_cancelled = false;
            simulator_live_telemetry.setCapturePaused(false);
            changes |= simulator::TelemetryChange::Spectrum;
            force_redraw = true;
        }
    }
    if(app_shell.route() == ShellRoute::Analyzer &&
       (force_redraw || simulator_screen_changed(changes, current_screen))) {
        build_current_screen();
    }
}

void set_simulator_demo_title(lv_display_t *display, const char *label,
                              std::size_t step) noexcept
{
    char title[160]{};
    std::snprintf(title, sizeof(title), "Lilyshark UI Tour  %02zu/%02zu  -  %s",
                  step, simulator_demo_step_count, label);
    lv_sdl_window_set_title(display, title);
    std::fprintf(stderr, "UI tour %02zu/%02zu: %s\n",
                 step, simulator_demo_step_count, label);
}

bool simulator_signal_exists(const char *path) noexcept
{
    if(path == nullptr || path[0] == '\0') return false;
    std::FILE *file = std::fopen(path, "rb");
    if(file == nullptr) return false;
    std::fclose(file);
    return true;
}

bool write_simulator_signal(const char *path) noexcept
{
    if(path == nullptr || path[0] == '\0') return false;
    std::FILE *file = std::fopen(path, "wb");
    if(file == nullptr) return false;
    const bool closed = std::fclose(file) == 0;
    return closed;
}

void handle_pointer_click(lv_event_t *)
{
    lv_indev_t *indev = lv_indev_active();
    if(indev == nullptr) return;
    lv_point_t point{};
    lv_indev_get_point(indev, &point);
    if(point.x < 0 || point.y < 0 || point.x >= theme::screen_width ||
       point.y >= theme::screen_height) return;
    handle_touch_tap(static_cast<std::uint16_t>(point.x),
                     static_cast<std::uint16_t>(point.y));
}

} // namespace

#endif // !LILYSHARK_DEVICE
