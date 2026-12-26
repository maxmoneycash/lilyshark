#pragma once

// Which radio profile is in use, and the short names protocols and profiles go by.

#include "state.h"

namespace {

const RadioProfile &shell_active_profile() noexcept
{
#if defined(LILYSHARK_DEVICE)
    return radio_service.activeProfile();
#else
    const std::size_t count = builtinProfileCount();
    return builtinProfiles()[count == 0U ? 0U : simulator_active_profile_index % count];
#endif
}

const char *shell_protocol_name(ProtocolId protocol) noexcept
{
    switch(protocol) {
        case ProtocolId::Meshtastic: return "MESHTASTIC";
        case ProtocolId::MeshCore: return "MESHCORE";
        case ProtocolId::Reticulum: return "RETICULUM / RNODE";
        case ProtocolId::Custom: return "OTHER LORA";
        case ProtocolId::Unknown: default: return "RAW LORA";
    }
}

const char *home_protocol_tag(ProtocolId protocol) noexcept
{
    switch (protocol) {
    case ProtocolId::Meshtastic: return "MESH";
    case ProtocolId::MeshCore: return "MCORE";
    case ProtocolId::Reticulum: return "RNS";
    case ProtocolId::Custom:
    case ProtocolId::Unknown:
    default: return "RF";
    }
}

const char *home_profile_tag(const RadioProfile &profile) noexcept
{
    // These short forms exist because a 320 px row cannot afford the full
    // profile name. They duplicate knowledge builtin_profiles.cpp owns, and
    // that duplication already bit once: profile 4 became the Bay Area
    // preset while this table kept saying RNODE EU, so the picker showed a
    // profile that no longer existed and hid one that did.
    switch (profile.id) {
    case 1: return "US LF";
    case 2: return "MCORE US";
    case 3: return "MCORE LEG";
    case 4: return "BAY MF";
    case 5: return "RNODE US";
    default: return profile.name;
    }
}

} // namespace
