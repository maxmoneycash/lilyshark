#pragma once

// First run: the splash and the setup steps.

#include "../drawing.h"
#include "../radio_labels.h"
#include "../state.h"
#include "capture_status.h"

namespace {

std::size_t onboarding_profile_count() noexcept
{
    switch(onboarding_network_selection) {
        case 0: return 1;
        case 1: return 2;
        case 2: return 2;
        default: return builtinProfileCount();
    }
}

std::size_t onboarding_profile_index(std::size_t selection) noexcept
{
    constexpr std::array<std::size_t, 1> meshtastic = {{0}};
    constexpr std::array<std::size_t, 2> meshcore = {{1, 2}};
    constexpr std::array<std::size_t, 2> reticulum = {{4, 3}};
    switch(onboarding_network_selection) {
        case 0: return meshtastic[selection % meshtastic.size()];
        case 1: return meshcore[selection % meshcore.size()];
        case 2: return reticulum[selection % reticulum.size()];
        default: {
            const std::size_t count = builtinProfileCount();
            return count == 0U ? 0U : selection % count;
        }
    }
}

void build_splash(lv_obj_t * parent)
{
    add_wordmark(parent, 28, 42);
    put_centered_label(parent, "LORA FIELD DIAGNOSTICS", 176, theme::pink(),
                       &font_pixel_6x8);
    put_centered_label(parent, startup_services_complete ? "READY" : "STARTING HARDWARE",
                       194, startup_services_complete ? theme::lime() : theme::text_muted(),
                       &font_pixel_6x8);
    put_centered_label(parent, firmware_version, 214, theme::text_muted(), &font_mono_10);
}

void build_onboarding_welcome(lv_obj_t * parent)
{
    add_setup_header(parent, "FIRST RUN", "1 / 6");
    add_scaled_wordmark(parent, 70, 29, 180);
    put_centered_label(parent, "LORA FIELD DIAGNOSTICS", 122, theme::pink(),
                       &font_pixel_6x8);
    put_centered_label(parent, "INSPECT PACKETS, SPECTRUM, NODES, ROUTES,", 146,
                       theme::text_muted(), &font_pixel_6x8);
    put_centered_label(parent, "AIRTIME, AND CAPTURE FILES ON ONE T-DECK.", 162,
                       theme::text_muted(), &font_pixel_6x8);
    add_action_strip(parent, "?  CONTROLS", "ENTER  CONTINUE");
}

void build_onboarding_capabilities(lv_obj_t * parent)
{
    add_setup_header(parent, "CAPABILITIES", "2 / 6");
    put_label(parent, "A FIELD INSTRUMENT WITH RADIO, MAP, AND CHAT", 8, 28,
              theme::text_muted(), &font_pixel_6x8);
    struct CapabilityRow {
        const char *label;
        const char *value;
        lv_color_t color;
    };
    const std::array<CapabilityRow, 4> rows = {{
        {"PACKETS", "PROTOCOL / ROUTE / RAW BYTES", theme::lime()},
        {"RADIO", "SPECTRUM / SNR / AIRTIME", theme::cyan()},
        {"FIELD", "NODES / MAP / CHAT", theme::pink()},
        {"CAPTURE", "LSCAP / WIRESHARK PCAP", theme::amber()},
    }};
    for(std::size_t index = 0; index < rows.size(); ++index) {
        const lv_coord_t y = 48 + static_cast<lv_coord_t>(index) * 36;
        theme::rect(parent, 6, y, 308, 31, theme::surface());
        theme::rect(parent, 6, y, 3, 31, rows[index].color);
        put_label(parent, rows[index].label, 15, y + 10, rows[index].color,
                  &font_pixel_6x8);
        put_label(parent, rows[index].value, 91, y + 10, theme::text(), &font_mono_10);
    }
    put_centered_label(parent, "ONE T-DECK IS ENOUGH TO INSPECT NEARBY TRAFFIC.", 190,
                       theme::text_muted(), &font_pixel_6x8);
    add_action_strip(parent, "BACK", "ENTER  CONTINUE");
}

void build_onboarding_network(lv_obj_t * parent)
{
    add_setup_header(parent, "NETWORK", "3 / 6");
    put_label(parent, "WHAT WILL YOU INSPECT FIRST?", 8, 30, theme::text_muted(),
              &font_pixel_6x8);
    constexpr std::array<const char *, 4> choices = {{
        "MESHTASTIC", "MESHCORE", "RETICULUM / RNODE", "BROWSE ALL PRESETS",
    }};
    for(std::size_t index = 0; index < choices.size(); ++index) {
        add_pixel_list_row(parent, 48 + static_cast<lv_coord_t>(index) * 36, 36,
                           choices[index], index < 3 ? "DECODER READY" : "ALL PRESETS",
                           index == onboarding_network_selection,
                           index < 3 ? theme::lime() : theme::text_muted());
    }
    add_action_strip(parent, "BACK", "ENTER  SELECT");
}

void build_onboarding_profile(lv_obj_t * parent)
{
    add_setup_header(parent, "PROFILE", "4 / 6");
    const std::size_t count = onboarding_profile_count();
    const std::size_t profile_index = onboarding_profile_index(onboarding_profile_selection);
    const RadioProfile &profile = builtinProfiles()[profile_index];
    char line[64]{};
    put_centered_label(parent, shell_protocol_name(profile.protocol_hint), 28,
                       theme::pink(), &font_pixel_6x8);
    put_centered_label(parent, home_profile_tag(profile), 42, theme::text(),
                       &font_pixel_6x8);
    std::snprintf(line, sizeof(line), "%.3f",
                  static_cast<double>(profile.center_frequency_hz) / 1000000.0);
    put_centered_label(parent, line, 56, theme::cyan(), &font_pixel_18x24);
    put_centered_label(parent, "MHZ", 82, theme::text_muted(), &font_pixel_6x8);
    theme::rect(parent, 6, 98, 308, 40, theme::surface());
    theme::rect(parent, 6, 98, 3, 40, theme::pink());
    struct ProfileMetric {
        const char *label;
        const char *value;
    };
    char bw[12]{};
    char sf[8]{};
    char cr[8]{};
    char sync[8]{};
    std::snprintf(bw, sizeof(bw), "%uK",
                  static_cast<unsigned>(profile.bandwidth_hz / 1000U));
    std::snprintf(sf, sizeof(sf), "%u", profile.spreading_factor);
    std::snprintf(cr, sizeof(cr), "4/%u", profile.coding_rate_denominator);
    std::snprintf(sync, sizeof(sync), "%04X", profile.sync_word);
    const std::array<ProfileMetric, 4> metrics = {{
        {"BW", bw}, {"SF", sf}, {"CR", cr}, {"SYNC", sync},
    }};
    for (std::size_t index = 0; index < metrics.size(); ++index) {
        const lv_coord_t x = 18 + static_cast<lv_coord_t>(index) * 76;
        put_label(parent, metrics[index].label, x, 104, theme::pink(), &font_pixel_6x8);
        put_label(parent, metrics[index].value, x, 118, theme::text(), &font_mono_10);
    }
    std::snprintf(line, sizeof(line), "PRESET %lu OF %lu   UP / DOWN",
                  static_cast<unsigned long>(onboarding_profile_selection + 1U),
                  static_cast<unsigned long>(count));
    put_centered_label(parent, line, 148, theme::text_muted(), &font_pixel_6x8);
    const bool profile_failed = std::strstr(shell_notice, "FAILED") != nullptr;
    if(profile_failed) {
        put_centered_label(parent, shell_notice, 168, theme::fault(), &font_pixel_6x8);
        put_centered_label(parent, "CHOOSE AGAIN OR ENTER TO RETRY", 182,
                           theme::text_muted(), &font_pixel_6x8);
    } else {
        put_centered_label(parent, "MATCH THE NEARBY NETWORK", 168,
                           theme::text_muted(), &font_pixel_6x8);
        put_centered_label(parent, "AND THE RADIO RULES WHERE YOU OPERATE", 182,
                           theme::text_muted(), &font_pixel_6x8);
    }
    add_action_strip(parent, "BACK", profile_failed ? "ENTER  RETRY" : "ENTER  APPLY",
                     profile_failed ? theme::fault() : theme::cyan());
}

void build_onboarding_controls(lv_obj_t * parent)
{
    add_setup_header(parent, "CONTROLS", "5 / 6");
    put_centered_label(parent, "TRACKBALL", 31, theme::pink(), &font_pixel_6x8);
    constexpr std::array<std::array<const char *, 2>, 4> rows = {{
        {{"LEFT / RIGHT", "CHANGE LIVE VIEW"}},
        {{"UP / DOWN", "SELECT / SCROLL"}},
        {{"PRESS", "OPEN / RUN TOOL"}},
        {{"BACKSPACE", "BACK / CANCEL"}},
    }};
    for(std::size_t index = 0; index < rows.size(); ++index) {
        const lv_coord_t y = 51 + static_cast<lv_coord_t>(index) * 25;
        put_label(parent, rows[index][0], 14, y, theme::text(), &font_pixel_6x8);
        lv_obj_t *value = theme::label(parent, rows[index][1], theme::cyan(), &font_mono_10);
        lv_obj_align_to(value, parent, LV_ALIGN_TOP_RIGHT, -14, y);
        theme::rule_line(parent, 10, y + 19, 300, 1, theme::grid());
    }
    put_label(parent, "M", 16, 158, theme::lime(), &font_pixel_6x8);
    put_label(parent, "HOME", 38, 159, theme::text_muted(), &font_pixel_6x8);
    put_label(parent, "P", 91, 158, theme::lime(), &font_pixel_6x8);
    put_label(parent, "PROFILE", 113, 159, theme::text_muted(), &font_pixel_6x8);
    put_label(parent, "S", 185, 158, theme::lime(), &font_pixel_6x8);
#if defined(LILYSHARK_DEVICE)
    put_label(parent, "SCREENSHOT", 207, 159, theme::text_muted(), &font_pixel_6x8);
#else
    put_label(parent, "DEVICE SHOT", 207, 159, theme::text_muted(), &font_pixel_6x8);
#endif
    put_centered_label(parent, "CAPTURE CONTINUES WHILE YOU INSPECT THE UI.", 187,
                       theme::text_muted(), &font_pixel_6x8);
    add_action_strip(parent, "BACK", "ENTER  DEVICE CHECK");
}

void build_onboarding_readiness(lv_obj_t * parent)
{
    add_setup_header(parent, "CHECK", "6 / 6");
    const RadioProfile &profile = shell_active_profile();
    struct StatusRow { const char *label; const char *value; lv_color_t color; };
#if defined(LILYSHARK_DEVICE)
    const RadioStatus &radio = radio_service.status();
    const HardwareStatusSnapshot &hardware = hardware_status.snapshot();
    const bool touch_ready = touch_input_ready();
    const char *input_state = keyboard_ready
        ? (touch_ready ? "KB / BALL / TOUCH" : "KB / BALL")
        : (touch_ready ? "BALL / TOUCH" : "BALL ONLY");
    const char *sd_state = sd_io_error ? "I/O ERROR" : (sd_mounted ? "READY" : "NO CARD");
    const char *gps_state = hardware.gps.state == GpsState::Fix ? "FIX" :
                            (hardware.gps.state == GpsState::Searching ? "SEARCHING" : "OPTIONAL / N/A");
    const char *radio_state = app_settings.simulate_mode ? "SIMULATED" :
                              (radio.receiving ? "LISTENING" :
                               (radio.initialized ? "RECOVERING" : "OFFLINE"));
    const char *capture_state = capture_summary_value();
    const std::array<StatusRow, 6> rows = {{
        {"PROFILE", home_profile_tag(profile), theme::cyan()},
        {"INPUT", input_state, keyboard_ready ? theme::lime() : theme::amber()},
        {"MICROSD", sd_state, sd_mounted && !sd_io_error ? theme::lime() : theme::amber()},
        {"GPS", gps_state, hardware.gps.state == GpsState::Fix ? theme::lime() : theme::text_muted()},
        {"RADIO", radio_state, app_settings.simulate_mode ? theme::amber() :
                                (radio.receiving ? theme::lime() : theme::fault())},
        {"CAPTURE", capture_state, capture_summary_color()},
    }};
#else
    const std::array<StatusRow, 6> rows = {{
        {"PROFILE", home_profile_tag(profile), theme::cyan()},
        {"INPUT", "KB / BALL / TOUCH", theme::lime()},
        {"MICROSD", "READY", theme::lime()},
        {"GPS", app_settings.gps_enabled ? "SIMULATED FIX" : "OFF",
         app_settings.gps_enabled ? theme::lime() : theme::text_muted()},
        {"RADIO", "LISTENING", theme::lime()},
        {"CAPTURE", "RECORDING", theme::lime()},
    }};
#endif
    for(std::size_t index = 0; index < rows.size(); ++index) {
        const lv_coord_t y = 28 + static_cast<lv_coord_t>(index) * 27;
        put_label(parent, rows[index].label, 8, y + 6, theme::pink(), &font_pixel_6x8);
        lv_obj_t * value = theme::label(parent, rows[index].value, rows[index].color,
                                        &font_mono_10);
        lv_obj_align_to(value, parent, LV_ALIGN_TOP_RIGHT, -8, y + 4);
        theme::rule_line(parent, 6, y + 21, 308, 1, theme::grid());
    }
    put_centered_label(parent,
                       onboarding_save_failed
                           ? "SETTINGS SAVE FAILED - ENTER TO RETRY"
                           : "OPTIONAL HARDWARE CAN STAY UNAVAILABLE.",
                       190, onboarding_save_failed ? theme::fault() : theme::text_muted(),
                       &font_pixel_6x8);
    add_action_strip(parent, "BACK",
                     onboarding_save_failed ? "ENTER  RETRY SAVE"
                                            : "ENTER  START LILYSHARK",
                     onboarding_save_failed ? theme::fault() : theme::cyan());
}

} // namespace
