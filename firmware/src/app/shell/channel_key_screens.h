#pragma once

// Adding, renaming and removing a channel key.

#include "../drawing.h"
#include "../layout.h"
#include "channel_keys.h"

namespace {

void build_channel_key_list(lv_obj_t *parent)
{
    const std::size_t rows = channel_key_row_count();
    for(std::size_t index = 0; index < rows; ++index) {
        const lv_coord_t y =
            kSettingsFirstY + static_cast<lv_coord_t>(index) * kChannelKeyRowH;
        const bool selected = index == channel_key_selection;
        if(index < channel_keys.size()) {
            char print[kChannelKeyFingerprintDigits + 1]{};
            (void)channel_keys.fingerprint(index, print, sizeof(print));
            add_pixel_list_row(parent, y, kChannelKeyRowH, channel_keys.name(index), print,
                               selected, theme::cyan());
        } else {
            char held[12]{};
            std::snprintf(held, sizeof(held), "%u OF %u",
                          static_cast<unsigned>(channel_keys.size()),
                          static_cast<unsigned>(channel_keys.capacity()));
            add_pixel_list_row(parent, y, kChannelKeyRowH,
                               channel_keys.full() ? "NO ROOM FOR ANOTHER KEY" : "ADD A KEY",
                               held, selected,
                               channel_keys.full() ? theme::amber() : theme::lime());
        }
    }
    if(channel_keys.empty()) {
        put_label(parent, "THE ANALYZER ALWAYS READS THE CHANNEL EVERY", 10, 60,
                  theme::text_muted(), &font_pixel_6x8);
        put_label(parent, "RADIO SHIPS WITH. A KEY ADDED HERE LETS IT", 10, 72,
                  theme::text_muted(), &font_pixel_6x8);
        put_label(parent, "READ ONE MORE CHANNEL AS WELL.", 10, 84,
                  theme::text_muted(), &font_pixel_6x8);
    }
}

void build_channel_key_actions(lv_obj_t *parent)
{
    const char *name = channel_keys.name(channel_key_action_slot);
    put_clipped_label(parent, name != nullptr ? name : "", 10, 32, 200, theme::pink(),
                      &font_pixel_6x8);
    char print[kChannelKeyFingerprintDigits + 1]{};
    if(channel_keys.fingerprint(channel_key_action_slot, print, sizeof(print))) {
        char line[32]{};
        std::snprintf(line, sizeof(line), "FINGERPRINT %s", print);
        put_label(parent, line, 10, 48, theme::text_muted(), &font_pixel_6x8);
    }
    const char *rows[] = {"RENAME THIS KEY", "REMOVE THIS KEY"};
    for(std::size_t index = 0; index < 2U; ++index) {
        add_pixel_list_row(parent, kChannelKeyActionsFirstY +
                                       static_cast<lv_coord_t>(index) * kChannelKeyActionRowH,
                           kChannelKeyActionRowH, rows[index], "",
                           index == channel_key_action_selection,
                           index == 1U ? theme::fault() : theme::cyan());
    }
    put_label(parent, "THE KEY BYTES ARE NEVER SHOWN OR WRITTEN TO", 10, 150,
              theme::text_muted(), &font_pixel_6x8);
    put_label(parent, "A CAPTURE. THE FINGERPRINT ABOVE IDENTIFIES", 10, 162,
              theme::text_muted(), &font_pixel_6x8);
    put_label(parent, "THE KEY WITHOUT REVEALING IT.", 10, 174,
              theme::text_muted(), &font_pixel_6x8);
}

void build_channel_key_entry(lv_obj_t *parent)
{
    put_label(parent, "TYPE THE CHANNEL KEY", 10, 32, theme::pink(), &font_pixel_6x8);
    put_label(parent, "32 HEX DIGITS, FROM WHOEVER RUNS THE CHANNEL.", 10, 48,
              theme::text_muted(), &font_pixel_6x8);
    draw_outline_rect(parent, 10, 72, 300, 28, theme::pink());
    // Masked: one star per digit entered, an underscore for each still to
    // come. The length is fixed and public, so showing progress reveals
    // nothing, and the digits themselves never reach the framebuffer.
    char masked[kChannelKeyDigitCount + 1U]{};
    for(std::size_t index = 0; index < kChannelKeyDigitCount; ++index) {
        masked[index] = index < channel_key_digit_count ? '*' : '_';
    }
    masked[kChannelKeyDigitCount] = '\0';
    put_label(parent, masked, 62, 82, theme::text(), &font_pixel_6x8);
    char counter[16]{};
    std::snprintf(counter, sizeof(counter), "%u OF 32",
                  static_cast<unsigned>(channel_key_digit_count));
    put_label(parent, counter, 10, 108,
              channel_key_digit_count == kChannelKeyDigitCount ? theme::lime()
                                                               : theme::text_muted(),
              &font_pixel_6x8);
    put_label(parent, "DIGITS 0 TO 9 AND LETTERS A TO F ONLY.", 10, 132,
              theme::text_muted(), &font_pixel_6x8);
    put_label(parent, "BACK DELETES THE LAST DIGIT.", 10, 144, theme::text_muted(),
              &font_pixel_6x8);
    put_label(parent, "ENTER MOVES ON TO NAMING THE KEY.", 10, 156, theme::text_muted(),
              &font_pixel_6x8);
    put_label(parent, "MESHCORE # CHANNEL? JUST TYPE ITS NAME: #TEST", 10, 180,
              theme::lime(), &font_pixel_6x8);
}

/// A MeshCore hashtag channel is its name: the key is worked out from it, so
/// there are no digits to type.
bool channel_key_is_hashtag() noexcept
{
    return !channel_key_renaming && channel_key_digit_count == 0U && channel_key_name[0] == '#';
}

void build_channel_key_name_entry(lv_obj_t *parent)
{
    if(channel_key_is_hashtag()) {
        put_label(parent, "MESHCORE # CHANNEL", 10, 32, theme::pink(), &font_pixel_6x8);
        draw_outline_rect(parent, 10, 72, 300, 28, theme::pink());
        char shown[kChannelKeyNameCapacity + 1U]{};
        std::snprintf(shown, sizeof(shown), "%s_", channel_key_name);
        put_label(parent, shown, 20, 82, theme::text(), &font_pixel_6x8);
        put_label(parent, "ENTER ADDS THE CHANNEL. CAPITALS MATTER.", 10, 120,
                  theme::text_muted(), &font_pixel_6x8);
        put_label(parent, "ANYONE WHO KNOWS THE NAME CAN READ IT.", 10, 132, theme::amber(),
                  &font_pixel_6x8);
        return;
    }
    put_label(parent, channel_key_renaming ? "RENAME THIS KEY" : "NAME THIS KEY", 10, 32,
              theme::pink(), &font_pixel_6x8);
    put_label(parent, "USE THE CHANNEL'S OWN NAME.", 10, 48, theme::amber(),
              &font_pixel_6x8);
    draw_outline_rect(parent, 10, 72, 300, 28, theme::pink());
    char shown[kChannelKeyNameCapacity + 1U]{};
    std::snprintf(shown, sizeof(shown), "%s_", channel_key_name);
    put_label(parent, shown, 20, 82, theme::text(), &font_pixel_6x8);
    put_label(parent, "UP TO 15 LETTERS, DIGITS OR SPACES.", 10, 120, theme::text_muted(),
              &font_pixel_6x8);
    put_label(parent, channel_key_renaming ? "ENTER SAVES THE NEW NAME."
                                           : "ENTER STORES THE KEY UNDER THIS NAME.",
              10, 132, theme::text_muted(), &font_pixel_6x8);
    // Not a preference. Meshtastic hashes the channel's name together with its
    // key into a byte in every header, and stock radios drop a frame whose
    // byte does not match a channel they hold. Reading the channel works under
    // any name; sending on it works only under the right one.
    put_label(parent, "THE NAME IS HASHED INTO EVERY FRAME YOU SEND", 10, 156,
              theme::text_muted(), &font_pixel_6x8);
    put_label(parent, "ON THIS CHANNEL. A WRONG NAME STILL READS THE", 10, 168,
              theme::text_muted(), &font_pixel_6x8);
    put_label(parent, "CHANNEL, BUT NOTHING YOU SEND REACHES IT.", 10, 180,
              theme::text_muted(), &font_pixel_6x8);
}

void build_channel_key_confirm(lv_obj_t *parent)
{
    const char *name = channel_keys.name(channel_key_action_slot);
    char question[48]{};
    std::snprintf(question, sizeof(question), "REMOVE %s?", name != nullptr ? name : "");
    put_label(parent, question, 10, 40, theme::pink(), &font_pixel_6x8);
    const char *rows[] = {"KEEP THIS KEY", "REMOVE THIS KEY"};
    for(std::size_t index = 0; index < 2U; ++index) {
        add_pixel_list_row(parent, kChannelKeyConfirmFirstY +
                                       static_cast<lv_coord_t>(index) * kChannelKeyActionRowH,
                           kChannelKeyActionRowH, rows[index], "",
                           channel_key_remove_confirmed == (index == 1U),
                           index == 1U ? theme::fault() : theme::cyan());
    }
    put_label(parent, "THE DECK WILL STOP READING THAT CHANNEL AND", 10, 156,
              theme::text_muted(), &font_pixel_6x8);
    put_label(parent, "THE KEY WILL HAVE TO BE TYPED AGAIN.", 10, 168, theme::text_muted(),
              &font_pixel_6x8);
}

void build_channel_keys(lv_obj_t *parent)
{
    add_gear_status(parent, "CHANNEL KEYS");
    switch(channel_key_page) {
        case ChannelKeyPage::List: build_channel_key_list(parent); break;
        case ChannelKeyPage::Actions: build_channel_key_actions(parent); break;
        case ChannelKeyPage::EnterKey: build_channel_key_entry(parent); break;
        case ChannelKeyPage::EnterName: build_channel_key_name_entry(parent); break;
        case ChannelKeyPage::ConfirmRemove: build_channel_key_confirm(parent); break;
    }
    draw_back_strip(parent, channel_key_notice[0] != '\0' ? channel_key_notice : nullptr);
}

/// Commits the name being typed: a rename of an existing key, or the new key
/// whose digits are still held. Either way the store is asked first and the
/// preference is written second, so a refused mutation never reaches flash.
void commit_channel_key_name() noexcept
{
    if(channel_key_renaming) {
        char previous[kChannelKeyNameCapacity]{};
        const char *current = channel_keys.name(channel_key_action_slot);
        if(current == nullptr) {
            set_channel_key_notice("NO SUCH KEY");
            channel_key_page = ChannelKeyPage::List;
            return;
        }
        std::snprintf(previous, sizeof(previous), "%s", current);
        const ChannelKeyResult result =
            channel_keys.rename(channel_key_action_slot, channel_key_name);
        if(result != ChannelKeyResult::Ok) {
            set_channel_key_notice(channelKeyResultLabel(result));
            return;
        }
        if(!save_channel_keys()) {
            (void)channel_keys.rename(channel_key_action_slot, previous);
            set_channel_key_notice("NAME NOT SAVED; UNCHANGED");
            return;
        }
        set_channel_key_notice("NAME SAVED");
        channel_key_page = ChannelKeyPage::List;
        return;
    }

    std::uint8_t key[kChannelKeySize]{};
    if(channel_key_is_hashtag()) {
        if(channel_key_name_length < 2U) {
            set_channel_key_notice("TYPE THE CHANNEL'S NAME");
            return;
        }
        ::lilyshark::meshCoreHashtagKey(channel_key_name, key);
    } else if(!parseChannelKeyHex(channel_key_digits, key, sizeof(key))) {
        set_channel_key_notice("KEY MUST BE 32 HEX");
        channel_key_page = ChannelKeyPage::EnterKey;
        return;
    }
    std::size_t slot = 0U;
    const ChannelKeyResult result =
        channel_keys.add(channel_key_name, key, sizeof(key), slot);
    volatile std::uint8_t *scrub = key;
    for(std::size_t index = 0; index < sizeof(key); ++index) scrub[index] = 0U;
    if(result != ChannelKeyResult::Ok) {
        set_channel_key_notice(channelKeyResultLabel(result));
        return;
    }
    if(!save_channel_keys()) {
        (void)channel_keys.remove(slot);
        set_channel_key_notice("KEY NOT SAVED; NOT ADDED");
        channel_key_page = ChannelKeyPage::List;
        wipe_channel_key_digits();
        return;
    }
    wipe_channel_key_digits();
    channel_key_selection = slot;
    channel_key_page = ChannelKeyPage::List;
    set_channel_key_notice("KEY STORED");
}

void remove_selected_channel_key() noexcept
{
    const ChannelKeyResult result = channel_keys.remove(channel_key_action_slot);
    if(result != ChannelKeyResult::Ok) {
        set_channel_key_notice(channelKeyResultLabel(result));
    } else if(!save_channel_keys()) {
        // The key is already gone from memory and it stays gone: a secret the
        // operator asked to destroy must not come back because a write failed.
        set_channel_key_notice("KEY REMOVED BUT NOT SAVED");
    } else {
        set_channel_key_notice("KEY REMOVED");
    }
    channel_key_page = ChannelKeyPage::List;
    if(channel_key_selection >= channel_key_row_count()) {
        channel_key_selection = channel_key_row_count() - 1U;
    }
}

void begin_channel_key_rename() noexcept
{
    const char *current = channel_keys.name(channel_key_action_slot);
    if(current == nullptr) {
        channel_key_page = ChannelKeyPage::List;
        return;
    }
    std::snprintf(channel_key_name, sizeof(channel_key_name), "%s", current);
    channel_key_name_length = std::strlen(channel_key_name);
    channel_key_renaming = true;
    channel_key_page = ChannelKeyPage::EnterName;
    channel_key_notice[0] = '\0';
}

bool handle_channel_keys_key(std::uint32_t key) noexcept
{
    const bool escape = key == LV_KEY_ESC;
    const bool back = key == LV_KEY_BACKSPACE || key == 0x08U;
    const bool enter = key == LV_KEY_ENTER || key == '\r';

    switch(channel_key_page) {
    case ChannelKeyPage::List:
        if(escape || back || key == LV_KEY_LEFT || key == LV_KEY_PREV) {
            close_channel_keys();
            return true;
        }
        if(key == LV_KEY_UP || key == LV_KEY_DOWN) {
            const std::size_t rows = channel_key_row_count();
            channel_key_selection = key == LV_KEY_DOWN
                ? (channel_key_selection + 1U) % rows
                : (channel_key_selection + rows - 1U) % rows;
            channel_key_notice[0] = '\0';
            build_current_screen();
            return true;
        }
        if(enter) {
            if(channel_key_selection < channel_keys.size()) {
                channel_key_action_slot = channel_key_selection;
                channel_key_action_selection = 0U;
                channel_key_page = ChannelKeyPage::Actions;
                channel_key_notice[0] = '\0';
            } else if(channel_keys.full()) {
                set_channel_key_notice(channelKeyResultLabel(ChannelKeyResult::StoreFull));
            } else {
                channel_key_renaming = false;
                channel_key_name[0] = '\0';
                channel_key_name_length = 0U;
                wipe_channel_key_digits();
                channel_key_page = ChannelKeyPage::EnterKey;
                channel_key_notice[0] = '\0';
            }
            build_current_screen();
            return true;
        }
        return true;

    case ChannelKeyPage::Actions:
        if(escape || back) {
            channel_key_page = ChannelKeyPage::List;
            channel_key_notice[0] = '\0';
            build_current_screen();
            return true;
        }
        if(key == LV_KEY_UP || key == LV_KEY_DOWN) {
            channel_key_action_selection = channel_key_action_selection == 0U ? 1U : 0U;
            build_current_screen();
            return true;
        }
        if(enter) {
            if(channel_key_action_selection == 0U) {
                begin_channel_key_rename();
            } else {
                channel_key_remove_confirmed = false;
                channel_key_page = ChannelKeyPage::ConfirmRemove;
            }
            build_current_screen();
            return true;
        }
        return true;

    case ChannelKeyPage::ConfirmRemove:
        if(escape || back) {
            channel_key_page = ChannelKeyPage::Actions;
            build_current_screen();
            return true;
        }
        if(key == LV_KEY_UP || key == LV_KEY_DOWN) {
            channel_key_remove_confirmed = !channel_key_remove_confirmed;
            build_current_screen();
            return true;
        }
        if(enter) {
            if(channel_key_remove_confirmed) {
                remove_selected_channel_key();
            } else {
                channel_key_page = ChannelKeyPage::Actions;
            }
            channel_key_remove_confirmed = false;
            build_current_screen();
            return true;
        }
        return true;

    case ChannelKeyPage::EnterKey:
        if(escape) {
            wipe_channel_key_digits();
            channel_key_page = ChannelKeyPage::List;
            channel_key_notice[0] = '\0';
            build_current_screen();
            return true;
        }
        if(back) {
            if(channel_key_digit_count == 0U) {
                channel_key_page = ChannelKeyPage::List;
            } else {
                channel_key_digits[--channel_key_digit_count] = '\0';
            }
            channel_key_notice[0] = '\0';
            build_current_screen();
            return true;
        }
        if(enter) {
            if(channel_key_digit_count != kChannelKeyDigitCount) {
                set_channel_key_notice("THE KEY NEEDS ALL 32 DIGITS");
            } else {
                channel_key_renaming = false;
                channel_key_name[0] = '\0';
                channel_key_name_length = 0U;
                channel_key_page = ChannelKeyPage::EnterName;
                channel_key_notice[0] = '\0';
            }
            build_current_screen();
            return true;
        }
        if(key >= 32U && key < 127U) {
            const char typed = static_cast<char>(key);
            if(typed == '#' && channel_key_digit_count == 0U) {
                channel_key_renaming = false;
                channel_key_name[0] = '#';
                channel_key_name[1] = '\0';
                channel_key_name_length = 1U;
                channel_key_page = ChannelKeyPage::EnterName;
                channel_key_notice[0] = '\0';
                build_current_screen();
                return true;
            }
            const bool hex = (typed >= '0' && typed <= '9') ||
                             (typed >= 'a' && typed <= 'f') ||
                             (typed >= 'A' && typed <= 'F');
            if(!hex) {
                set_channel_key_notice("DIGITS 0 TO 9 AND A TO F ONLY");
            } else if(channel_key_digit_count == kChannelKeyDigitCount) {
                set_channel_key_notice("THAT IS ALL 32 DIGITS");
            } else {
                channel_key_digits[channel_key_digit_count++] = typed;
                channel_key_digits[channel_key_digit_count] = '\0';
                channel_key_notice[0] = '\0';
            }
            build_current_screen();
            return true;
        }
        return true;

    case ChannelKeyPage::EnterName:
        if(escape) {
            // Cancelling a name must not throw away digits that were typed
            // correctly, so a new key goes back to its entry step.
            channel_key_page = channel_key_renaming ? ChannelKeyPage::Actions
                                                    : ChannelKeyPage::EnterKey;
            channel_key_notice[0] = '\0';
            build_current_screen();
            return true;
        }
        if(back) {
            if(channel_key_name_length == 0U) {
                channel_key_page = channel_key_renaming ? ChannelKeyPage::Actions
                                                        : ChannelKeyPage::EnterKey;
            } else {
                channel_key_name[--channel_key_name_length] = '\0';
            }
            channel_key_notice[0] = '\0';
            build_current_screen();
            return true;
        }
        if(enter) {
            commit_channel_key_name();
            build_current_screen();
            return true;
        }
        if(key >= 32U && key < 127U) {
            if(channel_key_name_length + 1U < sizeof(channel_key_name)) {
                channel_key_name[channel_key_name_length++] = static_cast<char>(key);
                channel_key_name[channel_key_name_length] = '\0';
                channel_key_notice[0] = '\0';
            } else {
                set_channel_key_notice("NAMES STOP AT 15 CHARACTERS");
            }
            build_current_screen();
            return true;
        }
        return true;
    }
    return true;
}

void handle_channel_keys_touch(std::uint16_t x, std::uint16_t y) noexcept
{
    (void)x;
    if(channel_key_page == ChannelKeyPage::List) {
        if(y < static_cast<std::uint16_t>(kSettingsFirstY)) return;
        const std::size_t row = (y - static_cast<std::uint16_t>(kSettingsFirstY)) /
                                static_cast<std::uint16_t>(kChannelKeyRowH);
        if(row >= channel_key_row_count()) return;
        channel_key_selection = row;
        (void)handle_channel_keys_key(LV_KEY_ENTER);
        return;
    }
    if(channel_key_page == ChannelKeyPage::Actions ||
       channel_key_page == ChannelKeyPage::ConfirmRemove) {
        const lv_coord_t first = channel_key_page == ChannelKeyPage::Actions
            ? kChannelKeyActionsFirstY : kChannelKeyConfirmFirstY;
        if(y < static_cast<std::uint16_t>(first)) return;
        const std::size_t row = (y - static_cast<std::uint16_t>(first)) /
                                static_cast<std::uint16_t>(kChannelKeyActionRowH);
        if(row > 1U) return;
        if(channel_key_page == ChannelKeyPage::Actions) {
            channel_key_action_selection = row;
        } else {
            channel_key_remove_confirmed = row == 1U;
        }
        (void)handle_channel_keys_key(LV_KEY_ENTER);
        return;
    }
    // The entry pages are typed, not tapped; a stray touch must not commit a
    // half-entered key.
}

} // namespace
