#pragma once

// What a key does, on every analyzer screen.

#include "../chat/screen.h"
#include "../chat/state.h"
#include "../chat/threads.h"
#include "../current_screen.h"
#include "../device/link_output.h"
#include "../device/profiles.h"
#include "../event_log.h"
#include "../layout.h"
#include "../map/geometry.h"
#include "../nodes.h"
#include "../screens/nodes.h"
#include "../screens/packet_detail.h"
#include "../screens/protocols.h"
#include "../screens/watch.h"
#include "../shell/channel_key_screens.h"
#include "../shell/channel_keys.h"
#include "../simulator/traffic.h"
#include "../spectrum_plot.h"
#include "../state.h"
#include "../view_options.h"
#include "navigation.h"

namespace {

bool activate_node_detail_action(bool open_chat) noexcept
{
    if (app_shell.route() != ShellRoute::Analyzer ||
        current_screen != Screen::node_detail) {
        return false;
    }
#if defined(LILYSHARK_DEVICE)
    std::array<LiveNodeSummary, 8> live_nodes{};
    const std::size_t count = collect_live_nodes(live_nodes);
    const LiveNodeSummary *node = nullptr;
    for (std::size_t index = 0; index < count; ++index) {
        if (!live_node_matches(live_nodes[index], node_detail_protocol, node_detail_id)) {
            continue;
        }
        node = &live_nodes[index];
        break;
    }
    if (node == nullptr) return true;
    if (open_chat) {
        open_chat_with_node(node->id, node->label);
        return true;
    }
    if (!node->has_position) return true;
    node_selected_protocol = node->protocol;
    node_selected_id = node->id;
    node_selection_valid = true;
    open_field_tab(FieldTab::Map);
    return true;
#else
    const simulator::NodeSnapshot *node = simulator_node_detail_selection_valid
        ? simulator_established_node_by_id(simulator_node_detail_id) : nullptr;
    if (node == nullptr) return true;
    const char *callsign = "NODE";
    for (std::size_t index = 0; index < simulator::kNodeCount; ++index) {
        if (simulator_live_telemetry.nodes().nodes[index].id != node->id) continue;
        callsign = nodes[index % nodes.size()].name;
        break;
    }
    if (open_chat) {
        open_chat_with_node(node->id, callsign);
        return true;
    }
    open_field_tab(FieldTab::Map);
    return true;
#endif
}

void handle_navigation_key(uint32_t key)
{
    if (chat_open) {
        (void)handle_chat_key(key);
        return;
    }
    // The channel key manager types names and 32-digit keys, so like Chat it
    // takes the whole keyboard while it is open and hands it back on Back.
    if (channel_keys_open && app_shell.route() == ShellRoute::Settings) {
        (void)handle_channel_keys_key(key);
        return;
    }
    if ((key == 'c' || key == 'C' || key == 'm' || key == 'M') &&
        activate_node_detail_action(key == 'c' || key == 'C')) {
        return;
    }
    if (current_screen == Screen::map && app_shell.route() == ShellRoute::Analyzer &&
        (key == '+' || key == '=' || key == '-' ||
         key == 'i' || key == 'I' || key == 'd' || key == 'D' ||
         key == 'g' || key == 'G' ||
         key == LV_KEY_UP || key == LV_KEY_DOWN ||
         key == LV_KEY_LEFT || key == LV_KEY_RIGHT ||
         (key == LV_KEY_ENTER && !map_popup.open))) {
        bool changed = false;
        if ((key == '+' || key == '=') && map_zoom < kMapZoomMax) {
            ++map_zoom;
            changed = true;
        } else if (key == '-' && map_zoom > kMapZoomMin) {
            --map_zoom;
            changed = true;
        } else if (key == 'i' || key == 'I') {
            changed = apply_map_layer(true, false);
        } else if (key == 'd' || key == 'D') {
            changed = apply_map_layer(false, false);
        } else if (key == 'g' || key == 'G') {
            changed = apply_map_layer(false, true);
        } else if (key == LV_KEY_UP || key == LV_KEY_DOWN || key == LV_KEY_LEFT ||
                   key == LV_KEY_RIGHT) {
            // The trackball is the precise pointer on this device. A fingertip
            // covers about 40 px of a 320 px panel, which at deep zoom is most
            // of the gap between two operators standing together, so rolling
            // beats dragging for looking around without losing the dot you
            // were aiming at.
            constexpr int kMapKeyPanPx = 32;
            // Scale the step by the latitude the map was last drawn at, so a
            // detent moves the same number of pixels wherever you are.
            const double mpp = map_meters_per_pixel(
                map_last_origin_valid ? map_last_origin_lat : 37.775);
            const double step = static_cast<double>(kMapKeyPanPx) * mpp;
            if (key == LV_KEY_LEFT) {
                map_pan_east_m -= step;
            } else if (key == LV_KEY_RIGHT) {
                map_pan_east_m += step;
            } else if (key == LV_KEY_UP) {
                map_pan_north_m += step;
            } else {
                map_pan_north_m -= step;
            }
            map_panned = true;
            map_popup.open = false;
            changed = true;
        } else if (key == LV_KEY_ENTER) {
            // One click steps the view inward through four useful heights --
            // neighbourhood, town, streets, houses -- and past the deepest it
            // swings back out wide. Returning to your own position lives on
            // the MAP chip, which appears exactly when you have panned away.
            constexpr int kMapZoomStops[] = {10, 13, 16, 19};
            int next_zoom = kMapZoomStops[0];
            for (const int stop : kMapZoomStops) {
                if (stop > map_zoom) {
                    next_zoom = stop;
                    break;
                }
            }
            map_zoom = next_zoom;
            changed = true;
        }
        if (changed) build_current_screen();
        return;
    }
    if (current_screen == Screen::timeline &&
        app_shell.route() == ShellRoute::Analyzer) {
        std::size_t filter = 5U;
        if (key == 'a' || key == 'A') filter = 0U;
        else if (key == 'h' || key == 'H') filter = 1U;
        else if (key == 'k' || key == 'K') filter = 2U;
        else if (key == 'n' || key == 'N') filter = 3U;
        else if (key == 'w' || key == 'W') filter = 4U;
        if (filter < 5U) {
            if (apply_timeline_filter(filter)) build_current_screen();
            return;
        }
    }
    const ShellRoute starting_route = app_shell.route();
    if(starting_route == ShellRoute::SpectrumConfirmation ||
       starting_route == ShellRoute::ResetConfirmation) {
        (void)handle_shell_navigation_key(key);
        return;
    }
    if(key >= '1' && key <= '8' && onboarding_complete &&
       !isOnboardingRoute(app_shell.route()) && app_shell.route() != ShellRoute::Splash) {
        constexpr std::array<Screen, 7> direct_views = {{
            Screen::traffic, Screen::spectrum, Screen::nodes, Screen::map,
            Screen::survey, Screen::utilization, Screen::events,
        }};
        if(key == '8') {
            field_tab = FieldTab::Radio;
            app_shell.closeToAnalyzer();
            (void)app_shell.open(ShellRoute::Settings);
        } else {
            current_screen = direct_views[static_cast<std::size_t>(key - '1')];
            if(current_screen == Screen::events) {
                events_scroll_offset = 0U;
                event_detail_open = false;
            }
            if (current_screen == Screen::nodes) field_tab = FieldTab::Nodes;
            else if (current_screen == Screen::map) field_tab = FieldTab::Map;
            else field_tab = FieldTab::Radio;
            // Leaving Chat by a number key has to close it. handle_touch_tap
            // dispatches on chat_open before anything else, so a stale flag
            // sent every tap to the chat handler and left the screen you were
            // actually looking at completely dead to touch.
            chat_open = false;
            app_shell.closeToAnalyzer();
            remember_primary_screen(current_screen);
        }
        build_current_screen();
        return;
    }
    if(current_screen == Screen::identity && !chat_open &&
       app_shell.route() == ShellRoute::Analyzer && handle_identity_key(key)) {
        return;
    }
    if((key == '9' || key == 't' || key == 'T' || key == 'c' || key == 'C' ||
        key == 'e' || key == 'E' || key == 'w' || key == 'W') &&
       onboarding_complete && !isOnboardingRoute(app_shell.route()) &&
       app_shell.route() != ShellRoute::Splash) {
        if (key == 'c' || key == 'C') {
            open_field_tab(FieldTab::Chat);
            return;
        } else {
            // MESSAGES gathers the readable text pulled out of captured
            // traffic. It had no key at all: the only door was finishing a
            // survey and tapping one of three result buttons, so the screen
            // that answers "what did the air actually say" was unreachable
            // for anyone who had not run a capture.
            if (key == '9') current_screen = Screen::protocols;
            else if (key == 'e' || key == 'E') current_screen = Screen::messages;
            else if (key == 'w' || key == 'W') {
                current_screen = Screen::identity;
                identity_selection = 0U;
                identity_detail_open = false;
                identity_accept_armed = false;
                field_tab = FieldTab::Radio;
            }
            else current_screen = Screen::timeline;
            chat_open = false;
            app_shell.closeToAnalyzer();
            remember_primary_screen(current_screen);
        }
        build_current_screen();
        return;
    }
    if(key == 'm' || key == 'M' || key == '0') {
        if(onboarding_complete && !isOnboardingRoute(app_shell.route()) &&
           app_shell.route() != ShellRoute::Splash) {
            if(app_shell.route() == ShellRoute::Home) {
                if(!app_shell.goBack()) app_shell.closeToAnalyzer();
            } else {
                event_detail_open = false;
                field_tab = FieldTab::Lily;
                app_shell.closeToAnalyzer();
                (void)app_shell.open(ShellRoute::Home);
            }
            build_current_screen();
        }
        return;
    }
    if(key == '?') {
        if(app_shell.route() != ShellRoute::Splash) {
            (void)app_shell.open(ShellRoute::Help);
            build_current_screen();
        }
        return;
    }
    if(key == 'p' || key == 'P') {
        if(onboarding_complete && !isOnboardingRoute(app_shell.route()) &&
           app_shell.route() != ShellRoute::Splash) {
            shell_notice[0] = '\0';
#if defined(LILYSHARK_DEVICE)
            app_shell.setProfileSelection(active_profile_index, builtinProfileCount());
#else
            app_shell.setProfileSelection(simulator_active_profile_index, builtinProfileCount());
#endif
            (void)app_shell.open(ShellRoute::RadioProfiles);
            build_current_screen();
        }
        return;
    }
#if defined(LILYSHARK_DEVICE)
    if(key == 's' || key == 'S') {
        take_device_screenshot();
        return;
    }
#endif

    if(handle_shell_navigation_key(key)) return;

#if defined(LILYSHARK_DEVICE)
    if(key == '-' || key == '+') {
        apply_tuned_profile(stepProfileFrequency(radio_service.activeProfile(),
                                                 key == '+' ? 1 : -1),
                            key == '+' ? "frequency up" : "frequency down");
        return;
    }
    if(key == 'b' || key == 'B') {
        apply_tuned_profile(cycleProfileBandwidth(radio_service.activeProfile()), "bandwidth");
        return;
    }
    if(key == 'f' || key == 'F') {
        apply_tuned_profile(cycleProfileSpreadingFactor(radio_service.activeProfile()),
                            "spreading factor");
        return;
    }
    // R, not C. Chat claimed C in an earlier change and returns before this
    // ever runs, so coding rate had quietly become unreachable from the
    // keyboard while the README still documented it.
    //
    // Traffic Filter already answers to R to reset itself, and it is further
    // down this same chain -- so this has to stand aside there, or moving the
    // key would fix one shadow by creating another.
    if((key == 'r' || key == 'R') && current_screen != Screen::traffic_filter) {
        apply_tuned_profile(cycleProfileCodingRate(radio_service.activeProfile()), "coding rate");
        return;
    }
#endif

    if((key == 'x' || key == 'X') && current_screen == Screen::traffic) {
        traffic_filter_selection = 0U;
        current_screen = Screen::traffic_filter;
        build_current_screen();
        return;
    }
    if((key == 'r' || key == 'R') && current_screen == Screen::traffic_filter) {
        traffic_filter = TrafficFilter{};
#if defined(LILYSHARK_DEVICE)
        traffic_selected_sequence = 0U;
#endif
        simulator_traffic_selection = 0U;
        simulator_traffic_selected_sequence = 0U;
        build_current_screen();
        return;
    }
    if((key == 'u' || key == 'U' || key == 'd' || key == 'D') &&
       current_screen == Screen::spectrum &&
       app_shell.route() == ShellRoute::Analyzer) {
        const SpectrumScanMode next = (key == 'u' || key == 'U')
            ? SpectrumScanMode::FastNarrow : SpectrumScanMode::DeepBand;
        if (apply_spectrum_scan_mode(next)) build_current_screen();
        return;
    }

    if(key == LV_KEY_ENTER || key == '\r') {
        if(current_screen == Screen::events) {
#if defined(LILYSHARK_DEVICE)
            if(runtime_event_history.empty()) return;
#endif
            event_detail_open = true;
            build_current_screen();
            return;
        }
        if(current_screen == Screen::protocols) {
            current_screen = Screen::protocol_detail;
            build_current_screen();
            return;
        }
        if(current_screen == Screen::protocol_detail) {
            traffic_filter = TrafficFilter{};
            switch(protocols_selection % protocol_health_labels.size()) {
                case 0U: traffic_filter.protocol = TrafficProtocolPredicate::Meshtastic; break;
                case 1U: traffic_filter.protocol = TrafficProtocolPredicate::MeshCore; break;
                case 2U: traffic_filter.protocol = TrafficProtocolPredicate::Reticulum; break;
                case 3U: traffic_filter.protocol = TrafficProtocolPredicate::Custom; break;
                case 4U: traffic_filter.protocol = TrafficProtocolPredicate::Unknown; break;
                case 5U: traffic_filter.decode = TrafficDecodePredicate::Malformed; break;
                default: break;
            }
            if((protocols_selection % protocol_health_labels.size()) != 5U) {
                traffic_filter.decode = TrafficDecodePredicate::NonMalformed;
            }
#if defined(LILYSHARK_DEVICE)
            traffic_selected_sequence = 0U;
#endif
            simulator_traffic_selection = 0U;
            simulator_traffic_selected_sequence = 0U;
            current_screen = Screen::traffic;
            build_current_screen();
            return;
        }
        if(current_screen == Screen::traffic_filter) {
#if defined(LILYSHARK_DEVICE)
            traffic_selected_sequence = 0U;
#endif
            simulator_traffic_selection = 0U;
            simulator_traffic_selected_sequence = 0U;
            current_screen = Screen::traffic;
            build_current_screen();
            return;
        }
#if defined(LILYSHARK_DEVICE)
        if(current_screen == Screen::spectrum) {
            if(spectrum_buffer == nullptr) return;
            if(app_settings.simulate_mode) {
                record_runtime_event(RuntimeEventSeverity::Warning,
                                     RuntimeEventType::Spectrum,
                                     "Spectrum requires live RF; turn off Simulate mode");
            } else if(radio_service.spectrumStatus().active()) {
                radio_service.cancelSpectrumSweep();
                record_runtime_event(RuntimeEventSeverity::Warning, RuntimeEventType::Spectrum,
                                     "Spectrum scan cancelled; restoring packet receive");
            } else if(survey_running) {
                record_runtime_event(RuntimeEventSeverity::Warning, RuntimeEventType::Spectrum,
                                     "Spectrum scan blocked while survey is running");
            } else if(!app_settings.spectrum_warning_acknowledged) {
                spectrum_confirmation_selection = spectrum_scan_mode == SpectrumScanMode::FastNarrow
                    ? 1U : 2U;
                (void)app_shell.open(ShellRoute::SpectrumConfirmation);
            } else {
                const SpectrumSweepRequest request = spectrum_request_for_profile(
                    radio_service.activeProfile(), spectrum_scan_mode);
                if(radio_service.startSpectrumSweep(request)) {
                    record_runtime_event(RuntimeEventSeverity::Info, RuntimeEventType::Spectrum,
                                         "Spectrum scan started; packet receive paused");
                } else {
                    record_runtime_event(RuntimeEventSeverity::Error, RuntimeEventType::Spectrum,
                                         "Spectrum scan could not start");
                }
            }
            build_current_screen();
        } else if(current_screen == Screen::traffic && select_current_frame_for_detail()) {
            packet_detail_tab = 0U;
            packet_detail_byte_offset = 0U;
            current_screen = Screen::packet_detail;
            build_current_screen();
        } else if(current_screen == Screen::nodes && select_current_node_for_detail()) {
            map_opened_node_detail = false;
            current_screen = Screen::node_detail;
            build_current_screen();
        } else if(current_screen == Screen::survey) {
            if(survey_running) {
                survey_running = false;
                survey_has_result = false;
                survey_elapsed_ms = 0U;
                survey_accumulator.reset();
                record_runtime_event(RuntimeEventSeverity::Warning,
                                     RuntimeEventType::Survey,
                                     "Field survey cancelled by operator");
            } else if(radio_service.spectrumStatus().active()) {
                record_runtime_event(RuntimeEventSeverity::Warning, RuntimeEventType::Survey,
                                     "Survey blocked while spectrum scan is running");
            } else if(!app_settings.simulate_mode && !radio_service.status().receiving) {
                record_runtime_event(RuntimeEventSeverity::Error, RuntimeEventType::Survey,
                                     "Survey unavailable while packet receive is offline");
            } else {
                survey_accumulator.reset();
                survey_running = true;
                survey_has_result = false;
                survey_elapsed_ms = 0U;
                survey_last_accounted_ms = millis();
                record_runtime_event(RuntimeEventSeverity::Info, RuntimeEventType::Survey,
                                     app_settings.simulate_mode
                                         ? "60-second simulated survey started"
                                         : "60-second field survey started");
            }
            build_current_screen();
        }
#else
        if(current_screen == Screen::spectrum) {
            if(simulator_spectrum_scanning) {
                const std::uint32_t elapsed = simulator_live_telemetry.elapsedMilliseconds() -
                                              simulator_spectrum_started_ms;
                const std::uint16_t total_points = simulator_spectrum_total_points();
                simulator_spectrum_partial_points = static_cast<std::uint16_t>(
                    (elapsed / 50U) > total_points ? total_points : elapsed / 50U);
                simulator_spectrum_scanning = false;
                simulator_spectrum_cancelled = true;
                simulator_live_telemetry.setCapturePaused(false);
            } else if(simulator_survey_running ||
                      simulator_live_telemetry.survey().running) {
                // A field survey measures received packets; the single SX1262
                // cannot simultaneously sweep and receive them.
            } else if(!app_settings.spectrum_warning_acknowledged) {
                spectrum_confirmation_selection = spectrum_scan_mode == SpectrumScanMode::FastNarrow
                    ? 1U : 2U;
                (void)app_shell.open(ShellRoute::SpectrumConfirmation);
            } else {
                simulator_spectrum_scanning = true;
                simulator_spectrum_started_ms = simulator_live_telemetry.elapsedMilliseconds();
                simulator_spectrum_partial_points = 0U;
                simulator_spectrum_cancelled = false;
                simulator_live_telemetry.setCapturePaused(true);
            }
            build_current_screen();
        } else if(current_screen == Screen::traffic) {
            if(select_simulator_packet_for_detail()) {
                packet_detail_tab = 0U;
                packet_detail_byte_offset = 0U;
                current_screen = Screen::packet_detail;
                build_current_screen();
            }
        } else if(current_screen == Screen::nodes) {
            (void)resolve_simulator_node_selection();
            const simulator::NodeSnapshot *selected_node =
                simulator_established_node(simulator_node_selection);
            if(selected_node != nullptr) {
                map_opened_node_detail = false;
                simulator_node_detail_id = selected_node->id;
                simulator_node_detail_selection_valid = true;
                current_screen = Screen::node_detail;
                build_current_screen();
            }
        } else if(current_screen == Screen::survey) {
            if(simulator_survey_running) {
                simulator_survey_running = false;
                (void)simulator_live_telemetry.setSurveyRunning(false);
            } else if(!simulator_spectrum_scanning) {
                simulator_survey_running = true;
                (void)simulator_live_telemetry.setSurveyRunning(true);
            }
            build_current_screen();
        }
#endif
        return;
    }
    if(key == LV_KEY_ESC || key == 0x08U) {
        if(current_screen == Screen::events && event_detail_open) {
            event_detail_open = false;
        } else if(current_screen == Screen::protocol_detail) current_screen = Screen::protocols;
        else if(current_screen == Screen::traffic_filter) current_screen = Screen::traffic;
        else if(current_screen == Screen::packet_detail) current_screen = Screen::traffic;
        else if(current_screen == Screen::node_detail) {
            current_screen = map_opened_node_detail ? Screen::map : Screen::nodes;
            if (map_opened_node_detail) field_tab = FieldTab::Map;
            map_opened_node_detail = false;
        }
        else {
            (void)app_shell.open(ShellRoute::Home);
            build_current_screen();
            return;
        }
        build_current_screen();
        return;
    }
    if(key == LV_KEY_DOWN || key == LV_KEY_UP) {
        const int direction = key == LV_KEY_DOWN ? 1 : -1;
        bool moved = false;
        if(current_screen == Screen::traffic_filter) {
            traffic_filter_selection = direction > 0
                ? (traffic_filter_selection + 1U) % 3U
                : (traffic_filter_selection == 0U ? 2U : traffic_filter_selection - 1U);
            moved = true;
        } else if(current_screen == Screen::protocols) {
            protocols_selection = direction > 0
                ? (protocols_selection + 1U) % protocol_health_labels.size()
                : (protocols_selection == 0U ? protocol_health_labels.size() - 1U
                                              : protocols_selection - 1U);
            moved = true;
        } else if(current_screen == Screen::protocol_detail) {
            protocols_selection = direction > 0
                ? (protocols_selection + 1U) % protocol_health_labels.size()
                : (protocols_selection == 0U ? protocol_health_labels.size() - 1U
                                              : protocols_selection - 1U);
            moved = true;
        } else if(current_screen == Screen::timeline) {
            timeline_filter_selection = direction > 0
                ? (timeline_filter_selection + 1U) % 5U
                : (timeline_filter_selection == 0U ? 4U : timeline_filter_selection - 1U);
            moved = true;
        } else if(current_screen == Screen::spectrum) {
            const SpectrumScanMode next = key == LV_KEY_UP
                ? SpectrumScanMode::FastNarrow : SpectrumScanMode::DeepBand;
            if (apply_spectrum_scan_mode(next)) moved = true;
        }
#if defined(LILYSHARK_DEVICE)
        else if(current_screen == Screen::traffic) moved = move_traffic_selection(direction);
        else if(current_screen == Screen::nodes) moved = move_node_selection(direction);
        else if(current_screen == Screen::packet_detail && packet_detail_tab == 3U) {
            const FrameRecord *record = find_live_frame(packet_detail_sequence);
            if(record != nullptr) {
                constexpr std::size_t bytes_per_page = 40U;
                const std::size_t page_count = record->raw.captured_length == 0U ? 1U :
                    (record->raw.captured_length + bytes_per_page - 1U) / bytes_per_page;
                const std::size_t current_page = packet_detail_byte_offset / bytes_per_page;
                const std::size_t next_page = direction > 0
                    ? (current_page + 1U < page_count ? current_page + 1U : current_page)
                    : (current_page == 0U ? 0U : current_page - 1U);
                if(next_page != current_page) {
                    packet_detail_byte_offset = next_page * bytes_per_page;
                    moved = true;
                }
            }
        } else if(current_screen == Screen::events) {
            constexpr std::size_t maximum_visible = kEventsVisible;
            const std::size_t maximum_offset = event_detail_open
                ? (runtime_event_history.empty() ? 0U : runtime_event_history.size() - 1U)
                : (runtime_event_history.size() > maximum_visible
                    ? runtime_event_history.size() - maximum_visible : 0U);
            const std::size_t next_offset = direction > 0
                ? (events_scroll_offset < maximum_offset ? events_scroll_offset + 1U
                                                         : events_scroll_offset)
                : (events_scroll_offset == 0U ? 0U : events_scroll_offset - 1U);
            if(next_offset != events_scroll_offset) {
                events_scroll_offset = next_offset;
                moved = true;
            }
        }
#else
        else if(current_screen == Screen::traffic) {
            moved = move_simulator_traffic_selection(direction);
        } else if(current_screen == Screen::nodes) {
            const std::size_t node_count = simulator_established_node_count();
            if(node_count == 0U) return;
            const std::size_t selected_index = resolve_simulator_node_selection();
            if(direction > 0) {
                simulator_node_selection = (selected_index + 1U) % node_count;
            } else {
                simulator_node_selection = selected_index == 0U
                    ? node_count - 1U : selected_index - 1U;
            }
            const simulator::NodeSnapshot *selected_node =
                simulator_established_node(simulator_node_selection);
            simulator_node_selected_id = selected_node == nullptr ? 0U : selected_node->id;
            simulator_node_selection_valid = selected_node != nullptr;
            sync_nodes_scroll(simulator_node_selection, node_count);
            moved = true;
        } else if(current_screen == Screen::packet_detail && packet_detail_tab == 3U) {
            constexpr std::size_t bytes_per_page = 40U;
            const std::size_t page_count = simulator_packet_detail_sample_valid
                ? (simulator_packet_detail_sample.captured_bytes + bytes_per_page - 1U) /
                    bytes_per_page
                : 1U;
            const std::size_t current_page = packet_detail_byte_offset / bytes_per_page;
            const std::size_t next_page = direction > 0
                ? (current_page + 1U < page_count ? current_page + 1U : current_page)
                : (current_page == 0U ? 0U : current_page - 1U);
            moved = next_page != current_page;
            packet_detail_byte_offset = next_page * bytes_per_page;
        } else if(current_screen == Screen::events) {
            const std::size_t event_count = simulator_live_telemetry.events().size;
            constexpr std::size_t maximum_visible = kEventsVisible;
            const std::size_t maximum_offset = event_detail_open
                ? (event_count == 0U ? 0U : event_count - 1U)
                : (event_count > maximum_visible ? event_count - maximum_visible : 0U);
            const std::size_t next_offset = direction > 0
                ? (events_scroll_offset < maximum_offset ? events_scroll_offset + 1U
                                                         : events_scroll_offset)
                : (events_scroll_offset == 0U ? 0U : events_scroll_offset - 1U);
            moved = next_offset != events_scroll_offset;
            events_scroll_offset = next_offset;
        }
#endif
        if(moved) build_current_screen();
        return;
    }
    if(current_screen == Screen::traffic_filter &&
       (key == LV_KEY_RIGHT || key == LV_KEY_NEXT ||
        key == LV_KEY_LEFT || key == LV_KEY_PREV)) {
        const bool next = key == LV_KEY_RIGHT || key == LV_KEY_NEXT;
        if(traffic_filter_selection == 0U) {
            traffic_filter.protocol = next
                ? nextTrafficProtocolPredicate(traffic_filter.protocol)
                : previousTrafficProtocolPredicate(traffic_filter.protocol);
        } else if(traffic_filter_selection == 1U) {
            traffic_filter.decode = next
                ? nextTrafficDecodePredicate(traffic_filter.decode)
                : previousTrafficDecodePredicate(traffic_filter.decode);
        } else {
            traffic_filter.crc = next
                ? nextTrafficCrcPredicate(traffic_filter.crc)
                : previousTrafficCrcPredicate(traffic_filter.crc);
        }
        build_current_screen();
        return;
    }
    if(current_screen == Screen::packet_detail &&
       (key == LV_KEY_RIGHT || key == LV_KEY_NEXT ||
        key == LV_KEY_LEFT || key == LV_KEY_PREV)) {
        const bool next = key == LV_KEY_RIGHT || key == LV_KEY_NEXT;
        packet_detail_tab = next
            ? (packet_detail_tab + 1U) % packet_detail_tabs.size()
            : (packet_detail_tab == 0U ? packet_detail_tabs.size() - 1U
                                        : packet_detail_tab - 1U);
        build_current_screen();
        return;
    }
    if(current_screen == Screen::protocol_detail &&
       (key == LV_KEY_RIGHT || key == LV_KEY_NEXT ||
        key == LV_KEY_LEFT || key == LV_KEY_PREV)) {
        const bool next = key == LV_KEY_RIGHT || key == LV_KEY_NEXT;
        protocols_selection = next
            ? (protocols_selection + 1U) % protocol_health_labels.size()
            : (protocols_selection == 0U ? protocol_health_labels.size() - 1U
                                          : protocols_selection - 1U);
        build_current_screen();
        return;
    }
    if(key == LV_KEY_RIGHT || key == LV_KEY_NEXT) {
        move_primary_screen(1);
        return;
    }
    if(key == LV_KEY_LEFT || key == LV_KEY_PREV) {
        move_primary_screen(-1);
        return;
    }

    return;
}

void handle_key(lv_event_t * event)
{
    handle_navigation_key(lv_event_get_key(event));
}

} // namespace
