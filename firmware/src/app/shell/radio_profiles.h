#pragma once

// Choosing a radio profile.

#include "../drawing.h"
#include "../layout.h"
#include "../radio_labels.h"
#include "../state.h"

namespace {

void build_radio_profiles(lv_obj_t * parent)
{
    add_gear_status(parent, "PROFILE");
    const std::size_t selected = app_shell.profileSelection();
    const std::size_t count = builtinProfileCount();
    const RadioProfile &active = shell_active_profile();
    for(std::size_t index = 0; index < count; ++index) {
        const RadioProfile &profile = builtinProfiles()[index];
        char value[24]{};
        std::snprintf(value, sizeof(value), "%.3f  %uK  SF%u",
                      static_cast<double>(profile.center_frequency_hz) / 1000000.0,
                      static_cast<unsigned>(profile.bandwidth_hz / 1000U),
                      profile.spreading_factor);
        const bool is_active = profile.id == active.id;
        char label[16]{};
        std::snprintf(label, sizeof(label), "%s%s", is_active ? "* " : "",
                      home_profile_tag(profile));
        add_pixel_list_row(parent,
                           kSettingsFirstY + static_cast<lv_coord_t>(index) * kSettingsRowH,
                           kSettingsRowH, label, value, index == selected,
                           is_active ? theme::lime() : theme::text_muted());
    }
    draw_back_strip(parent, shell_notice[0] != '\0' ? shell_notice : nullptr);
}

} // namespace
