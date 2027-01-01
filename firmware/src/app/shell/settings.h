#pragma once

// Settings and everything under it: storage, device status, display, help,
// about, and the two confirmations.

#include "../drawing.h"
#include "../layout.h"
#include "../radio_labels.h"
#include "../state.h"
#include "capture_status.h"
#include "channel_key_screens.h"
#include "channel_keys.h"
#include "home.h"
#include "onboarding.h"
#include "radio_profiles.h"

namespace {

void build_settings(lv_obj_t * parent)
{
    if(channel_keys_open) {
        build_channel_keys(parent);
        return;
    }
#if defined(LILYSHARK_DEVICE)
    add_status_bar(parent, "SETTINGS");
#else
    add_simulator_live_status_bar(parent, "SETTINGS");
#endif
    constexpr std::array<const char *, 7> labels = {{
        "RADIO PROFILE", "CAPTURE", "DEVICE", "DISPLAY",
        "HELP", "ABOUT", "RUN SETUP",
    }};
    const std::size_t selected = static_cast<std::size_t>(app_shell.settingsSelection());
    for(std::size_t index = 0; index < labels.size(); ++index) {
        const char *value = "";
        if(index == 0) value = home_profile_tag(shell_active_profile());
#if defined(LILYSHARK_DEVICE)
        else if(index == 1) value = capture_summary_value();
        else if(index == 2) value = app_settings.simulate_mode ? "SIM" :
                                    (radio_service.status().receiving ? "READY" : "CHECK");
#else
        else if(index == 1) value = capture_summary_value();
        else if(index == 2) value = "READY";
#endif
        else if(index == 3) value = "INPUT";
        else if(index == 4) value = "KEYS";
        else if(index == 5) value = "INFO";
        else if(index == 6) value = "RESET";
        const lv_coord_t y = kSettingsFirstY + static_cast<lv_coord_t>(index) * kSettingsRowH;
        if (selected == index) {
            theme::rect(parent, 0, y, 320, kSettingsRowH, lv_color_hex(0x0C1A18));
            theme::rect(parent, 0, y, 3, kSettingsRowH, theme::pink());
        }
        put_label(parent, labels[index], 10, y + 8,
                  selected == index ? theme::pink() : theme::text(), &font_pixel_6x8);
        if (value[0] != '\0') {
            lv_obj_t * value_label = theme::label(parent, value,
                selected == index ? theme::lime() : theme::text_muted(), &font_mono_10);
            lv_obj_align_to(value_label, parent, LV_ALIGN_TOP_RIGHT, -8, y + 8);
        }
        theme::rule_line(parent, 6, y + kSettingsRowH - 1, 308, 1, theme::grid());
    }
    draw_back_strip(parent);
    // The seven rows above run to the BACK strip, so the way into the channel
    // keys is a chip beside it rather than an eighth row. It carries the count
    // so the menu says how many keys the deck is holding without opening.
    char chip[24]{};
    if(channel_keys.empty()) {
        std::snprintf(chip, sizeof(chip), "CHANNEL KEYS");
    } else {
        std::snprintf(chip, sizeof(chip), "CHANNEL KEYS %u",
                      static_cast<unsigned>(channel_keys.size()));
    }
    draw_outline_rect(parent, kChannelKeyChipX, kEventBackY, kChannelKeyChipW, kEventBackH,
                      theme::pink());
    const lv_coord_t chip_width = static_cast<lv_coord_t>(std::strlen(chip) * 6);
    put_label(parent, chip, kChannelKeyChipX + (kChannelKeyChipW - chip_width) / 2,
              kEventBackY + 5, theme::pink(), &font_pixel_6x8);
}

void build_storage(lv_obj_t * parent)
{
    add_gear_status(parent, "CAPTURE");
#if defined(LILYSHARK_DEVICE)
    // "I/O ERROR" stood for a full card, a write-protected card, a card
    // pulled out of the slot, and a folder the card refused -- four different
    // things to go and do about it, one label. The status now names which.
    const char *sd_value = sd_io_error
        ? lilyshark::captureStorageStatusLabel(capture_storage_status)
        : (sd_mounted ? "READY" : "NO CARD");
    const char *native_value = app_settings.simulate_mode
        ? (native_capture_recording ? "SIM RECORDING" : "OFF")
        : (native_capture_recording ? "RECORDING" : "OFF");
    const bool pcap_limit = last_pcap_result == PcapWriteResult::InvalidBandwidth;
    const char *pcap_value = app_settings.simulate_mode
        ? (pcap_recording ? "SKIPS SIM" : "OFF") :
                             (pcap_limit ? "UNSUPPORTED BW" :
                              (pcap_recording ? "RECORDING" : "OFF"));
    const lv_color_t native_color = native_capture_recording ? theme::lime() : theme::amber();
#else
    const char *sd_value = "READY";
    const char *native_value = app_settings.capture_enabled ? "RECORDING" : "OFF";
    const char *pcap_value = app_settings.capture_enabled ? "RECORDING" : "OFF";
    const lv_color_t native_color = app_settings.capture_enabled
        ? theme::lime() : theme::amber();
#endif
    const bool capture_active = capture_data_recording();
    const bool capture_open = capture_session_active();
#if defined(LILYSHARK_DEVICE)
    const char *mode_value = app_settings.simulate_mode
        ? (native_capture_recording ? "SYNTHETIC" :
           (app_settings.capture_enabled ? "RETRY NEEDED" : "OFF")) :
                             (capture_active ? "RECORDING" :
                             (capture_open ? "NOT RECORDING" :
                              (app_settings.capture_enabled ? "RETRY NEEDED" : "OFF")));
#else
    const char *mode_value = capture_active ? "RECORDING" :
                             (capture_open ? "NOT RECORDING" :
                              (app_settings.capture_enabled ? "RETRY NEEDED" : "OFF"));
#endif
    struct Row { const char *label; const char *value; lv_color_t color; bool selected; };
    const std::array<Row, 4> rows = {{
        {"CAPTURE MODE", mode_value,
         capture_active ? theme::lime() :
         (app_settings.capture_enabled ? theme::amber() : theme::text_muted()), true},
        {"MICROSD", sd_value, std::strcmp(sd_value, "READY") == 0 ? theme::lime() : theme::amber()},
        {"LILYSHARK CAPTURE", native_value, native_color, false},
        {"WIRESHARK PCAP", pcap_value,
         std::strcmp(pcap_value, "RECORDING") == 0 ? theme::lime() : theme::amber(), false},
    }};
    for(std::size_t index = 0; index < rows.size(); ++index) {
        add_pixel_list_row(parent,
                           kSettingsFirstY + static_cast<lv_coord_t>(index) * kSettingsRowH,
                           kSettingsRowH, rows[index].label, rows[index].value,
                           rows[index].selected, rows[index].color);
    }
#if defined(LILYSHARK_DEVICE)
    put_label(parent, "LSCAP", 8, 148, theme::pink(), &font_pixel_6x8);
    put_label(parent, native_capture_recording && native_capture_path[0]
                  ? native_capture_path : "NO ACTIVE LILYSHARK FILE",
              51, 148, theme::text(), &font_pixel_6x8);
    put_label(parent, "PCAP", 8, 164, theme::pink(), &font_pixel_6x8);
    put_label(parent, app_settings.simulate_mode
                  ? (pcap_recording ? "HEADER ONLY - SYNTHETIC FRAMES EXCLUDED"
                                    : "NO ACTIVE WIRESHARK FILE")
                  : (pcap_recording && pcap_path[0]
                         ? pcap_path : "NO ACTIVE WIRESHARK FILE"),
              51, 164, theme::text(), &font_pixel_6x8);
#else
    // The simulator has no card slot and writes no capture file, and this
    // screen used to print "/LILYSHARK/CAPTURE-0001.LSCAP" anyway -- an
    // invented filename, in the build a person is most likely to be looking
    // at, for a file that does not exist. The writer itself IS exercised on
    // this build: run the simulator with --capture-test DIR and it puts real
    // frames through the real encoder into a real file.
    put_label(parent, app_settings.capture_enabled
                          ? "LSCAP  SIMULATED - NO FILE ON THIS BUILD"
                          : "LSCAP  NO ACTIVE FILE",
              8, 148, theme::text(), &font_pixel_6x8);
    put_label(parent, app_settings.capture_enabled
                          ? "PCAP   SIMULATED - NO FILE ON THIS BUILD"
                          : "PCAP   NO ACTIVE FILE",
              8, 164, theme::text(), &font_pixel_6x8);
#endif
    const char *capture_note = "LSCAP KEEPS FULL RF METADATA AT EVERY BANDWIDTH.";
    lv_color_t note_color = theme::text_muted();
    if(app_settings.simulate_mode) {
#if defined(LILYSHARK_DEVICE)
        capture_note = native_capture_recording
            ? "LSCAP MARKS SIMULATION; PCAP REMAINS OTA-ONLY."
            : (app_settings.capture_enabled
                   ? "LSCAP UNAVAILABLE; PCAP CANNOT STORE SIMULATION."
                   : "CAPTURE IS OFF; ANALYSIS STAYS IN MEMORY.");
#else
        capture_note = app_settings.capture_enabled
            ? "LSCAP MARKS SIMULATION; PCAP REMAINS OTA-ONLY."
            : "CAPTURE IS OFF; ANALYSIS STAYS IN MEMORY.";
#endif
    }
#if defined(LILYSHARK_DEVICE)
    // Frames that no capture file received outrank every standing note on
    // this line, simulate mode included. A count of missing evidence is the
    // one thing the .lscap on the card cannot tell anybody later: it ends at
    // a record boundary and reads back as a complete capture of a quiet band.
    char unwritten_note[56]{};
    if(capture_unwritten.total() != 0U) {
        std::snprintf(unwritten_note, sizeof(unwritten_note), "%u FRAMES NOT WRITTEN - %s",
                      static_cast<unsigned>(capture_unwritten.total()),
                      lilyshark::captureStorageStatusLabel(capture_storage_status));
        capture_note = unwritten_note;
        note_color = theme::fault();
    }
#endif
    put_label(parent, capture_note, 8, 183, note_color, &font_pixel_6x8);
#if defined(LILYSHARK_DEVICE)
    draw_back_strip(parent, capture_settings_save_failed ? "SAVE FAILED" : "SCREENSHOT");
#else
    draw_back_strip(parent, capture_settings_save_failed ? "SAVE FAILED" : nullptr);
#endif
}

void build_device_status(lv_obj_t * parent)
{
    add_gear_status(parent, "DEVICE");
    struct Row { const char *label; const char *value; lv_color_t color; };
#if defined(LILYSHARK_DEVICE)
    const HardwareStatusSnapshot &hardware = hardware_status.snapshot();
    const RadioStatus &radio = radio_service.status();
    char uptime[24]{};
    std::snprintf(uptime, sizeof(uptime), "%luS", static_cast<unsigned long>(millis() / 1000U));
    const bool touch_ready = touch_input_ready();
    const char *input_state = keyboard_ready
        ? (touch_ready ? "KB / BALL / TOUCH" : "KB / BALL")
        : (touch_ready ? "BALL / TOUCH" : "BALL ONLY");
    const std::array<Row, 7> rows = {{
        {"SX1262", app_settings.simulate_mode ? "PAUSED / SIM" :
                    (radio.receiving ? "LISTENING" :
                     (radio.initialized ? "RECOVERING" : "OFFLINE")),
         app_settings.simulate_mode ? theme::amber() :
             (radio.receiving ? theme::lime() : theme::fault())},
        {"MICROSD", sd_io_error
                        ? lilyshark::captureStorageStatusLabel(capture_storage_status)
                        : (sd_mounted ? "READY" : "NOT FOUND"),
         sd_mounted && !sd_io_error ? theme::lime() : theme::amber()},
        {"PSRAM SPECTRUM", spectrum_buffer != nullptr ? "READY" : "UNAVAILABLE",
         spectrum_buffer != nullptr ? theme::lime() : theme::amber()},
        {"INPUT", input_state, keyboard_ready ? theme::lime() : theme::amber()},
        {"GPS", hardware.gps_label, hardware.gps.state == GpsState::Fix ? theme::lime() : theme::text_muted()},
        {"BATTERY", hardware.battery_label, theme::text()},
        {"UPTIME", uptime, theme::text()},
    }};
#else
    const std::array<Row, 7> rows = {{
        {"SX1262", "LISTENING", theme::lime()}, {"MICROSD", "READY", theme::lime()},
        {"PSRAM SPECTRUM", "READY", theme::lime()}, {"TOUCH", "READY", theme::lime()},
        {"GPS", app_settings.gps_enabled ? "SIMULATED FIX" : "GPS OFF",
         app_settings.gps_enabled ? theme::lime() : theme::text_muted()},
        {"BATTERY", "BAT 100%", theme::text()},
        {"UPTIME", "142S", theme::text()},
    }};
#endif
    for(std::size_t index = 0; index < rows.size(); ++index) {
        add_pixel_list_row(parent,
                           kSettingsFirstY + static_cast<lv_coord_t>(index) * kSettingsRowH,
                           kSettingsRowH, rows[index].label, rows[index].value, false,
                           rows[index].color);
    }
    draw_back_strip(parent);
}

void build_display_input(lv_obj_t * parent)
{
    add_gear_status(parent, "DISPLAY");
    char display_value[16]{};
    char keyboard_value[16]{};
    std::snprintf(display_value, sizeof(display_value), "%u / 16", app_settings.display_brightness);
    std::snprintf(keyboard_value, sizeof(keyboard_value), "%u / 255", app_settings.keyboard_brightness);
#if defined(LILYSHARK_DEVICE)
    const bool touch_ready = touch_input_ready();
    const char *touch_value = touch_ready ? "READY" :
                              (touch_service.present() ? "I2C ERROR" : "NOT FOUND");
    const char *input_value = keyboard_ready
        ? (touch_ready ? "KB / BALL / TOUCH" : "KB / BALL")
        : (touch_ready ? "BALL / TOUCH" : "BALL ONLY");
#else
    const char *touch_value = "READY";
    const char *input_value = "KB / BALL / TOUCH";
#endif
    add_pixel_list_row(parent, kSettingsFirstY, kSettingsRowH, "BRIGHTNESS",
                       display_value, display_input_selection == 0, theme::cyan());
    add_pixel_list_row(parent, kSettingsFirstY + kSettingsRowH, kSettingsRowH, "KEY LIGHT",
                       keyboard_value, display_input_selection == 1, theme::cyan());
    add_pixel_list_row(parent, kSettingsFirstY + kSettingsRowH * 2, kSettingsRowH, "GPS",
                       app_settings.gps_enabled ? "ENABLED" : "OFF",
                       display_input_selection == 2,
                       app_settings.gps_enabled ? theme::lime() : theme::text_muted());
    add_pixel_list_row(parent, kSettingsFirstY + kSettingsRowH * 3, kSettingsRowH, "STARTUP",
                       app_settings.resume_last_view ? "LAST VIEW" : "HOME",
                       display_input_selection == 3, theme::cyan());
    add_pixel_list_row(parent, kSettingsFirstY + kSettingsRowH * 4, kSettingsRowH, "SIMULATE",
                       app_settings.simulate_mode ? "SYNTHETIC" : "OFF",
                       display_input_selection == 4,
                       app_settings.simulate_mode ? theme::amber() : theme::text_muted());
    // Off says what off means: nothing about where this deck is goes on the
    // air. On says how coarse it is, because "on" alone reads as "exact".
    add_pixel_list_row(parent, kSettingsFirstY + kSettingsRowH * 5, kSettingsRowH,
                       "SHARE POSITION",
                       app_settings.share_position ? "ON  ~3 KM" : "NOT SENT",
                       display_input_selection == kDisplayRowSharePosition,
                       app_settings.share_position ? theme::amber() : theme::text_muted());
    add_pixel_list_row(parent, kSettingsFirstY + kSettingsRowH * 6, kSettingsRowH, "INPUTS",
                       input_value, display_input_selection == kDisplayRowInputs,
                       std::strcmp(touch_value, "READY") == 0 &&
                           std::strstr(input_value, "KB") != nullptr
                           ? theme::lime() : theme::amber());
    draw_back_strip(parent, display_settings_save_failed
                               ? "SAVE FAILED - VALUE RESTORED" : nullptr);
}

void build_help(lv_obj_t * parent)
{
    add_gear_status(parent, "HELP");
#if defined(LILYSHARK_DEVICE)
    constexpr const char *screenshot_help = "SCREENSHOT";
#else
    constexpr const char *screenshot_help = "SCREENSHOT";
#endif
    constexpr std::array<std::array<const char *, 2>, 3> nav = {{
        {{"BALL L / R", "CHANGE VIEW"}},
        {{"BALL U / D", "SELECT"}},
        {{"BALL PRESS", "OPEN"}},
    }};
    // Two columns, because one could not hold the keys that matter. C opens
    // Chat -- one of the two things this device exists to do -- and was not
    // listed at all; nor were Settings, the map controls, or the timeline
    // filters. Buttons no longer carry their shortcut, so this is where a
    // reader comes to find one, and a gap here is the whole cost of that.
    constexpr std::array<std::array<const char *, 2>, 10> keys = {{
        {{"BACKSPACE", "BACK"}},
        {{"C / E", "CHAT/MESSAGES"}},
        {{"M OR 0", "HOME"}},
        {{"W", "WATCH"}},
        {{"1-7", "LIVE VIEWS"}},
        {{"9 / T", "PROTO / TIME"}},
        {{"8 / P", "SETUP/PROFILE"}},
        {{"+ -", "MAP ZOOM"}},
        {{"I D G", "MAP LAYER"}},
        {{"S", screenshot_help}},
    }};
    put_label(parent, "NAV", 8, 26, theme::pink(), &font_pixel_6x8);
    for (std::size_t index = 0; index < nav.size(); ++index) {
        const lv_coord_t y = 38 + static_cast<lv_coord_t>(index) * 18;
        put_label(parent, nav[index][0], 8, y, theme::text(), &font_pixel_6x8);
        lv_obj_t *value = theme::label(parent, nav[index][1], theme::cyan(), &font_mono_10);
        lv_obj_align_to(value, parent, LV_ALIGN_TOP_RIGHT, -8, y);
    }
    put_label(parent, "KEYS", 8, 96, theme::pink(), &font_pixel_6x8);
    for (std::size_t index = 0; index < keys.size(); ++index) {
        const lv_coord_t column = static_cast<lv_coord_t>(index / 5U);
        const lv_coord_t row = static_cast<lv_coord_t>(index % 5U);
        const lv_coord_t x = 8 + column * 158;
        const lv_coord_t y = 110 + row * 17;
        put_label(parent, keys[index][0], x, y, theme::text(), &font_pixel_6x8);
        put_clipped_label(parent, keys[index][1], x + 68, y, 84, theme::cyan(),
                          &font_pixel_6x8);
    }
    put_label(parent, "? OPENS THIS SCREEN FROM ANYWHERE.", 8, 190,
              theme::text_muted(), &font_pixel_6x8);
    draw_back_strip(parent, "ABOUT");
}

void build_about(lv_obj_t * parent)
{
    add_gear_status(parent, "ABOUT");
    // 156 wide keeps the wordmark's 264x128 aspect, so it occupies 75 rows
    // from 28 and its descender reaches about row 100. The tagline used to sit
    // at exactly 100 and the shark's fin ran straight through DIAGNOSTICS.
    add_scaled_wordmark(parent, 82, 28, 156);
    put_centered_label(parent, "LORA FIELD DIAGNOSTICS", 106, theme::pink(),
                       &font_pixel_6x8);
    put_centered_label(parent, "FOR THE T-DECK", 118, theme::text_muted(),
                       &font_pixel_6x8);
    put_label(parent, "FIRMWARE", 34, 136, theme::pink(), &font_pixel_6x8);
    put_label(parent, firmware_version, 112, 136, theme::text(), &font_mono_10);
    put_label(parent, "PROTOCOLS", 34, 152, theme::pink(), &font_pixel_6x8);
    put_label(parent, "MESH / MCORE / RNS / LXMF", 112, 152,
              theme::cyan(), &font_mono_10);
    put_label(parent, "LICENSE", 34, 168, theme::pink(), &font_pixel_6x8);
    put_label(parent, "GPL-3.0", 112, 168, theme::text(), &font_mono_10);
    put_centered_label(parent, "github.com/maxmoneycash/lilyshark", 188,
                       theme::pink(), &font_mono_10);
    draw_back_strip(parent, "HELP");
}

void build_spectrum_confirmation(lv_obj_t * parent)
{
    add_setup_header(parent, "SPECTRUM", "FIRST USE");
    put_centered_label(parent, "PACKET CAPTURE PAUSES", 30,
                       theme::amber(), &font_pixel_6x8);
    put_centered_label(parent, "DURING A SCAN", 42,
                       theme::amber(), &font_pixel_6x8);
    put_centered_label(parent, "THE SX1262 CHANGES RADIO MODE WHILE SWEEPING.", 58,
                       theme::text(), &font_pixel_6x8);
    put_centered_label(parent, "LILYSHARK RESTORES YOUR ACTIVE PROFILE AND RX", 72,
                       theme::text_muted(), &font_pixel_6x8);
    put_centered_label(parent, "BEFORE REPORTING COMPLETION, CANCEL, OR FAILURE.", 86,
                       theme::text_muted(), &font_pixel_6x8);
    constexpr std::array<std::array<const char *, 2>, 3> choices = {{
        {{"CANCEL", "KEEP RECEIVING"}},
        {{"FAST NARROW", "11 BINS / ACTIVE CHANNEL"}},
        {{"DEEP BAND", "REGIONAL / HIGH DETAIL"}},
    }};
    for(std::size_t index = 0; index < choices.size(); ++index) {
        add_pixel_list_row(parent, 119 + static_cast<lv_coord_t>(index) * 27, 27,
                           choices[index][0], choices[index][1],
                           spectrum_confirmation_selection == index,
                           index == 0U ? theme::text_muted() : theme::amber());
    }
    add_action_strip(parent, "BACK  CANCEL", "ENTER  CONFIRM",
                     spectrum_confirmation_selection == 0U ? theme::cyan() : theme::amber());
}

void build_reset_confirmation(lv_obj_t * parent)
{
    add_setup_header(parent, "RESET", "SETUP");
    put_centered_label(parent, "RUN FIRST-TIME SETUP AGAIN?", 36,
                       theme::amber(), &font_pixel_6x8);
    put_centered_label(parent, "SAVED RADIO PROFILE AND CAPTURE FILES REMAIN.", 56,
                       theme::text(), &font_pixel_6x8);
    put_centered_label(parent,
                       reset_save_failed ? "SETTINGS SAVE FAILED - NOTHING WAS RESET"
                                         : "DISPLAY AND INPUT PREFERENCES RESET.",
                       74, reset_save_failed ? theme::fault() : theme::text_muted(),
                       &font_pixel_6x8);
    constexpr std::array<const char *, 2> choices = {{"NO  KEEP SETTINGS", "YES  RUN SETUP"}};
    for(std::size_t index = 0; index < choices.size(); ++index) {
        add_pixel_list_row(parent, 100 + static_cast<lv_coord_t>(index) * 32, 32,
                           choices[index], "", reset_confirmation_yes == (index == 1),
                           index == 1 ? theme::fault() : theme::text());
    }
    add_action_strip(parent, "BACK  CANCEL",
                     reset_save_failed ? "ENTER  RETRY" : "ENTER  CONFIRM",
                     reset_confirmation_yes ? theme::fault() : theme::cyan());
}

void build_shell_screen(lv_obj_t * parent)
{
    switch(app_shell.route()) {
        case ShellRoute::Splash: build_splash(parent); break;
        case ShellRoute::OnboardingWelcome: build_onboarding_welcome(parent); break;
        case ShellRoute::OnboardingCapabilities: build_onboarding_capabilities(parent); break;
        case ShellRoute::OnboardingNetwork: build_onboarding_network(parent); break;
        case ShellRoute::OnboardingProfile: build_onboarding_profile(parent); break;
        case ShellRoute::OnboardingControls: build_onboarding_controls(parent); break;
        case ShellRoute::OnboardingReadiness: build_onboarding_readiness(parent); break;
        case ShellRoute::Home: build_home(parent); break;
        case ShellRoute::RadioProfiles: build_radio_profiles(parent); break;
        case ShellRoute::Settings: build_settings(parent); break;
        case ShellRoute::Storage: build_storage(parent); break;
        case ShellRoute::DeviceStatus: build_device_status(parent); break;
        case ShellRoute::DisplayInput: build_display_input(parent); break;
        case ShellRoute::Help: build_help(parent); break;
        case ShellRoute::About: build_about(parent); break;
        case ShellRoute::SpectrumConfirmation: build_spectrum_confirmation(parent); break;
        case ShellRoute::ResetConfirmation: build_reset_confirmation(parent); break;
        case ShellRoute::Analyzer:
        case ShellRoute::Count: break;
    }
}

} // namespace
