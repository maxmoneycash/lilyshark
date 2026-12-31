#pragma once

// The chat screen: drawing it, typing into it and sending.

#include "../drawing.h"
#include "../layout.h"
#include "../nodes.h"
#include "../shell/channel_keys.h"
#include "../state.h"
#include "log.h"
#include "state.h"
#include "threads.h"

namespace {

lv_coord_t chat_text_width(const ChatLine &line) noexcept
{
    return line.mine ? 248 : 292;
}

lv_coord_t chat_text_height(const ChatLine &line) noexcept
{
    lv_point_t size{};
    lv_text_get_size(&size, line.text, &font_mono_semibold_12, 0, 0, chat_text_width(line),
                     LV_TEXT_FLAG_NONE);
    const lv_coord_t least = font_mono_semibold_12.line_height;
    return size.y > least ? static_cast<lv_coord_t>(size.y) : least;
}

/// A one-line message keeps the fixed row it always had.
lv_coord_t chat_line_height(const ChatLine &line) noexcept
{
    return kChatRowH + chat_text_height(line) - font_mono_semibold_12.line_height;
}

/// How much can be typed here. On a MeshCore channel the deck's own name rides
/// in front of the message and comes out of the same allowance.
std::size_t chat_draft_limit() noexcept
{
    constexpr std::size_t whole = sizeof(chat_draft) - 1U;
    if (chat_network != ChatNetwork::MeshCore || chat_active_thread().node != 0xffffffffU) {
        return whole;
    }
    char name[24]{};
    formatLocalMeshtasticLongName(name, sizeof(name));
    return whole - std::strlen(name) - 2U;
}

void build_chat(lv_obj_t * parent)
{
    chat_sync_key_threads();
    chat_clear_active_unread();
    const ChatPeer thread = chat_active_thread();
    const std::uint32_t dest = thread.node;
    const bool keyed_thread = thread.key_fp[0] != '\0';
    const bool broadcast = dest == 0xffffffffU && !keyed_thread;
#if defined(LILYSHARK_DEVICE)
    add_status_bar(parent, "CHAT");
#else
    add_simulator_live_status_bar(parent, "CHAT");
#endif
    const std::size_t tab0 = chat_tab_first();
    const std::size_t shown = chat_tab_shown();
    const lv_coord_t tab_w = static_cast<lv_coord_t>(320 / shown);
    for (std::size_t index = 0; index < shown; ++index) {
        const std::size_t peer = tab0 + index;
        const lv_coord_t x = static_cast<lv_coord_t>(index) * tab_w;
        const bool selected = peer == chat_peer_index;
        const bool keyed = chat_peers[peer].key_fp[0] != '\0';
        const bool all = chat_peers[peer].node == 0xffffffffU && !keyed;
        const std::uint8_t unread = chat_peers[peer].unread;
        // Amber is this firmware's mark for a result with a caveat attached,
        // and it is already what a keyed line wears. A keyed thread is drawn
        // in it too, so the tab strip says which conversations are the public
        // one and which are channels somebody had to let the operator into.
        const lv_color_t accent = keyed ? theme::amber() : theme::pink();
        if (selected) {
            draw_outline_rect(parent, x + 2, kChatTabY, tab_w - 4, kChatTabH, accent);
        }
        const lv_coord_t name_w = (all && unread == 0U) ? tab_w - 12 : tab_w - 28;
        put_clipped_label(parent, chat_peers[peer].name, x + 6, kChatTabY + 4,
                          name_w > 24 ? name_w : 24,
                          selected ? accent : theme::text_muted(), &font_pixel_6x8);
        if (unread > 0U && !selected) {
            const lv_coord_t badge_x = x + tab_w - 16;
            theme::rect(parent, badge_x, kChatTabY + 3, 12, 10, accent);
            char badge[4]{};
            if (unread < 10U) {
                std::snprintf(badge, sizeof(badge), "%u", static_cast<unsigned>(unread));
            } else {
                std::snprintf(badge, sizeof(badge), "+");
            }
            put_label(parent, badge, badge_x + 3, kChatTabY + 4, theme::on_accent(),
                      &font_pixel_6x8);
        } else if (keyed) {
            put_label(parent, "KEY", x + tab_w - 24, kChatTabY + 4,
                      selected ? accent : theme::text_muted(), &font_pixel_6x8);
        } else if (!all) {
            put_label(parent, "DM", x + tab_w - 20, kChatTabY + 4,
                      selected ? accent : theme::text_muted(), &font_pixel_6x8);
        }
    }
    theme::rule_line(parent, 0, kChatRuleY, 320, 1, theme::pink());

    std::size_t match_slots[kChatLogCapacity]{};
    std::size_t match_count = 0;
    for (std::size_t index = 0; index < chat_log_count; ++index) {
        const std::size_t slot = (chat_log_start + index) % kChatLogCapacity;
        if (!chat_line_belongs_to(chat_log[slot], thread)) continue;
        match_slots[match_count++] = slot;
    }
    // Messages wrap, so how many fit depends on which ones they are. The oldest
    // that fill the screen set how far back the log scrolls.
    const auto height_of = [&](std::size_t index) {
        return chat_line_height(chat_log[match_slots[index]]);
    };
    std::size_t top_screen = 0;
    for (lv_coord_t used = 0; top_screen < match_count; ++top_screen) {
        used += height_of(top_screen);
        if (used > kChatLogH && top_screen > 0U) break;
    }
    const std::size_t max_off = match_count - top_screen;
    if (chat_scroll_offset > max_off) chat_scroll_offset = max_off;
    const std::size_t last = match_count - chat_scroll_offset;
    std::size_t first = last;
    lv_coord_t shown_height = 0;
    while (first > 0U) {
        const lv_coord_t next = height_of(first - 1U);
        if (shown_height + next > kChatLogH && first < last) break;
        shown_height += next;
        --first;
    }
    const std::size_t visible = last - first;
    theme::rect(parent, 0, kChatOlderY + 1, 320, kChatOlderH - 1, lv_color_hex(0x050808));
    if (match_count > visible) {
        char older[20]{};
        std::snprintf(older, sizeof(older), "%u OLDER",
                      static_cast<unsigned>(first));
        put_label(parent, first > 0U ? older : "NEWEST", 8, kChatOlderY + 4,
                  theme::text_muted(), &font_pixel_6x8);
        // "UP"/"DOWN" described the key, not the result. These say where they
        // take you, and the boxes are the actual tap targets.
        draw_outline_rect(parent, kChatOlderBtnX, kChatOlderY + 1, kChatOlderBtnW,
                          kChatOlderH - 2, theme::pink());
        put_label(parent, "OLDER", kChatOlderBtnX + 7, kChatOlderY + 4, theme::pink(),
                  &font_pixel_6x8);
        draw_outline_rect(parent, kChatNewerBtnX, kChatOlderY + 1, kChatNewerBtnW,
                          kChatOlderH - 2, theme::pink());
        put_label(parent, "NEWER", kChatNewerBtnX + 7, kChatOlderY + 4, theme::pink(),
                  &font_pixel_6x8);
    }
    if (chat_peer_count > shown) {
        char extra[8]{};
        std::snprintf(extra, sizeof(extra), "+%u",
                      static_cast<unsigned>(chat_peer_count - shown));
        put_label(parent, extra, 148, kChatOlderY + 4, theme::pink(), &font_pixel_6x8);
    }
    // "TO ALL" said what the selected tab already says -- EVERYONE means
    // broadcast, a node name means direct. This row now carries the one thing
    // the chat screen could not tell you: how well the last thing from this
    // peer actually arrived. Home earns its density the same way.
    //
    // A keyed thread spends the same corner on something its operator needs
    // more than signal strength: the fingerprint of the key that will seal
    // what they type. Signal there would be a lie anyway -- the newest frame
    // the radio heard is almost never one that channel's key opened, and no
    // cheap walk can tell which were, because the answer costs a decryption
    // per frame and this screen redraws on every keystroke.
    char link[16]{};
    if (keyed_thread) {
        std::snprintf(link, sizeof(link), "KEY %s", thread.key_fp);
    } else
#if defined(LILYSHARK_DEVICE)
    {
        // Walked directly rather than through collect_live_nodes, which visits
        // all 64 stored frames and AES-decrypts every default-key Meshtastic
        // payload among them. This screen redraws on every keystroke while a
        // message is being typed, and SNR lives in the RF metadata beside the
        // frame -- no payload needs opening to read it.
        const auto &store = capture_runtime.frames();
        const FrameRecord *heard = nullptr;
        const ::lilyshark::MeshCoreContact *person =
            chat_network == ChatNetwork::MeshCore && !broadcast && meshcore_chat() != nullptr
                ? meshcore_chat()->contact(dest) : nullptr;
        for (std::size_t offset = 0; offset < store.size(); ++offset) {
            const FrameRecord *record = store.newest(offset);
            if (record == nullptr) continue;
            if (!frameIsFromAnotherNode(*record)) continue;
            if (!record->decoded.hasField(FieldSource)) continue;
            if (!broadcast && record->decoded.source != dest) continue;
            // newest() walks newest first, so the first match is the newest.
            heard = record;
            break;
        }
        if (person != nullptr && person->has_signal) {
            std::snprintf(link, sizeof(link), "SNR %+.1f",
                          static_cast<double>(person->snr_db_x10) / 10.0);
        } else if (heard != nullptr) {
            std::snprintf(link, sizeof(link), "SNR %+.1f",
                          static_cast<double>(heard->raw.rf.snr_db_x10) / 10.0);
        } else {
            std::snprintf(link, sizeof(link), "NO SIGNAL");
        }
    }
#else
    {
        std::snprintf(link, sizeof(link), "SNR %s", broadcast ? "-8.6" : "-12.7");
    }
#endif
    {
        const lv_coord_t link_w = static_cast<lv_coord_t>(std::strlen(link) * 6);
        put_label(parent, link, 314 - link_w, kChatOlderY + 4,
                  keyed_thread ? theme::amber()
                               : (std::strcmp(link, "NO SIGNAL") == 0 ? theme::text_muted()
                                                                      : theme::lime()),
                  &font_pixel_6x8);
    }
    theme::rule_line(parent, 0, kChatOlderY + kChatOlderH, 320, 1, theme::pink());

    if (visible == 0U) {
        const lv_color_t accent = keyed_thread ? theme::amber() : theme::pink();
        draw_outline_rect(parent, 16, 78, 288, 86, accent);
        put_label(parent, "NO MESSAGES YET", 28, 94, accent, &font_pixel_6x8);
        // Who will see it, said in full. A keyed channel is private from the
        // rest of the air and not private within itself, and an operator who
        // reads "private" as "only this person" would be wrong in the
        // direction that costs something.
        char audience[48]{};
        if (keyed_thread) {
            std::snprintf(audience, sizeof(audience), "EVERYONE WITH THE %s KEY WILL SEE THIS.",
                          thread.name);
        } else {
            std::snprintf(audience, sizeof(audience), "%s",
                          broadcast ? "EVERYONE ON THIS CHANNEL WILL SEE THIS."
                                    : "ONLY THIS NODE WILL SEE THIS.");
        }
        put_clipped_label(parent, audience, 28, 116, 268, theme::text_muted(),
                          &font_pixel_6x8);
        put_label(parent, "TYPE, THEN PRESS ENTER TO SEND.", 28, 132,
                  theme::text_muted(), &font_pixel_6x8);
    } else {
        // A short conversation settles on the bottom of the log, against the
        // box you type in, the way every messaging app puts it. Top-aligning
        // left a band of dead space between the newest message and the cursor
        // and made a live channel look abandoned.
        lv_coord_t y = kChatMsgY + (shown_height < kChatLogH ? kChatLogH - shown_height : 0);
        for (std::size_t index = 0; index < visible; ++index) {
            const ChatLine &line = chat_log[match_slots[first + index]];
            const lv_coord_t row_height = chat_line_height(line);
            // Your own lines are indented and edged in pink, theirs are flush
            // left and edged in cyan. The only mark before was an 8 px bar at
            // the far right, which reads as a scrollbar, so a conversation
            // looked like one voice talking to itself.
            const lv_coord_t text_x = line.mine ? 58 : 14;
            const lv_coord_t text_w = chat_text_width(line);
            // Both markers hug their own text now. The pink one sat at x=310,
            // hard against the right edge -- exactly where a scrollbar lives --
            // so a run of your own messages read as a scrollbar rather than as
            // you speaking.
            // Equal to keyed_thread for every line drawn here, because a
            // thread is matched on its key fingerprint -- read it as the
            // assertion that no unkeyed line can appear inside a keyed
            // conversation, or the reverse.
            const bool keyed = line.key_fp[0] != '\0';
            theme::rect(parent, line.mine ? 46 : 4, y, 6, row_height - 2,
                        keyed ? theme::amber()
                              : (line.mine ? theme::pink()
                                           : (line.via_net ? theme::amber() : theme::cyan())));
            // The destination is already stated once above the log; repeating
            // ALL or PRIVATE on every line was noise, and the operator's own
            // call sign told them nothing they did not know.
            // DELIVERED appears once the peer's radio confirms the exact
            // packet; a pending direct message shows nothing extra, because
            // absence of confirmation is not an error worth shouting about.
            const char *delivery = line.mine && line.acked ? "  DELIVERED" : "";
            // A message relayed over the internet is real traffic somebody
            // else heard -- but it never crossed this radio, and the line has
            // to say so where the eye already is.
            const char *route = line.via_net ? "  VIA NET" : "";
            // The key's name used to ride on every line's header, because a
            // keyed message sat in the public thread and had to disown it
            // there. It has its own thread now, titled by the key and stamped
            // with that key's fingerprint above the log, so repeating the name
            // on every row would cost the width of a message to say what the
            // tab already says once.
            // Consecutive messages from one speaker are a single turn, so the
            // name belongs on the first of them only. Five rows each captioned
            // YOU said nothing, five times over, and cost half the log's
            // height to say it.
            const ChatLine *previous =
                index > 0U ? &chat_log[match_slots[first + index - 1U]] : nullptr;
            const bool same_speaker =
                previous != nullptr && previous->mine == line.mine &&
                (line.mine || std::strcmp(previous->from, line.from) == 0);
            const bool header = !same_speaker || delivery[0] != '\0' || route[0] != '\0';
            if (header) {
                char who[64]{};
                if (line.when[0] != '\0') {
                    std::snprintf(who, sizeof(who), "%s  %s%s%s", line.when,
                                  line.mine ? "YOU" : line.from, delivery, route);
                } else {
                    std::snprintf(who, sizeof(who), "%s%s%s",
                                  line.mine ? "YOU" : line.from, delivery, route);
                }
                if (keyed) {
                    // A named key can outrun the row, so this header clips
                    // instead of spilling across the message beside it.
                    put_clipped_label(parent, who, text_x, y, text_w, theme::amber(),
                                      &font_pixel_6x8);
                } else {
                    put_label(parent, who, text_x, y,
                              line.mine ? theme::pink() : theme::cyan(), &font_pixel_6x8);
                }
            }
            lv_obj_t *text = put_clipped_label(parent, line.text, text_x,
                                               header ? y + 11 : y + 5, text_w, theme::text(),
                                               &font_mono_semibold_12);
            lv_label_set_long_mode(text, LV_LABEL_LONG_WRAP);
            lv_obj_set_height(text, chat_text_height(line));
            y += row_height;
        }
    }
    if (chat_tx_failed || std::strstr(shell_notice, "TX FAILED") != nullptr) {
        theme::rect(parent, 4, 184, 312, 12, lv_color_hex(0x180808));
        put_label(parent, "TX FAILED", 10, 185, theme::fault(), &font_pixel_6x8);
    }
    // The compose box wears the thread's colour, so the answer to "what will
    // this go out under" is visible at the exact place the operator is
    // looking while typing it.
    const lv_color_t compose = keyed_thread ? theme::amber() : theme::pink();
    draw_outline_rect(parent, 4, 196, 248, 26, compose);
    put_label(parent, ">", 10, 203, compose, &font_pixel_6x8);
    put_clipped_label(parent,
                      chat_draft[0] == '\0' ? "TYPE A MESSAGE"
                                            : chat_draft + (chat_draft_len > 27U
                                                                ? chat_draft_len - 27U : 0U),
                      22, 203, 200,
                      chat_draft[0] == '\0' ? theme::text_muted() : theme::text(),
                      chat_draft[0] == '\0' ? &font_pixel_6x8 : &font_mono_semibold_12);
    if (chat_draft_len > 0U) {
        const unsigned left = static_cast<unsigned>(
            chat_draft_limit() > chat_draft_len ? chat_draft_limit() - chat_draft_len : 0U);
        char remain[4]{};
        std::snprintf(remain, sizeof(remain), "%u", left);
        const lv_coord_t remain_w = static_cast<lv_coord_t>(std::strlen(remain) * 6);
        put_label(parent, remain, 244 - remain_w, 204,
                  left < 10U ? theme::pink() : theme::text_muted(), &font_pixel_6x8);
    }
    draw_outline_rect(parent, kChatSendX, kChatSendY, kChatSendW, kChatSendH, compose);
    put_label(parent, "SEND", kChatSendX + 16, kChatSendY + 9, compose, &font_pixel_6x8);
}

void send_chat_draft() noexcept
{
    if (chat_draft_len == 0) return;
    chat_sync_key_threads();
    const ChatPeer thread = chat_active_thread();
    const std::uint32_t dest = thread.node;

    // Resolve the thread's key before anything is transmitted or logged. A
    // keyed thread whose key has been removed since it was opened cannot fall
    // back to the default one: that is precisely the send that would put a
    // private conversation on the public channel, which is why keyed text was
    // kept out of Chat until this call existed.
    MeshtasticChannelSeal seal{};
    if (thread.key_fp[0] != '\0') {
        if (!channel_key_for_fingerprint(thread.key_fp, seal.key, seal.name)) {
            chat_tx_failed = true;
            std::snprintf(shell_notice, sizeof(shell_notice), "KEY GONE; NOT SENT");
            return;
        }
        seal.fingerprint = thread.key_fp;
    }
#if defined(LILYSHARK_DEVICE)
    if (chat_network == ChatNetwork::MeshCore) {
        const char *failure = ::transmit_meshcore_text(chat_draft, dest, seal);
        if (failure != nullptr) {
            chat_tx_failed = true;
            std::snprintf(shell_notice, sizeof(shell_notice), "TX FAILED");
            Serial.printf("Lilyshark MeshCore message not sent: %s\n", failure);
            return;
        }
    } else if (!::transmit_meshtastic(MeshtasticPort::TextMessage, chat_draft, dest, seal)) {
        chat_tx_failed = true;
        std::snprintf(shell_notice, sizeof(shell_notice), "TX FAILED");
        return;
    }
#else
    chat_push("ME", chat_draft, true, dest, nullptr, 0U, false, seal.name, seal.fingerprint);
#endif
    chat_tx_failed = false;
    if (std::strstr(shell_notice, "TX FAILED") != nullptr) shell_notice[0] = '\0';
    chat_draft[0] = '\0';
    chat_draft_len = 0;
    chat_scroll_offset = 0;
}

bool handle_chat_key(std::uint32_t key) noexcept
{
    if (key == LV_KEY_ESC ||
        ((key == LV_KEY_BACKSPACE || key == 8U) && chat_draft_len == 0)) {
        open_field_tab(FieldTab::Lily);
        return true;
    }
    if (key == '\t') {
        chat_cycle_dest(1);
        build_current_screen();
        return true;
    }
    if (key == LV_KEY_UP) {
        ++chat_scroll_offset;
        build_current_screen();
        return true;
    }
    if (key == LV_KEY_DOWN) {
        if (chat_scroll_offset > 0U) --chat_scroll_offset;
        build_current_screen();
        return true;
    }
    if (key == LV_KEY_LEFT || key == LV_KEY_PREV) {
        open_field_tab(FieldTab::Map);
        return true;
    }
    if (key == LV_KEY_RIGHT || key == LV_KEY_NEXT) {
        open_field_tab(FieldTab::Radio);
        return true;
    }
    if (key == LV_KEY_BACKSPACE || key == 8U) {
        if (chat_draft_len > 0) {
            chat_draft[--chat_draft_len] = '\0';
            chat_tx_failed = false;
            build_current_screen();
        }
        return true;
    }
    if (key == LV_KEY_ENTER || key == '\r') {
        send_chat_draft();
        build_current_screen();
        return true;
    }
    if (key >= 32 && key < 127 && chat_draft_len < chat_draft_limit()) {
        chat_draft[chat_draft_len++] = static_cast<char>(key);
        chat_draft[chat_draft_len] = '\0';
        chat_tx_failed = false;
        build_current_screen();
        return true;
    }
    return key < 256;
}

} // namespace
