#pragma once

// Drives the simulator through every screen and checks where it lands.

#if !defined(LILYSHARK_DEVICE)

#include "../chat/log.h"
#include "../chat/state.h"
#include "../chat/threads.h"
#include "../current_screen.h"
#include "../drawing.h"
#include "../input/keys.h"
#include "../input/navigation.h"
#include "../input/touch.h"
#include "../layout.h"
#include "../map/plot.h"
#include "../map/tiles.h"
#include "../screens/protocols.h"
#include "../screens/watch.h"
#include "../shell/channel_keys.h"
#include "../spectrum_plot.h"
#include "../state.h"
#include "traffic.h"

namespace {

bool expect_simulator_state(bool condition, const char *step) noexcept
{
    if(condition) return true;
    std::fprintf(stderr, "Simulator interaction failed: %s\n", step);
    return false;
}

bool run_simulator_interaction_test() noexcept
{
    app_shell = AppShell{};
    app_settings = defaultAppSettings();
    onboarding_complete = false;
    onboarding_save_failed = false;
    onboarding_network_selection = 0U;
    onboarding_profile_selection = 0U;
    display_input_selection = 0U;
    reset_confirmation_yes = false;
    shell_notice[0] = '\0';
    simulator_active_profile_index = 0U;
    current_screen = Screen::traffic;
    simulator_traffic_selection = 5;
    simulator_traffic_selected_sequence = 0U;
    simulator_packet_detail_selection = 5;
    simulator_packet_detail_sample_valid = false;
    simulator_node_selection = 2;
    simulator_node_selected_id = 0U;
    simulator_node_selection_valid = false;
    simulator_node_detail_id = 0U;
    simulator_node_detail_selection_valid = false;
    map_zoom = kMapZoomDefault;
    map_satellite = true;
    map_chart = false;
    map_opened_node_detail = false;
    nodes_scroll_offset = 0;
    simulator_spectrum_scanning = false;
    simulator_survey_running = false;
    simulator_live_telemetry.reset();
    traffic_filter = TrafficFilter{};
    traffic_filter_selection = 0U;
    focus_simulator_inspector_packet();
    protocols_selection = 0U;
    timeline_filter_selection = 0U;
    build_current_screen();

    if(!expect_simulator_state(app_shell.route() == ShellRoute::Splash,
                               "a fresh launch must begin on the logo splash")) return false;
    handle_navigation_key(LV_KEY_ENTER);
    if(!expect_simulator_state(app_shell.route() == ShellRoute::OnboardingWelcome,
                               "the splash must enter first-run setup")) return false;
    handle_navigation_key('?');
    if(!expect_simulator_state(app_shell.route() == ShellRoute::Help,
                               "first-run Controls hint must open Help")) return false;
    handle_navigation_key('1');
    handle_navigation_key('M');
    handle_navigation_key('P');
    if(!expect_simulator_state(app_shell.route() == ShellRoute::Help,
                               "Help must not bypass unfinished onboarding")) return false;
    handle_navigation_key(0x08U);
    if(!expect_simulator_state(app_shell.route() == ShellRoute::OnboardingWelcome,
                               "Help Back must restore first-run setup")) return false;
    handle_navigation_key(LV_KEY_ENTER);
    if(!expect_simulator_state(app_shell.route() == ShellRoute::OnboardingCapabilities,
                               "setup must explain Lilyshark's diagnostic capabilities")) return false;
    handle_touch_tap(20U, 220U);
    if(!expect_simulator_state(app_shell.route() == ShellRoute::OnboardingWelcome,
                               "the onboarding BACK action must retreat instead of advancing")) {
        return false;
    }
    handle_navigation_key(LV_KEY_ENTER);
    handle_navigation_key(LV_KEY_ENTER);
    if(!expect_simulator_state(app_shell.route() == ShellRoute::OnboardingNetwork,
                               "capabilities must lead to the network choice")) return false;
    handle_navigation_key(LV_KEY_DOWN);
    if(!expect_simulator_state(onboarding_network_selection == 1U,
                               "network selection must move to MeshCore")) return false;
    handle_navigation_key(LV_KEY_ENTER);
    if(!expect_simulator_state(app_shell.route() == ShellRoute::OnboardingProfile,
                               "network choice must open profile selection")) return false;
    handle_navigation_key(LV_KEY_RIGHT);
    if(!expect_simulator_state(onboarding_profile_selection == 1U,
                               "profile selection must expose every matching preset")) return false;
    handle_navigation_key(LV_KEY_ENTER);
    if(!expect_simulator_state(app_shell.route() == ShellRoute::OnboardingControls &&
                               simulator_active_profile_index == 2U,
                               "applying setup must teach the field controls")) return false;
    handle_navigation_key(0x08U);
    if(!expect_simulator_state(app_shell.route() == ShellRoute::OnboardingProfile,
                               "Back from controls must return to the profile step")) return false;
    handle_navigation_key(LV_KEY_ENTER);
    handle_navigation_key(LV_KEY_ENTER);
    if(!expect_simulator_state(app_shell.route() == ShellRoute::OnboardingReadiness,
                               "controls must lead to the hardware readiness check")) return false;
    handle_navigation_key(LV_KEY_ENTER);
    if(!expect_simulator_state(app_shell.route() == ShellRoute::Home &&
                               onboarding_complete && app_settings.onboarding_complete,
                               "finishing setup must persist the completed state and open Home")) return false;

    handle_touch_tap(200U, 228U);
    if(!expect_simulator_state(chat_open,
                               "Home nav tap on CHAT must open Chat")) return false;
    handle_navigation_key(LV_KEY_ESC);
    handle_navigation_key('2');
    if(!expect_simulator_state(app_shell.route() == ShellRoute::Analyzer &&
                               current_screen == Screen::spectrum,
                               "direct key 2 must open Spectrum")) return false;
    handle_navigation_key('M');
    if(!expect_simulator_state(app_shell.route() == ShellRoute::Home,
                               "M must return any diagnostic to Home")) return false;
    // Every outlined chip on Home must do something. The call sign was drawn
    // in the same pink box as SET and HELP and was inert.
    // Already on Home here: M toggles, so pressing it again would leave.
    if(!expect_simulator_state(app_shell.route() == ShellRoute::Home,
                               "the Home chip test must start on Home")) return false;
    handle_touch_tap(static_cast<std::uint16_t>(kHomeIdX + 4),
                     static_cast<std::uint16_t>(kHomeIdY + 4));
    if(!expect_simulator_state(app_shell.route() == ShellRoute::DeviceStatus,
                               "the Home call-sign chip must open Device Status")) return false;
    handle_navigation_key('M');
    handle_touch_tap(static_cast<std::uint16_t>(kHomeHelpX + 4),
                     static_cast<std::uint16_t>(kHomeHelpY + 4));
    if(!expect_simulator_state(app_shell.route() == ShellRoute::Help,
                               "the Home HELP chip must open Help")) return false;
    handle_navigation_key('M');
    handle_touch_tap(static_cast<std::uint16_t>(kHomeGearX + 4),
                     static_cast<std::uint16_t>(kHomeGearY + 4));
    if(!expect_simulator_state(app_shell.route() == ShellRoute::Settings,
                               "the Home SET chip must open Settings")) return false;
    handle_navigation_key('M');

    handle_navigation_key('8');
    if(!expect_simulator_state(app_shell.route() == ShellRoute::Settings,
                               "8 must open Settings")) return false;
    handle_touch_tap(24U, 58U);
    if(!expect_simulator_state(app_shell.route() == ShellRoute::Storage,
                               "Settings touch hit testing must open Capture & Storage")) return false;
    const bool capture_was_enabled = app_settings.capture_enabled;
    handle_touch_tap(24U, 100U);
    if(!expect_simulator_state(app_shell.route() == ShellRoute::Storage &&
                               app_settings.capture_enabled == capture_was_enabled,
                               "tapping Storage information must not toggle capture")) return false;
    handle_navigation_key(LV_KEY_ENTER);
    if(!expect_simulator_state(app_settings.capture_enabled != capture_was_enabled,
                               "Capture & Storage must expose an explicit recording toggle")) return false;
    handle_navigation_key(LV_KEY_ENTER);
    handle_navigation_key(0x08U);
    if(!expect_simulator_state(app_shell.route() == ShellRoute::Settings,
                               "Back must return from a Settings detail")) return false;

    handle_navigation_key('P');
    if(!expect_simulator_state(app_shell.route() == ShellRoute::RadioProfiles &&
                               app_shell.profileSelection() == simulator_active_profile_index,
                               "P must open Radio Profiles focused on the active preset")) return false;
    handle_navigation_key(LV_KEY_DOWN);
    const std::size_t chosen_profile = app_shell.profileSelection();
    handle_navigation_key(LV_KEY_ENTER);
    const RadioProfile &chosen_radio_profile = builtinProfiles()[chosen_profile];
    if(!expect_simulator_state(simulator_active_profile_index == chosen_profile &&
                               simulator_live_telemetry.activeProtocol() ==
                                   simulator_protocol_for_profile(chosen_radio_profile) &&
                               simulator_live_telemetry.activeRfProfile().center_frequency_hz ==
                                   chosen_radio_profile.center_frequency_hz &&
                               simulator_live_telemetry.activeRfProfile().bandwidth_hz ==
                                   chosen_radio_profile.bandwidth_hz &&
                               std::strstr(shell_notice, "LISTENING") != nullptr,
                               "applying a profile must update the active radio and telemetry context")) return false;
    handle_navigation_key(0x08U);

    app_shell.setSettingsSelection(static_cast<std::size_t>(SettingsItem::RadioProfiles));
    handle_navigation_key(LV_KEY_ENTER);
    if(!expect_simulator_state(app_shell.route() == ShellRoute::RadioProfiles &&
                               app_shell.profileSelection() == simulator_active_profile_index,
                               "Settings must open Radio Profiles on the active preset")) return false;
    handle_navigation_key(0x08U);

    handle_navigation_key('?');
    if(!expect_simulator_state(app_shell.route() == ShellRoute::Help,
                               "? must open Help")) return false;
    handle_navigation_key(LV_KEY_RIGHT);
    if(!expect_simulator_state(app_shell.route() == ShellRoute::About,
                               "Help must link to About")) return false;
    handle_navigation_key(LV_KEY_LEFT);
    if(!expect_simulator_state(app_shell.route() == ShellRoute::Help,
                               "About must link back to Help")) return false;
    handle_navigation_key(0x08U);
    if(!expect_simulator_state(app_shell.route() == ShellRoute::Settings,
                               "Help Back must restore its caller")) return false;

    app_shell.setSettingsSelection(static_cast<std::size_t>(SettingsItem::DisplayInput));
    handle_navigation_key(LV_KEY_ENTER);
    const std::uint8_t original_display_brightness = app_settings.display_brightness;
    handle_navigation_key(LV_KEY_RIGHT);
    if(!expect_simulator_state(app_shell.route() == ShellRoute::DisplayInput &&
                               app_settings.display_brightness != original_display_brightness,
                               "Display settings must adjust the selected brightness")) return false;
    const bool gps_was_enabled = app_settings.gps_enabled;
    handle_navigation_key(LV_KEY_DOWN);
    handle_navigation_key(LV_KEY_DOWN);
    handle_navigation_key(LV_KEY_RIGHT);
    if(!expect_simulator_state(display_input_selection == 2U &&
                               app_settings.gps_enabled != gps_was_enabled,
                               "Display & Input must expose the optional GPS toggle")) return false;
    handle_navigation_key(LV_KEY_DOWN);
    handle_navigation_key(LV_KEY_RIGHT);
    if(!expect_simulator_state(display_input_selection == 3U &&
                               app_settings.resume_last_view,
                               "Display & Input must expose startup-view behavior")) return false;
    handle_navigation_key(LV_KEY_DOWN);
    handle_navigation_key(LV_KEY_DOWN);
    if(!expect_simulator_state(display_input_selection == kDisplayRowSharePosition &&
                               !app_settings.share_position,
                               "Display & Input must offer SHARE POSITION, off by default")) {
        return false;
    }
    handle_navigation_key(LV_KEY_RIGHT);
    if(!expect_simulator_state(app_settings.share_position,
                               "SHARE POSITION must toggle on")) return false;
    handle_navigation_key(LV_KEY_LEFT);
    if(!expect_simulator_state(!app_settings.share_position,
                               "SHARE POSITION must toggle back off")) return false;
    handle_navigation_key(LV_KEY_DOWN);
    if(!expect_simulator_state(display_input_selection == kDisplayRowInputs,
                               "Display & Input must select the INPUTS row")) return false;
    const std::uint8_t brightness_before_inputs = app_settings.display_brightness;
    const bool simulate_before_inputs = app_settings.simulate_mode;
    const bool share_before_inputs = app_settings.share_position;
    handle_navigation_key(LV_KEY_RIGHT);
    if(!expect_simulator_state(display_input_selection == kDisplayRowInputs &&
                               app_settings.display_brightness == brightness_before_inputs &&
                               app_settings.simulate_mode == simulate_before_inputs &&
                               app_settings.share_position == share_before_inputs,
                               "INPUTS is status-only and must not mutate settings")) return false;
    handle_touch_tap(160, static_cast<std::uint16_t>(kSettingsFirstY) + 8U);
    if(!expect_simulator_state(display_input_selection == 0U,
                               "Display BRIGHTNESS row must stay a hit target")) return false;
    handle_touch_tap(160, static_cast<std::uint16_t>(
                              kSettingsFirstY + kSettingsRowH * 5 + 8));
    if(!expect_simulator_state(display_input_selection == kDisplayRowSharePosition,
                               "Display SHARE POSITION row must be a hit target")) return false;
    handle_touch_tap(160, static_cast<std::uint16_t>(
                              kSettingsFirstY + kSettingsRowH * 6 + 8));
    if(!expect_simulator_state(display_input_selection == kDisplayRowInputs,
                               "Display INPUTS row must be a hit target")) return false;
    handle_touch_tap(20, static_cast<std::uint16_t>(kEventBackY) + 8U);
    if(!expect_simulator_state(app_shell.route() == ShellRoute::Settings,
                               "Display BACK ESC chip must return to Settings")) return false;

    // Channel keys: the whole point is that a key an operator was handed can be
    // typed in, named, found again and taken away, without the key itself ever
    // being readable back off the deck.
    handle_touch_tap(static_cast<std::uint16_t>(kChannelKeyChipX + 8),
                     static_cast<std::uint16_t>(kEventBackY) + 8U);
    if(!expect_simulator_state(channel_keys_open && channel_keys.empty(),
                               "the CHANNEL KEYS chip must open an empty key list")) return false;
    handle_navigation_key(LV_KEY_ENTER);
    if(!expect_simulator_state(channel_key_page == ChannelKeyPage::EnterKey,
                               "the ADD A KEY row must open key entry")) return false;
    handle_navigation_key(LV_KEY_ENTER);
    if(!expect_simulator_state(channel_key_page == ChannelKeyPage::EnterKey &&
                               channel_key_notice[0] != '\0',
                               "an empty key must be refused with a reason")) return false;
    handle_navigation_key('z');
    if(!expect_simulator_state(channel_key_digit_count == 0U,
                               "key entry must refuse anything that is not a hex digit")) return false;
    const char *typed_key = "0123456789abcdeffedcba9876543210";
    for(std::size_t index = 0; typed_key[index] != '\0'; ++index) {
        handle_navigation_key(static_cast<std::uint32_t>(typed_key[index]));
    }
    if(!expect_simulator_state(channel_key_digit_count == 32U,
                               "key entry must accept a full 32 digit key")) return false;
    handle_navigation_key(LV_KEY_ENTER);
    if(!expect_simulator_state(channel_key_page == ChannelKeyPage::EnterName,
                               "a complete key must lead to naming it")) return false;
    const char *typed_name = "FIELD TEAM";
    for(std::size_t index = 0; typed_name[index] != '\0'; ++index) {
        handle_navigation_key(static_cast<std::uint32_t>(typed_name[index]));
    }
    handle_navigation_key(LV_KEY_ENTER);
    if(!expect_simulator_state(channel_key_page == ChannelKeyPage::List &&
                               channel_keys.size() == 1U &&
                               channel_keys.name(0U) != nullptr &&
                               std::strcmp(channel_keys.name(0U), "FIELD TEAM") == 0 &&
                               channel_key_digit_count == 0U,
                               "naming a key must store it and clear the typed digits")) {
        return false;
    }
    {
        // The stored key must be the bytes that were typed, and the payload
        // reader must be able to open a channel sealed with it.
        const std::uint8_t *stored = channel_keys.channelKeyBytes(0U);
        std::uint8_t expected[kChannelKeySize]{};
        if(!expect_simulator_state(stored != nullptr &&
                                   parseChannelKeyHex(typed_key, expected, sizeof(expected)) &&
                                   std::memcmp(stored, expected, sizeof(expected)) == 0,
                                   "a stored key must be exactly the digits typed")) {
            return false;
        }
    }
    handle_navigation_key(LV_KEY_ENTER);
    if(!expect_simulator_state(channel_key_page == ChannelKeyPage::Actions,
                               "a stored key row must offer rename and remove")) return false;
    handle_navigation_key(LV_KEY_ENTER);
    if(!expect_simulator_state(channel_key_page == ChannelKeyPage::EnterName &&
                               channel_key_renaming &&
                               std::strcmp(channel_key_name, "FIELD TEAM") == 0,
                               "rename must start from the existing name")) return false;
    handle_navigation_key(0x08U);
    handle_navigation_key(0x08U);
    handle_navigation_key(0x08U);
    handle_navigation_key(0x08U);
    handle_navigation_key(LV_KEY_ENTER);
    if(!expect_simulator_state(channel_key_page == ChannelKeyPage::EnterName &&
                               channel_key_notice[0] != '\0' &&
                               std::strcmp(channel_keys.name(0U), "FIELD TEAM") == 0,
                               "a name ending in a space must be refused and change nothing")) {
        return false;
    }
    handle_navigation_key(0x08U);
    handle_navigation_key(LV_KEY_ENTER);
    if(!expect_simulator_state(channel_key_page == ChannelKeyPage::List &&
                               channel_keys.name(0U) != nullptr &&
                               std::strcmp(channel_keys.name(0U), "FIELD") == 0,
                               "an accepted rename must replace the stored name")) {
        return false;
    }
    handle_navigation_key(LV_KEY_ENTER);
    handle_navigation_key(LV_KEY_DOWN);
    handle_navigation_key(LV_KEY_ENTER);
    if(!expect_simulator_state(channel_key_page == ChannelKeyPage::ConfirmRemove &&
                               !channel_key_remove_confirmed,
                               "removing a key must ask, and must default to keeping it")) {
        return false;
    }
    handle_navigation_key(LV_KEY_ENTER);
    if(!expect_simulator_state(channel_key_page == ChannelKeyPage::Actions &&
                               channel_keys.size() == 1U,
                               "the safe removal default must keep the key")) return false;
    handle_navigation_key(LV_KEY_ENTER);
    handle_navigation_key(LV_KEY_DOWN);
    handle_navigation_key(LV_KEY_ENTER);
    if(!expect_simulator_state(channel_key_page == ChannelKeyPage::List &&
                               channel_keys.empty(),
                               "a confirmed removal must take the key away")) return false;
    handle_navigation_key(LV_KEY_ESC);
    if(!expect_simulator_state(!channel_keys_open &&
                               app_shell.route() == ShellRoute::Settings,
                               "Back from the key list must return to the Settings menu")) {
        return false;
    }
    handle_navigation_key(LV_KEY_RIGHT);
    if(!expect_simulator_state(channel_keys_open,
                               "right on the Settings menu must open the key list")) return false;
    handle_navigation_key(LV_KEY_LEFT);
    if(!expect_simulator_state(!channel_keys_open,
                               "left must come back off the key list")) return false;

    // ── Speaking on a channel you were let into ─────────────────────────────
    // A stored key used to be a decryption and nothing more: keyed text was
    // kept out of Chat because the only Send button available would have
    // answered under the public PSK. These steps hold the replacement to the
    // wall -- a key owns a conversation, that conversation is bound to the key
    // material rather than to its name or its slot, and nothing crosses
    // between it and the public thread in either direction.
    {
        const std::size_t saved_log_count = chat_log_count;
        const std::size_t saved_log_start = chat_log_start;
        chat_log_count = 0U;
        chat_log_start = 0U;

        std::uint8_t ridge[kChannelKeySize]{};
        std::uint8_t river[kChannelKeySize]{};
        std::size_t ridge_slot = 0U;
        std::size_t river_slot = 0U;
        char ridge_fp[kChannelKeyFingerprintDigits + 1]{};
        char river_fp[kChannelKeyFingerprintDigits + 1]{};
        const bool staged =
            parseChannelKeyHex("8a1c0f43d29b57e6104fb8237ce5a90d", ridge, sizeof(ridge)) &&
            parseChannelKeyHex("2f6b90c4137ade58bb0142e79c63f5d1", river, sizeof(river)) &&
            channel_keys.add("NORTH RIDGE", ridge, sizeof(ridge), ridge_slot) ==
                ChannelKeyResult::Ok &&
            channel_keys.add("RIVER", river, sizeof(river), river_slot) ==
                ChannelKeyResult::Ok &&
            channel_keys.fingerprint(ridge_slot, ridge_fp, sizeof(ridge_fp)) &&
            channel_keys.fingerprint(river_slot, river_fp, sizeof(river_fp));
        if(!expect_simulator_state(staged,
                                   "two channel keys must stage for the keyed chat test")) {
            return false;
        }

        open_field_tab(FieldTab::Chat);
        if(!expect_simulator_state(chat_peer_count >= 3U &&
                                   chat_peers[0].key_fp[0] == '\0' &&
                                   std::strcmp(chat_peers[0].name, "EVERYONE") == 0 &&
                                   std::strcmp(chat_peers[1].name, "NORTH RIDGE") == 0 &&
                                   std::strcmp(chat_peers[1].key_fp, ridge_fp) == 0 &&
                                   std::strcmp(chat_peers[2].name, "RIVER") == 0 &&
                                   std::strcmp(chat_peers[2].key_fp, river_fp) == 0,
                                   "each stored key must own a thread, and EVERYONE must keep "
                                   "the public one")) {
            return false;
        }

        // How many lines a given thread would draw. The same predicate the
        // screen filters on, so the assertions below are about what an
        // operator can actually see.
        const auto visible_in = [](std::size_t thread) noexcept {
            std::size_t count = 0U;
            for(std::size_t index = 0; index < chat_log_count; ++index) {
                const std::size_t slot = (chat_log_start + index) % kChatLogCapacity;
                if(chat_line_belongs_to(chat_log[slot], chat_peers[thread])) ++count;
            }
            return count;
        };

        chat_peer_index = 0U;
        build_current_screen();
        handle_navigation_key('\t');
        if(!expect_simulator_state(chat_peer_index == 1U,
                                   "TAB must move from EVERYONE onto the first keyed thread")) {
            return false;
        }
        const char *ridge_text = "MOVING TO THE SADDLE";
        for(std::size_t index = 0; ridge_text[index] != '\0'; ++index) {
            handle_navigation_key(static_cast<std::uint32_t>(ridge_text[index]));
        }
        handle_navigation_key(LV_KEY_ENTER);
        if(!expect_simulator_state(chat_log_count == 1U && chat_log[0].mine &&
                                   std::strcmp(chat_log[0].text, ridge_text) == 0 &&
                                   std::strcmp(chat_log[0].key_name, "NORTH RIDGE") == 0 &&
                                   std::strcmp(chat_log[0].key_fp, ridge_fp) == 0,
                                   "a message composed on a keyed thread must be sealed and "
                                   "stamped with that key")) {
            return false;
        }
        if(!expect_simulator_state(visible_in(0U) == 0U && visible_in(1U) == 1U &&
                                   visible_in(2U) == 0U,
                                   "a keyed message must show in its own thread and in no other")) {
            return false;
        }

        chat_push("RANGER", "ANYONE ON LONGFAST", false, 0xffffffffU, "09:14");
        if(!expect_simulator_state(visible_in(0U) == 1U && visible_in(1U) == 1U,
                                   "a public message must stay in EVERYONE")) return false;
        chat_push("FJELL", "SADDLE IS CLEAR", false, 0xffffffffU, "09:20", 0U, false,
                  "NORTH RIDGE", ridge_fp);
        if(!expect_simulator_state(visible_in(0U) == 1U && visible_in(1U) == 2U &&
                                   chat_peers[0].unread == 1U && chat_peers[1].unread == 0U,
                                   "a keyed message must join its channel's thread, and only "
                                   "the thread nobody is reading must count as unread")) {
            return false;
        }

        if(!expect_simulator_state(channel_keys.rename(ridge_slot, "RIDGE") ==
                                       ChannelKeyResult::Ok,
                                   "a stored key must be renamable")) return false;
        build_current_screen();
        if(!expect_simulator_state(std::strcmp(chat_peers[1].name, "RIDGE") == 0 &&
                                   std::strcmp(chat_peers[1].key_fp, ridge_fp) == 0 &&
                                   visible_in(1U) == 2U,
                                   "a renamed key must keep its conversation, because the "
                                   "conversation is bound to the key and not to its label")) {
            return false;
        }

        if(!expect_simulator_state(channel_keys.remove(ridge_slot) == ChannelKeyResult::Ok,
                                   "a stored key must be removable")) return false;
        build_current_screen();
        if(!expect_simulator_state(chat_peer_index == 0U &&
                                   std::strcmp(chat_peers[1].name, "RIVER") == 0 &&
                                   visible_in(0U) == 1U && visible_in(1U) == 0U,
                                   "removing a key must close its thread and leave the operator "
                                   "on EVERYONE, not on whichever thread took its place")) {
            return false;
        }
        const std::uint8_t *gone_key = nullptr;
        const char *gone_name = nullptr;
        if(!expect_simulator_state(!channel_key_for_fingerprint(ridge_fp, gone_key, gone_name) &&
                                   gone_key == nullptr && gone_name == nullptr,
                                   "a removed key's fingerprint must resolve to nothing, so a "
                                   "send on its thread cannot fall back to the public key")) {
            return false;
        }

        std::uint8_t impostor[kChannelKeySize]{};
        std::size_t impostor_slot = 0U;
        if(!expect_simulator_state(
               parseChannelKeyHex("ffeeddccbbaa99887766554433221100", impostor,
                                  sizeof(impostor)) &&
                   channel_keys.add("RIDGE", impostor, sizeof(impostor), impostor_slot) ==
                       ChannelKeyResult::Ok,
               "a new key may reuse a removed key's name")) {
            return false;
        }
        build_current_screen();
        std::size_t impostor_thread = 0U;
        for(std::size_t index = 1; index < chat_peer_count; ++index) {
            if(std::strcmp(chat_peers[index].name, "RIDGE") != 0) continue;
            impostor_thread = index;
            break;
        }
        if(!expect_simulator_state(impostor_thread != 0U && visible_in(impostor_thread) == 0U,
                                   "a different key wearing an old key's name must not inherit "
                                   "the conversation that old key opened")) {
            return false;
        }

        // A MeshCore hashtag channel is added by typing its name.
        channel_keys.clear();
        channel_keys_open = true;
        channel_key_page = ChannelKeyPage::EnterKey;
        wipe_channel_key_digits();
        for(const char key : {'#', 't', 'e', 's', 't'}) {
            (void)handle_channel_keys_key(static_cast<std::uint32_t>(key));
        }
        (void)handle_channel_keys_key(LV_KEY_ENTER);
        std::uint8_t test_key[16]{};
        ::lilyshark::meshCoreHashtagKey("#test", test_key);
        const bool hashtag = channel_keys.size() == 1U &&
                             std::strcmp(channel_keys.name(0), "#test") == 0 &&
                             std::memcmp(channel_keys.channelKeyBytes(0), test_key, 16U) == 0;
        channel_keys_open = false;
        channel_key_page = ChannelKeyPage::List;
        if(!expect_simulator_state(hashtag, "typing #test must add that MeshCore channel")) {
            return false;
        }

        channel_keys.clear();
        chat_log_count = saved_log_count;
        chat_log_start = saved_log_start;
        chat_peer_index = 0U;
        chat_open = false;
        field_tab = FieldTab::Lily;
        (void)app_shell.replace(ShellRoute::Settings);
        build_current_screen();
        if(!expect_simulator_state(app_shell.route() == ShellRoute::Settings &&
                                   channel_keys.empty(),
                                   "the keyed chat test must leave Settings and an empty key "
                                   "list behind it")) {
            return false;
        }
    }

    app_shell.setSettingsSelection(static_cast<std::size_t>(SettingsItem::ResetSetup));
    handle_navigation_key(LV_KEY_ENTER);
    if(!expect_simulator_state(app_shell.route() == ShellRoute::ResetConfirmation,
                               "Run Setup Again must require confirmation")) return false;
    handle_navigation_key(LV_KEY_ENTER);
    if(!expect_simulator_state(app_shell.route() == ShellRoute::Settings && onboarding_complete,
                               "the safe reset default must preserve setup")) return false;
    app_shell.setSettingsSelection(static_cast<std::size_t>(SettingsItem::ResetSetup));
    handle_navigation_key(LV_KEY_ENTER);
    if(!expect_simulator_state(!reset_confirmation_yes,
                               "reopening Reset Setup must focus the safe NO choice")) return false;
    handle_navigation_key(LV_KEY_DOWN);
    handle_navigation_key(LV_KEY_ENTER);
    if(!expect_simulator_state(app_shell.route() == ShellRoute::OnboardingWelcome &&
                               !onboarding_complete && !app_settings.onboarding_complete,
                               "confirmed reset must return to first-run setup")) return false;

    app_settings = defaultAppSettings();
    app_settings.onboarding_version = kAppSettingsOnboardingVersion;
    app_settings.onboarding_complete = true;
    onboarding_complete = true;
    app_shell.closeToAnalyzer();
    current_screen = Screen::traffic;
    build_current_screen();
    const std::size_t starting_traffic_selection = simulator_traffic_selection;
    handle_navigation_key(LV_KEY_DOWN);
    if(!expect_simulator_state(current_screen == Screen::traffic &&
                               simulator_traffic_selection == starting_traffic_selection + 1U,
                               "Down must move the Traffic focus")) return false;
    handle_navigation_key(LV_KEY_UP);
    if(!expect_simulator_state(simulator_traffic_selection == starting_traffic_selection,
                               "Up must move the Traffic focus")) return false;

    handle_navigation_key(LV_KEY_ENTER);
    if(!expect_simulator_state(current_screen == Screen::packet_detail &&
                               simulator_packet_detail_sample_valid && packet_detail_tab == 0U,
                               "Enter must open the focused Packet Detail")) return false;
    DecodedPacket inspector_decoded{};
    if(!expect_simulator_state(
            decode_simulator_packet(simulator_packet_detail_sample, inspector_decoded) &&
            inspector_decoded.protocol == ProtocolId::Meshtastic &&
            inspector_decoded.state == DecodeState::HeaderOnly &&
            inspector_decoded.hasField(FieldSource) &&
            inspector_decoded.hasField(FieldPacketId) &&
            inspector_decoded.payload_offset == simulator_packet_detail_sample.payload_offset &&
            inspector_decoded.payload_length == simulator_packet_detail_sample.payload_bytes,
            "Packet Detail must use a real decoder-consistent structural frame")) return false;
    handle_navigation_key(LV_KEY_RIGHT);
    if(!expect_simulator_state(packet_detail_tab == 1U,
                               "Packet Detail must expose RF metadata")) return false;
    if(!expect_simulator_state(
            simulator_packet_detail_sample.preamble_symbols > 0U &&
            simulator_packet_detail_sample.sync_word == 0x002bU &&
            simulator_packet_detail_sample.profile_id == 1U &&
            simulator_packet_detail_sample.airtime_us > 0U,
            "Packet RF must retain capture-time preamble, sync, profile and airtime")) return false;
    handle_navigation_key(LV_KEY_RIGHT);
    if(!expect_simulator_state(packet_detail_tab == 2U,
                               "Packet Detail must expose decoder analysis")) return false;
    if(!expect_simulator_state(
            inspector_decoded.present_fields != FieldNone &&
            inspector_decoded.protocol_flags ==
                static_cast<std::uint32_t>(simulator_packet_detail_sample.byteAt(12U)),
            "Packet DEC must expose the real decoder fields and flags")) return false;
    handle_navigation_key(LV_KEY_RIGHT);
    if(!expect_simulator_state(packet_detail_tab == 3U,
                               "Packet Detail must expose a paged hex view")) return false;
    handle_navigation_key(LV_KEY_DOWN);
    if(!expect_simulator_state(packet_detail_byte_offset == 40U,
                               "Packet Detail Down must show the second HEX page")) return false;
    handle_navigation_key(LV_KEY_DOWN);
    if(!expect_simulator_state(packet_detail_byte_offset == 80U,
                               "Packet Detail must reach the bounded final HEX page")) return false;
    handle_navigation_key(LV_KEY_DOWN);
    if(!expect_simulator_state(packet_detail_byte_offset == 80U,
                               "Packet Detail must not move beyond the final page")) return false;
    handle_navigation_key(LV_KEY_RIGHT);
    if(!expect_simulator_state(packet_detail_tab == 4U,
                               "Packet Detail must expose raw capture provenance")) return false;
    handle_navigation_key(0x08U);
    if(!expect_simulator_state(current_screen == Screen::traffic,
                               "Back must return from Packet Detail")) return false;

    for(std::size_t step = 0U;
        step < simulator::kTrafficHistoryCapacity && simulator_traffic_selection < 16U;
        ++step) {
        handle_navigation_key(LV_KEY_DOWN);
    }
    const std::uint64_t retained_selection = simulator_traffic_selected_sequence;
    if(!expect_simulator_state(simulator_traffic_selection == 16U &&
                               retained_selection != 0U,
                               "Traffic must scroll beyond its first fifteen retained rows")) {
        return false;
    }
    const std::uint64_t traffic_generation_before =
        simulator_live_telemetry.traffic().generation;
    for(std::size_t step = 0U; step < 4U; ++step) {
        advance_simulator_live_data(1000U);
    }
    if(!expect_simulator_state(
            simulator_live_telemetry.traffic().generation > traffic_generation_before &&
            simulator_traffic_selected_sequence == retained_selection &&
            resolve_simulator_traffic_selection() > 16U,
            "a live arrival must not change the selected retained packet")) return false;
    handle_navigation_key(LV_KEY_ENTER);
    if(!expect_simulator_state(current_screen == Screen::packet_detail &&
                               simulator_packet_detail_sample.sequence == retained_selection,
                               "Packet Detail must bind to the stable retained selection")) return false;
    handle_navigation_key(0x08U);
    simulator_traffic_selection = 5U;
    const simulator::TrafficSample *reset_selection = simulator_matching_sample(5U);
    simulator_traffic_selected_sequence =
        reset_selection == nullptr ? 0U : reset_selection->sequence;
    build_current_screen();
    handle_touch_tap(20U, 168U);
    if(!expect_simulator_state(current_screen == Screen::packet_detail &&
                               simulator_packet_detail_selection == 7U,
                               "tapping a Traffic row must open the tapped packet")) return false;
    handle_navigation_key(0x08U);

    handle_navigation_key('9');
    if(!expect_simulator_state(current_screen == Screen::protocols,
                               "direct key 9 must open Protocols")) return false;
    {
        const ProtocolHealthSnapshot health = current_protocol_health();
        std::uint32_t partition_total = 0U;
        for(const std::uint32_t frames : health.rows) partition_total += frames;
        if(!expect_simulator_state(
                partition_total == health.total &&
                health.decoded == health.rows[0] + health.rows[1] + health.rows[2] +
                                  health.rows[3] &&
                (health.rows[4] == 0U || health.health_metrics_available[4]),
                                   "Protocol rows must be an exclusive partition")) return false;
    }
    handle_navigation_key(LV_KEY_DOWN);
    if(!expect_simulator_state(protocols_selection == 1U,
                               "Protocols Down must move the focused class")) return false;
    handle_navigation_key(LV_KEY_ENTER);
    if(!expect_simulator_state(current_screen == Screen::protocol_detail,
                               "Protocols Enter must open class health detail")) return false;
    handle_navigation_key(LV_KEY_ENTER);
    if(!expect_simulator_state(current_screen == Screen::traffic && traffic_filter.active() &&
                               traffic_filter.protocol == TrafficProtocolPredicate::MeshCore,
                               "Protocol Detail Enter must filter Traffic to its class")) return false;
    handle_navigation_key('X');
    if(!expect_simulator_state(current_screen == Screen::traffic_filter,
                               "Traffic must expose its filter tool")) return false;
    handle_navigation_key(LV_KEY_RIGHT);
    if(!expect_simulator_state(traffic_filter.protocol == TrafficProtocolPredicate::Reticulum,
                               "Traffic Filter must cycle protocol predicates")) return false;
    handle_navigation_key('R');
    handle_navigation_key(LV_KEY_ENTER);
    if(!expect_simulator_state(current_screen == Screen::traffic && !traffic_filter.active(),
                               "Traffic Filter reset must restore the complete inspection list")) return false;
    handle_navigation_key('T');
    if(!expect_simulator_state(current_screen == Screen::timeline,
                               "direct key T must open Timeline")) return false;
    handle_navigation_key(LV_KEY_DOWN);
    if(!expect_simulator_state(timeline_filter_selection == 1U,
                               "Timeline Down must select a protocol filter")) return false;
    handle_navigation_key('K');
    if(!expect_simulator_state(timeline_filter_selection == 2U,
                               "Timeline K must select MCORE")) return false;
    handle_navigation_key('A');
    if(!expect_simulator_state(timeline_filter_selection == 0U,
                               "Timeline A must select ALL")) return false;
    handle_navigation_key('C');
    if(!expect_simulator_state(chat_open, "direct key C must open Chat")) return false;
    handle_navigation_key('g');
    handle_navigation_key('m');
    handle_navigation_key(LV_KEY_ENTER);
    if(!expect_simulator_state(chat_open && chat_log_count > 0U &&
                               chat_draft_len == 0U,
                               "Chat Enter must send the draft and keep the screen open"))
        return false;
    handle_navigation_key(LV_KEY_ESC);
    if(!expect_simulator_state(!chat_open, "ESC must close Chat")) return false;

    handle_navigation_key('2');
    if(!expect_simulator_state(current_screen == Screen::spectrum,
                               "direct key 2 must open Spectrum")) return false;
    handle_navigation_key('D');
    if(!expect_simulator_state(spectrum_scan_mode == SpectrumScanMode::DeepBand,
                               "Spectrum D must select DEEP")) return false;
    handle_navigation_key('U');
    if(!expect_simulator_state(spectrum_scan_mode == SpectrumScanMode::FastNarrow,
                               "Spectrum U must select FAST")) return false;
    {
        const SpectrumSweepRequest eu_request = spectrum_request_for_profile(
            builtinProfiles()[3U], SpectrumScanMode::DeepBand);
        const simulator::SpectrumSnapshot &spectrum = simulator_live_telemetry.spectrum();
        const std::uint32_t busy = simulator_spectrum_metric_frequency_hz(
            eu_request, spectrum.busiest_frequency_khz);
        const std::uint32_t quiet = simulator_spectrum_metric_frequency_hz(
            eu_request, spectrum.quietest_frequency_khz);
        if(!expect_simulator_state(busy >= eu_request.start_frequency_hz &&
                                   busy <= eu_request.end_frequency_hz &&
                                   quiet >= eu_request.start_frequency_hz &&
                                   quiet <= eu_request.end_frequency_hz,
                                   "Spectrum metrics must stay inside the active request")) return false;
    }
    handle_navigation_key(LV_KEY_ENTER);
    if(!expect_simulator_state(app_shell.route() == ShellRoute::SpectrumConfirmation &&
                               !simulator_spectrum_scanning,
                               "the first scan must explain that packet capture pauses")) return false;
    handle_navigation_key(LV_KEY_DOWN);
    handle_navigation_key(LV_KEY_ENTER);
    if(!expect_simulator_state(app_shell.route() == ShellRoute::Analyzer &&
                               simulator_spectrum_scanning &&
                               app_settings.spectrum_warning_acknowledged,
                               "confirming the warning must start the simulated spectrum scan")) return false;
    handle_navigation_key(LV_KEY_ENTER);
    if(!expect_simulator_state(!simulator_spectrum_scanning,
                               "Enter must cancel the simulated spectrum scan")) return false;

    handle_navigation_key('3');
    if(!expect_simulator_state(current_screen == Screen::nodes,
                               "direct key 3 must open Nodes")) return false;
    handle_navigation_key(LV_KEY_DOWN);
    if(!expect_simulator_state(simulator_node_selection == 3,
                               "Down must move the Nodes focus")) return false;
    const std::uint32_t anchored_node_id = simulator_node_selected_id;
    for(std::size_t second = 0U; second < 12U; ++second) {
        advance_simulator_live_data(1000U);
    }
    (void)resolve_simulator_node_selection();
    const simulator::NodeSnapshot *anchored_node =
        simulator_established_node(simulator_node_selection);
    if(!expect_simulator_state(
            anchored_node_id != 0U && anchored_node != nullptr &&
            anchored_node->id == anchored_node_id,
            "Nodes focus must stay anchored to identity while new nodes arrive")) return false;
    handle_navigation_key(LV_KEY_ENTER);
    if(!expect_simulator_state(current_screen == Screen::node_detail,
                               "Enter must open Node Detail")) return false;
    handle_navigation_key(0x08U);
    if(!expect_simulator_state(current_screen == Screen::nodes,
                               "Back must return from Node Detail")) return false;
    const std::size_t visible_node_count = simulator_established_node_count();
    const std::size_t last_visible_row =
        kNodesVisible == 0U ? 0U : kNodesVisible - 1U;
    const std::size_t tapped_node_row = visible_node_count > last_visible_row
        ? last_visible_row : (visible_node_count == 0U ? 0U : visible_node_count - 1U);
    const simulator::NodeSnapshot *tapped_node =
        simulator_established_node(tapped_node_row);
    // Derive the row from the layout constants: the pinned THIS DEVICE row
    // moved the peer list, and a hardcoded 48 silently tapped the wrong row.
    handle_touch_tap(20U, static_cast<std::uint16_t>(
        kNodesFirstY + static_cast<lv_coord_t>(tapped_node_row) * kNodesRowH));
    if(!expect_simulator_state(current_screen == Screen::node_detail &&
                               simulator_node_selection == tapped_node_row &&
                               tapped_node != nullptr &&
                               simulator_node_detail_id == tapped_node->id,
                               "tapping a Nodes row must open the tapped node")) return false;
    handle_navigation_key(0x08U);

    // The map only plots peers when GPS is on and nodes have actually been
    // heard; an earlier step in this test toggles GPS, so state it explicitly
    // rather than depending on what ran before.
    app_settings.gps_enabled = true;
    for(std::size_t step = 0U; step < 8U; ++step) advance_simulator_live_data(1000U);
    handle_navigation_key('4');
    if(!expect_simulator_state(current_screen == Screen::map,
                               "direct key 4 must open Map")) return false;
    build_current_screen();
    handle_navigation_key('D');
    if(!expect_simulator_state(!map_satellite && !map_chart,
                               "Map D must select the dark MAP layer")) return false;
    handle_navigation_key('G');
    if(!expect_simulator_state(map_chart,
                               "Map G must select the field CHART layer")) return false;
    handle_navigation_key('I');
    if(!expect_simulator_state(map_satellite && !map_chart,
                               "Map I must select SAT imagery")) return false;

    // Card tiles are the only imagery that follows the operator off the baked
    // spot, so assert the grid arithmetic rather than eyeball it. An offset
    // sign error here is exactly what put the imagery 391 px off screen.
    {
        constexpr int card_zoom = 20;
        const MapCardPlacement here = map_card_placement(37.754400, -122.447700, card_zoom);
        const double centre_x = (static_cast<double>(here.first_x) + 0.5) *
                                static_cast<double>(kSatelliteWidth);
        const double centre_y = (static_cast<double>(here.first_y) + 0.5) *
                                static_cast<double>(kSatelliteHeight);
        const double centre_lon = map_lon_at_world_px(centre_x, card_zoom);
        const double centre_lat = map_lat_at_world_px(centre_y, card_zoom);
        const MapCardPlacement centred =
            map_card_placement(centre_lat, centre_lon, card_zoom);
        if(!expect_simulator_state(centred.first_x == here.first_x &&
                                       centred.last_x == here.first_x &&
                                       centred.first_y == here.first_y &&
                                       centred.last_y == here.first_y,
                                   "a view on a card tile centre must need only that tile")) return false;
        if(!expect_simulator_state(centred.offset_x == 0 && centred.offset_y == 0,
                                   "a card tile centred under the view must land at zero offset")) return false;
        const double shifted_lon = map_lon_at_world_px(
            centre_x + static_cast<double>(kSatelliteWidth) / 2.0, card_zoom);
        const MapCardPlacement shifted =
            map_card_placement(centre_lat, shifted_lon, card_zoom);
        if(!expect_simulator_state(shifted.last_x == shifted.first_x + 1,
                                   "a half-tile pan must draw two card columns")) return false;
        if(!expect_simulator_state(shifted.offset_x < 0,
                                   "the trailing card column must hang off the left edge")) return false;
    }

#if !defined(ESP_PLATFORM)
    // End to end over the real file path. The placement maths above can be
    // right while the naming or the load is wrong, and that combination is
    // what an operator experiences as "the map is still blank".
    {
        const bool saved_satellite = map_satellite;
        const bool saved_chart = map_chart;
        const int saved_zoom = map_zoom;
        const bool saved_bundled_only = map_bundled_tiles_only;
        map_satellite = true;
        map_chart = false;
        map_zoom = 20;
        map_bundled_tiles_only = true;
        const MapCardPlacement spot = map_card_placement(37.754400, -122.447700, map_zoom);
        const double tile_cx = (static_cast<double>(spot.first_x) + 0.5) *
                               static_cast<double>(kSatelliteWidth);
        const double tile_cy = (static_cast<double>(spot.first_y) + 0.5) *
                               static_cast<double>(kSatelliteHeight);
        const double fixture_lon = map_lon_at_world_px(tile_cx, map_zoom);
        const double fixture_lat = map_lat_at_world_px(tile_cy, map_zoom);
        char kind_dir[192]{};
        std::snprintf(kind_dir, sizeof(kind_dir), "%s/sat", kMapCardRoot);
        char zoom_dir[208]{};
        std::snprintf(zoom_dir, sizeof(zoom_dir), "%s/z%d", kind_dir, map_zoom);
        char path[256]{};
        std::snprintf(path, sizeof(path), "%s/%ld_%ld.rgb565", zoom_dir, spot.first_x,
                      spot.first_y);
        (void)::mkdir(kMapCardRoot, 0755);
        (void)::mkdir(kind_dir, 0755);
        (void)::mkdir(zoom_dir, 0755);
        constexpr std::uint16_t fixture_colour = 0xF81FU;  // magenta appears nowhere else
        bool wrote_fixture = false;
        {
            // Written a row at a time: a whole tile is 128 kB and this runs on
            // the stack in a test, not in the render path.
            std::array<std::uint16_t, kSatelliteWidth> row{};
            row.fill(fixture_colour);
            FILE *handle = std::fopen(path, "wb");
            if (handle != nullptr) {
                wrote_fixture = true;
                for (lv_coord_t line = 0; line < kSatelliteHeight; ++line) {
                    if (std::fwrite(row.data(), sizeof(std::uint16_t), row.size(), handle) !=
                        row.size()) {
                        wrote_fixture = false;
                        break;
                    }
                }
                std::fclose(handle);
            }
        }
        bool card_reached_screen = false;
        if (wrote_fixture) {
            satellite_ready = false;
            satellite_cache_key[0] = '\0';
            const bool imagery = ensure_field_map(fixture_lat, fixture_lon);
            const std::uint16_t *painted = satellite_pixel_ptr();
            card_reached_screen =
                imagery && painted != nullptr &&
                painted[static_cast<std::size_t>(kSatelliteHeight / 2) * kSatelliteWidth +
                        static_cast<std::size_t>(kSatelliteWidth / 2)] == fixture_colour;
            (void)std::remove(path);
        }
        (void)::rmdir(zoom_dir);
        (void)::rmdir(kind_dir);
        (void)::rmdir(kMapCardRoot);
        map_satellite = saved_satellite;
        map_chart = saved_chart;
        map_zoom = saved_zoom;
        map_bundled_tiles_only = saved_bundled_only;
        satellite_ready = false;
        satellite_cache_key[0] = '\0';
        if(!expect_simulator_state(wrote_fixture,
                                   "the card fixture tile must be writable")) return false;
        if(!expect_simulator_state(card_reached_screen,
                                   "a card tile on disk must paint the map")) return false;
    }
#endif

    // The trackball moves the map. Dragging with a fingertip is imprecise at
    // deep zoom and hides the screen behind a hand; rolling does neither.
    {
        map_pan_east_m = 0.0;
        map_pan_north_m = 0.0;
        map_panned = false;
        map_popup.open = false;
        handle_navigation_key(LV_KEY_RIGHT);
        if(!expect_simulator_state(map_panned && map_pan_east_m > 0.0,
                                   "trackball right must pan the map east")) return false;
        const double east_after_right = map_pan_east_m;
        handle_navigation_key(LV_KEY_LEFT);
        if(!expect_simulator_state(map_pan_east_m < east_after_right,
                                   "trackball left must pan back the other way")) return false;
        handle_navigation_key(LV_KEY_UP);
        if(!expect_simulator_state(map_pan_north_m > 0.0,
                                   "trackball up must pan the map north")) return false;
        if(!expect_simulator_state(current_screen == Screen::map,
                                   "panning must not leave the map")) return false;
        // A click steps the zoom inward through the four stops and wraps
        // back out past the deepest; it must never navigate away or drop the
        // pan the operator just made.
        const int zoom_before_click = map_zoom;
        handle_navigation_key(LV_KEY_ENTER);
        if(!expect_simulator_state(map_zoom != zoom_before_click,
                                   "clicking the trackball must step the zoom")) return false;
        if(!expect_simulator_state(map_panned && current_screen == Screen::map,
                                   "the zoom click must keep the pan and the map")) return false;
        map_zoom = 19;
        handle_navigation_key(LV_KEY_ENTER);
        if(!expect_simulator_state(map_zoom == 10,
                                   "past the deepest stop the click must swing back out wide")) return false;
    }

    // Edge markers point at heard nodes beyond the view. The clamp is pure so
    // its boundaries are asserted here -- an edge marker that lands outside
    // the map area is worse than the silent clipping it replaced.
    {
        const MapEdgePoint north = map_edge_point(0.0, -500.0, 160, 124, 10, 264, 56, 200);
        if(!expect_simulator_state(north.y == 56 && north.x == 160,
                                   "a node due north must mark the top edge at centre x")) return false;
        const MapEdgePoint east = map_edge_point(900.0, 0.0, 160, 124, 10, 264, 56, 200);
        if(!expect_simulator_state(east.x == 264 && east.y == 124,
                                   "a node due east must mark the right edge at centre y")) return false;
        const MapEdgePoint diag = map_edge_point(400.0, 400.0, 160, 124, 10, 264, 56, 200);
        if(!expect_simulator_state(diag.x >= 10 && diag.x <= 264 && diag.y >= 56 &&
                                       diag.y <= 200,
                                   "a diagonal edge mark must stay inside the map area")) return false;
        if(!expect_simulator_state(diag.y == 200,
                                   "a 45-degree mark on a wide view must hit the nearer edge")) return false;
        const MapEdgePoint still = map_edge_point(0.0, 0.0, 160, 124, 10, 264, 56, 200);
        if(!expect_simulator_state(still.x == 160 && still.y == 124,
                                   "a zero direction must stay at the centre")) return false;
    }

    // Keys that two handlers both answer to, where the first one returns.
    // Chat took C and silently killed coding-rate tuning; moving coding rate
    // to R then silently killed the Traffic Filter reset, which also answers
    // to R further down the same chain. Neither showed up as a failure
    // anywhere, so each key is exercised here for its documented effect.
    {
        handle_navigation_key('1');
        if(!expect_simulator_state(current_screen == Screen::traffic,
                                   "direct key 1 must open Traffic")) return false;
        handle_navigation_key('X');
        if(!expect_simulator_state(current_screen == Screen::traffic_filter,
                                   "X from Traffic must open the filter")) return false;
        traffic_filter.crc = TrafficCrcPredicate::Valid;
        handle_navigation_key('R');
        if(!expect_simulator_state(!traffic_filter.active(),
                                   "R on Traffic Filter must reset it, not tune the radio")) return false;

        handle_navigation_key('C');
        if(!expect_simulator_state(chat_open,
                                   "C must open Chat")) return false;
        chat_open = false;

        // Put the map back for the assertions that follow, which zoom out in a
        // loop until a node is visible and never terminate anywhere else.
        current_screen = Screen::map;
        field_tab = FieldTab::Map;
        app_shell.closeToAnalyzer();
        build_current_screen();
    }

    // A conversation has to survive a power cycle. The bytes that go into NVS
    // are checked here rather than on the device, where a failed round trip
    // shows up only as an empty chat screen after a reboot with no way to tell
    // whether it saved wrong or loaded wrong.
    {
        const std::size_t saved_count = chat_log_count;
        const std::size_t saved_start = chat_log_start;
        static ChatLine saved_lines[kChatLogCapacity]{};
        std::memcpy(static_cast<void *>(saved_lines), chat_log, sizeof(chat_log));

        chat_log_count = 0;
        chat_log_start = 0;
        chat_push("RANGER", "AT THE GATE", false, 0x1234abcdU, "09:14");
        chat_push("ME", "COPY, TEN MINUTES", true, 0x1234abcdU, "09:15");
        const std::size_t pushed = chat_log_count;

        static char archive[kChatArchiveSize]{};
        const std::size_t encoded = encode_chat_archive(archive, sizeof(archive));

        chat_log_count = 0;
        chat_log_start = 0;
        std::memset(static_cast<void *>(chat_log), 0, sizeof(chat_log));
        const bool decoded = decode_chat_archive(archive, encoded);

        const bool restored =
            decoded && chat_log_count == pushed &&
            std::strcmp(chat_log[0].from, "RANGER") == 0 &&
            std::strcmp(chat_log[0].text, "AT THE GATE") == 0 &&
            chat_log[0].peer == 0x1234abcdU && !chat_log[0].mine &&
            std::strcmp(chat_log[1].text, "COPY, TEN MINUTES") == 0 && chat_log[1].mine;

        // A truncated or foreign blob must be refused, not half-applied.
        const bool rejects_short = !decode_chat_archive(archive, 8U);
        archive[0] = 'X';
        const bool rejects_foreign = !decode_chat_archive(archive, encoded);

        chat_log_count = saved_count;
        chat_log_start = saved_start;
        std::memcpy(static_cast<void *>(chat_log), saved_lines, sizeof(chat_log));

        if(!expect_simulator_state(encoded > 0U && encoded < sizeof(archive),
                                   "two messages must fit in the chat archive")) return false;
        if(!expect_simulator_state(restored,
                                   "a saved chat log must come back line for line")) return false;
        if(!expect_simulator_state(rejects_short,
                                   "a truncated chat archive must be refused")) return false;
        if(!expect_simulator_state(rejects_foreign,
                                   "a chat archive with a foreign magic must be refused")) return false;
    }

    // The history file has to survive what people type and what cards do.
    {
        const std::size_t saved_count = chat_log_count;
        const std::size_t saved_start = chat_log_start;
        static ChatLine saved_lines[kChatLogCapacity]{};
        std::memcpy(static_cast<void *>(saved_lines), chat_log, sizeof(chat_log));
        ChatLine line{};
        line.network = ChatNetwork::MeshCore;
        line.peer = 0x9c41d207U;
        line.mine = true;
        line.pending_id = 0xfeedU;
        std::snprintf(line.from, sizeof(line.from), "A\\n\tB");
        std::memset(line.text, '\\', sizeof(line.text) - 1U);
        static char file[2U * kChatHistoryLineMax]{};
        const std::size_t length = encode_chat_line(line, file, sizeof(file), false);
        std::size_t used = length;
        used += static_cast<std::size_t>(std::snprintf(file + used, sizeof(file) - used,
                                                       "A\t1\tfeed\nM\t1\tgarbage\n"
                                                       "M\t0\tffffffff\t\t\t0\t0\t\tR\tcut off"));
        chat_log_count = 0;
        chat_log_start = 0;
        const std::size_t loaded = load_chat_history(file, used, true);
        const bool whole = length != 0U && loaded == 1U && chat_log_count == 1U &&
                           chat_log[0].acked && chat_log[0].on_card &&
                           chat_log[0].network == ChatNetwork::MeshCore &&
                           std::strcmp(chat_log[0].from, line.from) == 0 &&
                           std::strcmp(chat_log[0].text, line.text) == 0;
        chat_log_count = saved_count;
        chat_log_start = saved_start;
        std::memcpy(static_cast<void *>(chat_log), saved_lines, sizeof(chat_log));
        if(!expect_simulator_state(whole, "chat history must restore a message exactly, apply its "
                                          "receipt, and skip damaged lines")) return false;
    }

    // A finished capture has to lead somewhere. It used to end on the word
    // COMPLETE and a START button, with everything it had just collected
    // reachable only by knowing which other screen to open.
    {
        handle_navigation_key('5');
        if(!expect_simulator_state(current_screen == Screen::survey,
                                   "direct key 5 must open Survey")) return false;
        build_current_screen();
        // The boundaries, against the boxes actually drawn.
        if(!expect_simulator_state(survey_action_screen(8) == Screen::messages &&
                                       survey_action_screen(8 + kSurveyActW - 1) ==
                                           Screen::messages,
                                   "the first capture action must open the message log")) return false;
        if(!expect_simulator_state(survey_action_screen(8 + kSurveyActW + 3) == Screen::traffic,
                                   "the second capture action must open the packet list")) return false;
        if(!expect_simulator_state(survey_action_screen(8 + 2 * (kSurveyActW + 3)) ==
                                       Screen::nodes,
                                   "the third capture action must open the node list")) return false;
        // With no result the row is drawn muted, and must not navigate.
        const bool ready = simulator_live_telemetry.survey().complete &&
                           !simulator_live_telemetry.survey().running;
        handle_touch_tap(50, static_cast<std::uint16_t>(kSurveyActY + 4));
        if(!ready &&
           !expect_simulator_state(current_screen == Screen::survey,
                                   "a survey with no result must not navigate")) return false;
        // And the log itself must build and draw rather than merely compile.
        current_screen = Screen::messages;
        build_current_screen();
        if(!expect_simulator_state(current_screen == Screen::messages,
                                   "the message log must open")) return false;
        // WATCH: open an alert, back out, clear one, and leave by the way in.
        handle_navigation_key('W');
        const std::size_t watched = identity_watch()->alertCount();
        if(!expect_simulator_state(current_screen == Screen::identity && watched == 5U,
                                   "W must open WATCH with the staged findings")) return false;
        handle_navigation_key(LV_KEY_ENTER);
        if(!expect_simulator_state(identity_detail_open, "Enter must open the finding"))
            return false;
        handle_navigation_key(LV_KEY_DOWN);
        handle_navigation_key('A');
        if(!expect_simulator_state(identity_accept_armed && identity_selection == 1U,
                                   "A must ask before accepting a key")) return false;
        handle_navigation_key(LV_KEY_UP);
        if(!expect_simulator_state(!identity_accept_armed,
                                   "moving on must withdraw the question")) return false;
        handle_navigation_key(LV_KEY_ESC);
        if(!expect_simulator_state(!identity_detail_open && current_screen == Screen::identity,
                                   "Back must return to the list")) return false;
        handle_touch_tap(100, static_cast<std::uint16_t>(kEventsFirstY + 4 * kEventsRowH + 6));
        handle_touch_tap(static_cast<std::uint16_t>(kWatchClearX + 4),
                         static_cast<std::uint16_t>(kEventBackY + 4));
        if(!expect_simulator_state(identity_watch()->alertCount() == watched - 1U &&
                                       !identity_detail_open,
                                   "CLEAR must remove the finding it was shown with")) return false;
        handle_navigation_key(LV_KEY_ESC);
        if(!expect_simulator_state(current_screen == Screen::events,
                                   "Back must leave WATCH for Events")) return false;
        handle_touch_tap(static_cast<std::uint16_t>(kWatchChipX + 10), 28);
        if(!expect_simulator_state(current_screen == Screen::identity,
                                   "the chip on Events must open WATCH")) return false;
        // Put back exactly what this block found. The map assertions further
        // down zoom out in a loop until a node is visible, and that loop never
        // terminates if it is left on a screen where "-" is not a zoom key.
        current_screen = Screen::map;
        field_tab = FieldTab::Map;
        app_shell.closeToAnalyzer();
        build_current_screen();
    }
    // Peers sit hundreds of metres out, so at close zoom they are legitimately
    // off screen. Zoom out until at least one is plotted before testing taps.
    int map_node_hit = -1;
    lv_coord_t map_tap_x = 0;
    lv_coord_t map_tap_y = 0;
    while (map_zoom > kMapZoomMin) {
        bool visible = false;
        for (std::size_t index = 0; index < map_hit_count; ++index) {
            if (map_hits[index].node_index >= 0) { visible = true; break; }
        }
        if (visible) break;
        handle_navigation_key('-');
    }
    for (std::size_t index = 0; index < map_hit_count; ++index) {
        if (map_hits[index].node_index >= 0) {
            map_node_hit = map_hits[index].node_index;
            map_tap_x = map_hits[index].x;
            map_tap_y = map_hits[index].y;
            break;
        }
    }
    if(!expect_simulator_state(map_node_hit >= 0,
                               "the map must register at least one tappable node")) return false;
    if (map_node_hit >= 0) {
        // A tap opens the card over the map; the operator keeps their bearings.
        handle_touch_tap(static_cast<std::uint16_t>(map_tap_x),
                         static_cast<std::uint16_t>(map_tap_y));
        if(!expect_simulator_state(map_popup.open && current_screen == Screen::map,
                                   "tapping a map node must open the card, not leave the map")) return false;
        if(!expect_simulator_state(map_popup.node_index == map_node_hit,
                                   "the card must describe the node that was tapped")) return false;
        if(!expect_simulator_state(map_popup.name[0] != '\0',
                                   "the card must name the node")) return false;

        // TELEMETRY goes to the full profile.
        handle_touch_tap(static_cast<std::uint16_t>(kPopTelX + 4),
                         static_cast<std::uint16_t>(kPopBtnY + 4));
        if(!expect_simulator_state(current_screen == Screen::node_detail && !map_popup.open,
                                   "the card's TELEMETRY button must open the node profile")) return false;
        handle_navigation_key(0x08U);
        if(!expect_simulator_state(current_screen == Screen::map,
                                   "Back from a map node profile must return to Map")) return false;

        // MESSAGE goes straight to a conversation with that node.
        handle_touch_tap(static_cast<std::uint16_t>(map_tap_x),
                         static_cast<std::uint16_t>(map_tap_y));
        if(!expect_simulator_state(map_popup.open, "the card must reopen")) return false;
        const std::uint32_t card_id = map_popup.id;
        handle_touch_tap(static_cast<std::uint16_t>(kPopMsgX + 4),
                         static_cast<std::uint16_t>(kPopBtnY + 4));
        if(!expect_simulator_state(chat_open && !map_popup.open,
                                   "the card's MESSAGE button must open chat")) return false;
        if(!expect_simulator_state(chat_active_dest() == card_id,
                                   "chat must be addressed to the node from the card")) return false;
        handle_navigation_key(LV_KEY_LEFT);
        if(!expect_simulator_state(current_screen == Screen::map && !chat_open,
                                   "LEFT must leave Chat for Map and close Chat")) return false;

        // Returning to Map resets the zoom, so the earlier tap point is stale.
        // Find a currently plotted node instead of reusing old coordinates.
        while (map_zoom > kMapZoomMin) {
            bool visible = false;
            for (std::size_t index = 0; index < map_hit_count; ++index) {
                if (map_hits[index].node_index >= 0) { visible = true; break; }
            }
            if (visible) break;
            handle_navigation_key('-');
        }
        lv_coord_t again_x = 0;
        lv_coord_t again_y = 0;
        bool found_again = false;
        for (std::size_t index = 0; index < map_hit_count; ++index) {
            if (map_hits[index].node_index < 0) continue;
            again_x = map_hits[index].x;
            again_y = map_hits[index].y;
            found_again = true;
            break;
        }
        if(!expect_simulator_state(found_again,
                                   "a node must still be plotted after returning to Map")) return false;
        handle_touch_tap(static_cast<std::uint16_t>(again_x),
                         static_cast<std::uint16_t>(again_y));
        if(!expect_simulator_state(map_popup.open, "the card must reopen once more")) return false;
        // A tap on empty map dismisses it.
        handle_touch_tap(6U, 210U);
        if(!expect_simulator_state(!map_popup.open,
                                   "a tap on empty map must dismiss the card")) return false;
    }

    // Zoom must reach far enough to separate two operators standing together.
    while (map_zoom > kMapZoomMin) handle_navigation_key('-');
    if(!expect_simulator_state(map_zoom == kMapZoomMin,
                               "'-' must reach the minimum zoom")) return false;
    while (map_zoom < kMapZoomMax) handle_navigation_key('+');
    if(!expect_simulator_state(map_zoom == kMapZoomMax && kMapZoomMax >= 20,
                               "'+' must reach a zoom deep enough to tell adjacent nodes apart")) return false;

    handle_navigation_key('5');
    if(!expect_simulator_state(current_screen == Screen::survey,
                               "direct key 5 must open Survey")) return false;
    handle_navigation_key(LV_KEY_ENTER);
    if(!expect_simulator_state(simulator_survey_running,
                               "Enter must start a consistent Survey state")) return false;

    const std::uint32_t survey_elapsed_before_conflict =
        simulator_live_telemetry.survey().elapsed_ms;
    handle_navigation_key('2');
    handle_navigation_key(LV_KEY_ENTER);
    if(!expect_simulator_state(!simulator_spectrum_scanning && simulator_survey_running &&
                               !simulator_live_telemetry.capturePaused(),
                               "Spectrum must not take the receiver from an active Survey")) return false;
    advance_simulator_live_data(1000U);
    if(!expect_simulator_state(simulator_live_telemetry.survey().elapsed_ms >
                                   survey_elapsed_before_conflict,
                               "Survey observation time must advance only while RX is available")) {
        return false;
    }
    handle_navigation_key('5');
    handle_navigation_key(LV_KEY_ENTER);
    if(!expect_simulator_state(!simulator_survey_running &&
                               !simulator_live_telemetry.survey().running &&
                               simulator_live_telemetry.survey().elapsed_ms == 0U,
                               "Enter must cancel and discard an incomplete Survey")) return false;

    handle_navigation_key('6');
    handle_navigation_key(LV_KEY_RIGHT);
    if(!expect_simulator_state(app_shell.route() == ShellRoute::Analyzer &&
                               current_screen == Screen::events,
                               "Right from Airtime must preserve the legacy Events position")) return false;
    handle_navigation_key(LV_KEY_ENTER);
    if(!expect_simulator_state(event_detail_open && events_scroll_offset == 0U,
                               "Events Enter must open the full selected message")) return false;
    handle_navigation_key(LV_KEY_DOWN);
    if(!expect_simulator_state(event_detail_open && events_scroll_offset == 1U,
                               "Event Detail Down must move to the next complete event")) return false;
    handle_navigation_key(LV_KEY_ESC);
    if(!expect_simulator_state(!event_detail_open && current_screen == Screen::events,
                               "Event Detail Back must restore the Events list")) return false;
    handle_navigation_key(LV_KEY_RIGHT);
    if(!expect_simulator_state(current_screen == Screen::protocols,
                               "Right from Events must reach Protocols")) return false;
    handle_navigation_key(LV_KEY_RIGHT);
    if(!expect_simulator_state(current_screen == Screen::timeline,
                               "Right from Protocols must reach Timeline")) return false;
    handle_navigation_key(LV_KEY_RIGHT);
    if(!expect_simulator_state(app_shell.route() == ShellRoute::Home,
                               "Right from the last diagnostic must open Home")) return false;
    handle_navigation_key('1');
    handle_navigation_key(LV_KEY_LEFT);
    if(!expect_simulator_state(app_shell.route() == ShellRoute::Home,
                               "Left from the first diagnostic must open Home")) return false;

    std::fprintf(stderr, "Lilyshark simulator interaction test passed\n");
    return true;
}

} // namespace

#endif // !LILYSHARK_DEVICE
