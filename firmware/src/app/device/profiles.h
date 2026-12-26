#pragma once

// Changing the radio's profile while it runs.

#if defined(LILYSHARK_DEVICE)

#include "../current_screen.h"
#include "../event_log.h"
#include "../state.h"
#include "link_output.h"
#include "storage.h"

namespace {

bool apply_builtin_profile(std::size_t candidate_index) noexcept
{
    const std::size_t count = builtinProfileCount();
    if(count == 0U) return false;
    candidate_index %= count;
    const RadioProfile &next = builtinProfiles()[candidate_index];
    if(app_settings.simulate_mode) {
        std::snprintf(shell_notice, sizeof(shell_notice), "TURN OFF SIM / PROFILE UNCHANGED");
        record_runtime_event(RuntimeEventSeverity::Warning, RuntimeEventType::Profile,
                             "Radio profile changes require Simulate mode off");
        return false;
    }
    const bool ready = radio_service.setProfile(next);
    if(ready) {
        active_profile_index = candidate_index;
        const bool saved = save_active_profile();
        if(!saved) {
            std::snprintf(shell_notice, sizeof(shell_notice), "PROFILE ACTIVE / SAVE FAILED");
            Serial.println("Lilyshark profile settings were not saved");
        } else {
            std::snprintf(shell_notice, sizeof(shell_notice), "LISTENING / %s", next.name);
        }
        char message[80]{};
        if(saved) {
            std::snprintf(message, sizeof(message), "%s active at %.3f MHz", next.name,
                          static_cast<double>(next.center_frequency_hz) / 1000000.0);
        } else {
            std::snprintf(message, sizeof(message), "%s active, but preset was not saved",
                          next.name);
        }
        record_runtime_event(saved ? RuntimeEventSeverity::Success
                                   : RuntimeEventSeverity::Error,
                             RuntimeEventType::Profile, message);
    } else {
        std::snprintf(shell_notice, sizeof(shell_notice), "PROFILE FAILED / ERROR %d",
                      radio_service.status().last_profile_error);
        char message[80]{};
        std::snprintf(message, sizeof(message), "%s failed with radio error %d", next.name,
                      radio_service.status().last_profile_error);
        record_runtime_event(RuntimeEventSeverity::Error, RuntimeEventType::Profile, message);
    }
    update_live_radio_label();
    Serial.printf("Lilyshark profile: %s (%s, error %d)\n", next.name,
                  ready ? "listening" : "failed",
                  ready ? radio_service.status().last_error
                        : radio_service.status().last_profile_error);
    return ready;
}

void apply_tuned_profile(const RadioProfile &candidate, const char *action) noexcept
{
    if(app_settings.simulate_mode) {
        Serial.printf("Lilyshark profile tune blocked in Simulate mode: %s\n", action);
        record_runtime_event(RuntimeEventSeverity::Warning, RuntimeEventType::Profile,
                             "Radio tuning requires Simulate mode off");
        return;
    }
    const RadioProfile &current = radio_service.activeProfile();
    if(candidate.center_frequency_hz == current.center_frequency_hz &&
       candidate.bandwidth_hz == current.bandwidth_hz &&
       candidate.spreading_factor == current.spreading_factor &&
       candidate.coding_rate_denominator == current.coding_rate_denominator &&
       candidate.preamble_symbols == current.preamble_symbols &&
       candidate.frequency_tuning_policy == current.frequency_tuning_policy &&
       candidate.frequency_slot == current.frequency_slot) {
        Serial.printf("Lilyshark profile tune ignored: %s\n", action);
        return;
    }
    if(!isSupportedTunedProfile(candidate)) {
        Serial.printf("Lilyshark profile tune rejected: %s would leave supported limits\n", action);
        return;
    }

    const bool ready = radio_service.setProfile(candidate);
    const bool saved = ready && save_active_profile();
    if(ready && !saved) {
        Serial.println("Lilyshark profile settings were not saved");
    }
    char event_message[80]{};
    const char *result = !ready ? "Tune failed" :
                         (saved ? "Tune applied" : "Tune active / save failed");
    std::snprintf(event_message, sizeof(event_message), "%s: %.3f MHz BW %.1f SF%u CR4/%u",
                  result, static_cast<double>(candidate.center_frequency_hz) / 1000000.0,
                  static_cast<double>(candidate.bandwidth_hz) / 1000.0,
                  candidate.spreading_factor, candidate.coding_rate_denominator);
    record_runtime_event(!ready ? RuntimeEventSeverity::Error :
                         (saved ? RuntimeEventSeverity::Success : RuntimeEventSeverity::Warning),
                         RuntimeEventType::Profile, event_message);
    update_live_radio_label();
    Serial.printf("Lilyshark profile %s: %.3f MHz, BW %.1f kHz, SF%u, CR 4/%u (%s, error %d)\n",
                  action,
                  static_cast<double>(candidate.center_frequency_hz) / 1000000.0,
                  static_cast<double>(candidate.bandwidth_hz) / 1000.0,
                  candidate.spreading_factor, candidate.coding_rate_denominator,
                  ready ? "listening" : "failed",
                  ready ? radio_service.status().last_error
                        : radio_service.status().last_profile_error);
    build_current_screen();
}

} // namespace

#endif // LILYSHARK_DEVICE
