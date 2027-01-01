#pragma once

// Moving between screens, and the keys the shell's screens take.

#include "../chat/state.h"
#include "../current_screen.h"
#include "../device/ingest.h"
#include "../device/link_output.h"
#include "../device/profiles.h"
#include "../device/storage.h"
#include "../event_log.h"
#include "../layout.h"
#include "../shell/capture_status.h"
#include "../shell/channel_keys.h"
#include "../shell/onboarding.h"
#include "../simulator/traffic.h"
#include "../spectrum_plot.h"
#include "../state.h"

namespace {

constexpr std::array<Screen, 9> primary_screens = {{
    Screen::traffic,
    Screen::spectrum,
    Screen::nodes,
    Screen::map,
    Screen::survey,
    Screen::utilization,
    Screen::events,
    Screen::protocols,
    Screen::timeline,
}};

void remember_primary_screen(Screen screen) noexcept
{
    for(std::size_t index = 0; index < primary_screens.size(); ++index) {
        if(primary_screens[index] != screen) continue;
        app_settings.last_primary_diagnostic_index = static_cast<std::uint8_t>(index);
#if defined(LILYSHARK_DEVICE)
        if(app_settings.resume_last_view && !write_app_settings()) {
            record_runtime_event(RuntimeEventSeverity::Error, RuntimeEventType::System,
                                 "Last-view preference could not be saved");
        }
#endif
        return;
    }
}

Screen primary_context(Screen screen) noexcept
{
    if(screen == Screen::traffic_filter) return Screen::traffic;
    if(screen == Screen::packet_detail) return Screen::traffic;
    if(screen == Screen::node_detail) return Screen::nodes;
    if(screen == Screen::protocol_detail) return Screen::protocols;
    return screen;
}

void move_primary_screen(int direction) noexcept
{
    const Screen context = primary_context(current_screen);
    std::size_t current_index = 0;
    for(std::size_t index = 0; index < primary_screens.size(); ++index) {
        if(primary_screens[index] == context) {
            current_index = index;
            break;
        }
    }
    if((direction < 0 && context == primary_screens.front()) ||
       (direction > 0 && context == primary_screens.back())) {
        (void)app_shell.open(ShellRoute::Home);
        build_current_screen();
        return;
    }
    if(direction > 0) {
        current_index = (current_index + 1) % primary_screens.size();
    } else {
        current_index = current_index == 0 ? primary_screens.size() - 1 : current_index - 1;
    }
    current_screen = primary_screens[current_index];
    if(current_screen == Screen::events) {
        events_scroll_offset = 0U;
        event_detail_open = false;
    }
    remember_primary_screen(current_screen);
    build_current_screen();
#if defined(LILYSHARK_DEVICE)
    Serial.printf("Lilyshark view: %s\n", screen_names[static_cast<std::size_t>(current_screen)]);
#else
    std::fprintf(stderr, "Lilyshark view: %s\n",
                 screen_names[static_cast<std::size_t>(current_screen)]);
#endif
}

bool apply_shell_profile(std::size_t profile_index) noexcept
{
    const std::size_t count = builtinProfileCount();
    if(count == 0U) return false;
    profile_index %= count;
#if defined(LILYSHARK_DEVICE)
    return apply_builtin_profile(profile_index);
#else
    simulator_active_profile_index = profile_index;
    simulator_live_telemetry.setActiveRfProfile(
        simulator_rf_profile_for_profile(builtinProfiles()[profile_index]));
    std::snprintf(shell_notice, sizeof(shell_notice), "LISTENING / %s",
                  builtinProfiles()[profile_index].name);
    return true;
#endif
}

void open_field_tab(FieldTab tab) noexcept
{
    field_tab = tab;
    chat_open = tab == FieldTab::Chat;
    switch (tab) {
    case FieldTab::Lily:
        (void)app_shell.open(ShellRoute::Home);
        break;
    case FieldTab::Nodes:
        current_screen = Screen::nodes;
        app_shell.closeToAnalyzer();
        break;
    case FieldTab::Map:
        current_screen = Screen::map;
        app_shell.closeToAnalyzer();
        break;
    case FieldTab::Chat:
        app_shell.closeToAnalyzer();
        break;
    case FieldTab::Radio:
        current_screen = Screen::traffic;
        app_shell.closeToAnalyzer();
        remember_primary_screen(current_screen);
        break;
    case FieldTab::Count:
        break;
    }
    build_current_screen();
}

bool field_nav_tap(std::uint16_t x, std::uint16_t y) noexcept
{
    if (y < static_cast<std::uint16_t>(theme::nav_top)) return false;
    const std::size_t index = static_cast<std::size_t>(x / theme::tab_width);
    if (index >= static_cast<std::size_t>(FieldTab::Count)) return false;
    open_field_tab(static_cast<FieldTab>(index));
    return true;
}

void finish_first_run() noexcept
{
    app_settings.onboarding_version = kAppSettingsOnboardingVersion;
    app_settings.onboarding_complete = true;
#if defined(LILYSHARK_DEVICE)
    if(!write_app_settings()) {
        Serial.println("Lilyshark onboarding state was not saved");
        record_runtime_event(RuntimeEventSeverity::Error, RuntimeEventType::System,
                             "First-run settings could not be saved");
        onboarding_complete = false;
        onboarding_save_failed = true;
        build_current_screen();
        return;
    }
#endif
    onboarding_complete = true;
    onboarding_save_failed = false;
#if defined(LILYSHARK_DEVICE)
    announce_local_mesh_identity();
#endif
    (void)app_shell.advanceOnboarding();
    build_current_screen();
}

bool handle_shell_navigation_key(std::uint32_t key)
{
    const ShellRoute route = app_shell.route();
    if(route == ShellRoute::Analyzer) return false;

    if(key == LV_KEY_ESC || key == 0x08U) {
        if(isOnboardingRoute(route)) {
            if(app_shell.retreatOnboarding()) build_current_screen();
            return true;
        }
        if(route == ShellRoute::SpectrumConfirmation) spectrum_confirmation_selection = 0U;
        if(route == ShellRoute::ResetConfirmation) {
            reset_confirmation_yes = false;
            reset_save_failed = false;
        }
        if(route == ShellRoute::DisplayInput) display_settings_save_failed = false;
        if(route == ShellRoute::Storage) capture_settings_save_failed = false;
        if(app_shell.goBack()) {
            build_current_screen();
        } else if(route != ShellRoute::Splash) {
            app_shell.closeToAnalyzer();
            build_current_screen();
        }
        return true;
    }

    if(key == LV_KEY_ENTER || key == '\r') {
        switch(route) {
            case ShellRoute::Splash:
                if(startup_services_complete) {
                    app_shell.finishSplash(onboarding_complete);
                    build_current_screen();
                }
                break;
            case ShellRoute::OnboardingWelcome:
                (void)app_shell.advanceOnboarding();
                build_current_screen();
                break;
            case ShellRoute::OnboardingCapabilities:
                (void)app_shell.advanceOnboarding();
                build_current_screen();
                break;
            case ShellRoute::OnboardingNetwork:
                onboarding_profile_selection = 0;
                shell_notice[0] = '\0';
                (void)app_shell.advanceOnboarding();
                build_current_screen();
                break;
            case ShellRoute::OnboardingProfile: {
                const std::size_t profile_index =
                    onboarding_profile_index(onboarding_profile_selection);
                if(apply_shell_profile(profile_index) &&
                   std::strstr(shell_notice, "FAILED") == nullptr) {
                    onboarding_save_failed = false;
                    (void)app_shell.advanceOnboarding();
                }
                build_current_screen();
                break;
            }
            case ShellRoute::OnboardingControls:
                (void)app_shell.advanceOnboarding();
                build_current_screen();
                break;
            case ShellRoute::OnboardingReadiness:
                finish_first_run();
                break;
            case ShellRoute::Home:
                (void)app_shell.open(ShellRoute::Settings);
                build_current_screen();
                break;
            case ShellRoute::RadioProfiles:
                apply_shell_profile(app_shell.profileSelection());
                build_current_screen();
                break;
            case ShellRoute::Settings:
            {
                const ShellRoute destination = routeForSettingsItem(app_shell.settingsSelection());
                if(destination == ShellRoute::RadioProfiles) {
#if defined(LILYSHARK_DEVICE)
                    app_shell.setProfileSelection(active_profile_index, builtinProfileCount());
#else
                    app_shell.setProfileSelection(simulator_active_profile_index,
                                                  builtinProfileCount());
#endif
                    shell_notice[0] = '\0';
                } else if(destination == ShellRoute::ResetConfirmation) {
                    reset_confirmation_yes = false;
                    reset_save_failed = false;
                } else if(destination == ShellRoute::DisplayInput) {
                    display_settings_save_failed = false;
                } else if(destination == ShellRoute::Storage) {
                    capture_settings_save_failed = false;
                }
                (void)app_shell.open(destination);
                build_current_screen();
                break;
            }
            case ShellRoute::DeviceStatus:
#if defined(LILYSHARK_DEVICE)
                if(!app_settings.simulate_mode && !radio_service.status().receiving) {
                    radio_service.setProfile(radio_service.activeProfile());
                    update_live_radio_label();
                }
#endif
                build_current_screen();
                break;
            case ShellRoute::SpectrumConfirmation: {
                if(spectrum_confirmation_selection == 0U) {
                    (void)app_shell.goBack();
                    build_current_screen();
                    break;
                }
                spectrum_scan_mode = spectrum_confirmation_selection == 1U
                    ? SpectrumScanMode::FastNarrow : SpectrumScanMode::DeepBand;
                app_settings.spectrum_warning_acknowledged = true;
#if defined(LILYSHARK_DEVICE)
                if(!write_app_settings()) {
                    app_settings.spectrum_warning_acknowledged = false;
                    record_runtime_event(RuntimeEventSeverity::Warning, RuntimeEventType::System,
                                         "Spectrum notice acknowledgement was not saved");
                }
#endif
                (void)app_shell.goBack();
                spectrum_confirmation_selection = spectrum_scan_mode == SpectrumScanMode::FastNarrow
                    ? 1U : 2U;
#if defined(LILYSHARK_DEVICE)
                if(app_settings.simulate_mode) {
                    record_runtime_event(RuntimeEventSeverity::Warning,
                                         RuntimeEventType::Spectrum,
                                         "Spectrum requires live RF; turn off Simulate mode");
                } else if(survey_running) {
                    record_runtime_event(RuntimeEventSeverity::Warning,
                                         RuntimeEventType::Spectrum,
                                         "Spectrum scan blocked while survey is running");
                } else if(spectrum_buffer != nullptr) {
                    const SpectrumSweepRequest request =
                        spectrum_request_for_profile(radio_service.activeProfile(),
                                                     spectrum_scan_mode);
                    if(radio_service.startSpectrumSweep(request)) {
                        record_runtime_event(RuntimeEventSeverity::Info,
                                             RuntimeEventType::Spectrum,
                                             "Spectrum scan started; packet receive paused");
                    } else {
                        record_runtime_event(RuntimeEventSeverity::Error,
                                             RuntimeEventType::Spectrum,
                                             "Spectrum scan could not start");
                    }
                }
#else
                if(!simulator_survey_running && !simulator_live_telemetry.survey().running) {
                    simulator_spectrum_scanning = true;
                    simulator_spectrum_started_ms = simulator_live_telemetry.elapsedMilliseconds();
                    simulator_spectrum_partial_points = 0U;
                    simulator_spectrum_cancelled = false;
                    simulator_live_telemetry.setCapturePaused(true);
                }
#endif
                build_current_screen();
                break;
            }
            case ShellRoute::ResetConfirmation:
                if(reset_confirmation_yes) {
                    const AppSettings previous = app_settings;
                    app_settings = defaultAppSettings();
#if defined(LILYSHARK_DEVICE)
                    if(!write_app_settings()) {
                        app_settings = previous;
                        reset_save_failed = true;
                        record_runtime_event(RuntimeEventSeverity::Error, RuntimeEventType::System,
                                             "Setup reset was not saved; settings unchanged");
                        build_current_screen();
                        break;
                    }
#endif
                    onboarding_complete = false;
                    onboarding_save_failed = false;
                    reset_save_failed = false;
                    // A deck being handed back or reset is a deck that must
                    // stop holding somebody else's channel secrets.
                    reset_channel_keys();
#if defined(LILYSHARK_DEVICE)
                    reset_identity_watch();
                    set_backlight(app_settings.display_brightness);
                    keyboard_ready = set_keyboard_brightness(app_settings.keyboard_brightness);
                    hardware_status.begin(app_settings.gps_enabled);
                    if(previous.simulate_mode) {
                        apply_simulate_mode_runtime(false);
                    } else if(!capture_session_active()) {
                        (void)start_capture_session();
                    }
                    record_runtime_event(RuntimeEventSeverity::Info, RuntimeEventType::System,
                                         "First-run setup preferences reset");
#endif
                    reset_confirmation_yes = false;
                    app_shell.beginOnboarding();
                } else {
                    (void)app_shell.goBack();
                }
                build_current_screen();
                break;
            case ShellRoute::Storage:
#if defined(LILYSHARK_DEVICE)
            {
                if(app_settings.simulate_mode && app_settings.capture_enabled &&
                   !native_capture_recording) {
                    stop_capture_session();
                    const bool restarted = start_capture_session();
                    capture_settings_save_failed = false;
                    record_runtime_event(restarted && native_capture_recording
                                             ? RuntimeEventSeverity::Success
                                             : RuntimeEventSeverity::Error,
                                         RuntimeEventType::Capture,
                                         restarted && native_capture_recording
                                             ? "Synthetic LSCAP capture restarted"
                                             : "Synthetic LSCAP capture could not restart");
                    build_current_screen();
                    break;
                }
                const AppSettings previous = app_settings;
                const bool was_active = app_settings.simulate_mode
                    ? native_capture_recording : capture_session_active();
                if(was_active) {
                    stop_capture_session();
                    app_settings.capture_enabled = false;
                } else {
                    app_settings.capture_enabled = true;
                    (void)start_capture_session();
                }
                if(!write_app_settings()) {
                    app_settings = previous;
                    bool runtime_restored = true;
                    if(previous.capture_enabled && !capture_session_active()) {
                        runtime_restored = start_capture_session();
                    } else if(!previous.capture_enabled && capture_session_active()) {
                        stop_capture_session();
                    }
                    capture_settings_save_failed = true;
                    record_runtime_event(RuntimeEventSeverity::Error, RuntimeEventType::System,
                                         runtime_restored
                                             ? "Capture setting was not saved; prior state restored"
                                             : "Capture setting save and session restart both failed");
                } else {
                    capture_settings_save_failed = false;
                    if(was_active) {
                        record_runtime_event(RuntimeEventSeverity::Warning,
                                             RuntimeEventType::Capture,
                                             "Capture stopped by operator");
                    }
                }
            }
#else
                app_settings.capture_enabled = !app_settings.capture_enabled;
                capture_settings_save_failed = false;
#endif
                build_current_screen();
                break;
            case ShellRoute::DisplayInput:
            case ShellRoute::Help:
            case ShellRoute::About:
            case ShellRoute::Analyzer:
            case ShellRoute::Count:
                break;
        }
        return true;
    }

    if(key == LV_KEY_DOWN || key == LV_KEY_UP) {
        const bool next = key == LV_KEY_DOWN;
        switch(route) {
            case ShellRoute::OnboardingNetwork:
                onboarding_network_selection = next
                    ? (onboarding_network_selection + 1U) % 4U
                    : (onboarding_network_selection == 0U ? 3U : onboarding_network_selection - 1U);
                break;
            case ShellRoute::OnboardingProfile: {
                const std::size_t count = onboarding_profile_count();
                onboarding_profile_selection = next
                    ? (onboarding_profile_selection + 1U) % count
                    : (onboarding_profile_selection == 0U ? count - 1U
                                                          : onboarding_profile_selection - 1U);
                shell_notice[0] = '\0';
                break;
            }
            case ShellRoute::Home:
                break;
            case ShellRoute::RadioProfiles:
                app_shell.moveProfileSelection(next ? SelectionMove::Next : SelectionMove::Previous,
                                               builtinProfileCount());
                shell_notice[0] = '\0';
                break;
            case ShellRoute::Settings:
                app_shell.moveSettingsSelection(next ? SelectionMove::Next : SelectionMove::Previous);
                break;
            case ShellRoute::DisplayInput:
                display_input_selection = next
                    ? (display_input_selection + 1U) % kDisplayInputRows
                    : (display_input_selection + (kDisplayInputRows - 1U)) % kDisplayInputRows;
                break;
            case ShellRoute::SpectrumConfirmation:
                spectrum_confirmation_selection = next
                    ? (spectrum_confirmation_selection + 1U) % 3U
                    : (spectrum_confirmation_selection + 2U) % 3U;
                break;
            case ShellRoute::ResetConfirmation:
                reset_confirmation_yes = !reset_confirmation_yes;
                break;
            default:
                return true;
        }
        build_current_screen();
        return true;
    }

    if(key == LV_KEY_RIGHT || key == LV_KEY_NEXT || key == LV_KEY_LEFT || key == LV_KEY_PREV) {
        const bool next = key == LV_KEY_RIGHT || key == LV_KEY_NEXT;
        if(route == ShellRoute::Home) {
            const int step = next ? 1 : -1;
            const int raw = static_cast<int>(field_tab) + step;
            const int wrapped = (raw + static_cast<int>(FieldTab::Count)) %
                                static_cast<int>(FieldTab::Count);
            open_field_tab(static_cast<FieldTab>(wrapped));
            return true;
        } else if(route == ShellRoute::Settings) {
            // Right is the way onto the channel key page the CHANNEL KEYS chip
            // names; left is how the trackball comes back off it.
            if(next) open_channel_keys();
            return true;
        } else if(route == ShellRoute::OnboardingProfile) {
            const std::size_t count = onboarding_profile_count();
            onboarding_profile_selection = next
                ? (onboarding_profile_selection + 1U) % count
                : (onboarding_profile_selection == 0U ? count - 1U
                                                      : onboarding_profile_selection - 1U);
            shell_notice[0] = '\0';
        } else if(route == ShellRoute::DisplayInput) {
            if(display_input_selection >= kDisplayRowInputs) {
                return true;
            }
#if defined(LILYSHARK_DEVICE)
            const AppSettings previous = app_settings;
#endif
            const int direction = next ? 1 : -1;
            if(display_input_selection == 0U) {
                int value = static_cast<int>(app_settings.display_brightness) + direction;
                if(value < 1) value = 16;
                if(value > 16) value = 1;
                app_settings.display_brightness = static_cast<std::uint8_t>(value);
#if defined(LILYSHARK_DEVICE)
                set_backlight(app_settings.display_brightness);
#endif
            } else if(display_input_selection == 1U) {
                int value = static_cast<int>(app_settings.keyboard_brightness) + direction * 16;
                if(value < 0) value = 255;
                if(value > 255) value = 0;
                app_settings.keyboard_brightness = static_cast<std::uint8_t>(value);
#if defined(LILYSHARK_DEVICE)
                keyboard_ready = set_keyboard_brightness(app_settings.keyboard_brightness);
#endif
            } else if(display_input_selection == 2U) {
                app_settings.gps_enabled = !app_settings.gps_enabled;
#if defined(LILYSHARK_DEVICE)
                hardware_status.begin(app_settings.gps_enabled);
                update_live_hardware_labels();
#endif
            } else if(display_input_selection == 3U) {
                app_settings.resume_last_view = !app_settings.resume_last_view;
            } else if(display_input_selection == kDisplayRowSharePosition) {
                app_settings.share_position = !app_settings.share_position;
            } else {
                app_settings.simulate_mode = !app_settings.simulate_mode;
            }
#if defined(LILYSHARK_DEVICE)
            if(!write_app_settings()) {
                app_settings = previous;
                if(display_input_selection == 0U) {
                    set_backlight(app_settings.display_brightness);
                } else if(display_input_selection == 1U) {
                    keyboard_ready = set_keyboard_brightness(app_settings.keyboard_brightness);
                } else if(display_input_selection == 2U) {
                    hardware_status.begin(app_settings.gps_enabled);
                    update_live_hardware_labels();
                }
                display_settings_save_failed = true;
                record_runtime_event(RuntimeEventSeverity::Error, RuntimeEventType::System,
                                     "Display or input setting was not saved; value restored");
            } else {
                display_settings_save_failed = false;
                if(display_input_selection == 2U) {
                    record_runtime_event(RuntimeEventSeverity::Info, RuntimeEventType::Hardware,
                                         app_settings.gps_enabled ? "Optional GPS polling enabled"
                                                                  : "Optional GPS polling disabled");
                } else if(display_input_selection == 3U) {
                    record_runtime_event(RuntimeEventSeverity::Info, RuntimeEventType::System,
                                         app_settings.resume_last_view
                                             ? "Startup will resume the last live view"
                                             : "Startup will open Home");
                } else if(display_input_selection == kDisplayRowSharePosition) {
                    record_runtime_event(RuntimeEventSeverity::Warning, RuntimeEventType::System,
                                         app_settings.share_position
                                             ? "Position sharing ON - 13-bit cell centre, hourly at most"
                                             : "Position sharing off - no position will be sent");
                } else if(display_input_selection == kDisplayRowSimulate) {
                    apply_simulate_mode_runtime(app_settings.simulate_mode);
                    record_runtime_event(RuntimeEventSeverity::Warning, RuntimeEventType::System,
                                         app_settings.simulate_mode
                                             ? "Simulate mode ON - live RF ignored; frames are synthetic"
                                             : "Simulate mode off - showing radio traffic only");
                }
            }
#else
            display_settings_save_failed = false;
#endif
        } else if(route == ShellRoute::Help && next) {
            (void)app_shell.open(ShellRoute::About);
        } else if(route == ShellRoute::About && !next) {
            (void)app_shell.goBack();
        } else {
            return true;
        }
        build_current_screen();
        return true;
    }

    return true;
}

} // namespace
