#pragma once

// What is being recorded, in the words Home and Storage use.

#include "../state.h"

namespace {

bool capture_session_active() noexcept
{
#if defined(LILYSHARK_DEVICE)
    return native_capture_recording || pcap_recording;
#else
    return app_settings.capture_enabled;
#endif
}

bool capture_data_recording() noexcept
{
#if defined(LILYSHARK_DEVICE)
    if(app_settings.simulate_mode) return native_capture_recording;
    const bool compatible_pcap = pcap_recording &&
                                 last_pcap_result != PcapWriteResult::InvalidBandwidth;
    return native_capture_recording || compatible_pcap;
#else
    return app_settings.capture_enabled;
#endif
}

const char *capture_summary_value() noexcept
{
#if defined(LILYSHARK_DEVICE)
    if(app_settings.simulate_mode) {
        if(native_capture_recording) return "SIM LSCAP";
        return app_settings.capture_enabled ? "SIM RETRY" : "OFF";
    }
    const bool compatible_pcap = pcap_recording &&
                                 last_pcap_result != PcapWriteResult::InvalidBandwidth;
    if(native_capture_recording && compatible_pcap) return "LSCAP + PCAP";
    if(native_capture_recording) return "LSCAP ONLY";
    if(compatible_pcap) return "PCAP ONLY";
    if(pcap_recording) return "PCAP LIMIT";
    return app_settings.capture_enabled ? "RETRY NEEDED" : "OFF";
#else
    return app_settings.capture_enabled ? "RECORDING" : "OFF";
#endif
}

lv_color_t capture_summary_color() noexcept
{
#if defined(LILYSHARK_DEVICE)
    if(app_settings.simulate_mode) {
        return native_capture_recording ? theme::lime() :
               (app_settings.capture_enabled ? theme::amber() : theme::text_muted());
    }
    const bool compatible_pcap = pcap_recording &&
                                 last_pcap_result != PcapWriteResult::InvalidBandwidth;
    if(native_capture_recording && compatible_pcap) return theme::lime();
    if(native_capture_recording || compatible_pcap || pcap_recording ||
       app_settings.capture_enabled) {
        return theme::amber();
    }
    return theme::text_muted();
#else
    return app_settings.capture_enabled ? theme::lime() : theme::text_muted();
#endif
}

} // namespace
