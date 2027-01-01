#pragma once

// Adding a line to the chat log.

#include "../state.h"
#include "history.h"
#include "state.h"
#include "threads.h"

namespace {

void chat_push(const char *from, const char *text, bool mine,
               std::uint32_t peer = 0xffffffffU, const char *when = nullptr,
               std::uint32_t pending_id = 0, bool via_net = false,
               const char *key_name = nullptr,
               const char *key_fingerprint = nullptr) noexcept
{
    if (from == nullptr || text == nullptr || text[0] == '\0') return;
    // The threads have to exist before a line can be filed into one, and a key
    // added while the operator was on another screen is exactly when a keyed
    // message arrives.
    chat_sync_key_threads();
    const std::size_t slot = (chat_log_start + chat_log_count) % kChatLogCapacity;
    ChatLine &line = chat_log[slot];
    line = ChatLine{};
    line.network = chat_network;
    chat_card_dirty = true;
    line.pending_id = pending_id;
    line.acked = false;
    line.via_net = via_net;
    std::snprintf(line.key_name, sizeof(line.key_name), "%s",
                  key_name != nullptr ? key_name : "");
    std::snprintf(line.key_fp, sizeof(line.key_fp), "%s",
                  key_fingerprint != nullptr ? key_fingerprint : "");
    std::snprintf(line.from, sizeof(line.from), "%.15s", from);
    std::snprintf(line.text, sizeof(line.text), "%s", text);
    if (when != nullptr && when[0] != '\0') {
        std::snprintf(line.when, sizeof(line.when), "%.5s", when);
    } else {
        line.when[0] = '\0';
    }
    line.peer = peer;
    line.mine = mine;
    if (chat_log_count < kChatLogCapacity) {
        ++chat_log_count;
    } else {
        chat_log_start = (chat_log_start + 1U) % kChatLogCapacity;
    }
#if defined(LILYSHARK_DEVICE)
    chat_log_dirty = true;
    chat_log_save_due_ms = millis() + kChatSaveDebounceMs;
#endif
    // A keyed line is filed under its channel, not under whoever sent it: the
    // reply to it goes back on that channel, so a per-sender thread would be a
    // Send button aimed somewhere the message never came from.
    if (!mine && line.key_fp[0] == '\0' && peer != 0U && peer != 0xffffffffU) {
        chat_remember_peer(peer, from);
    }
    if (!mine && !(chat_open && chat_line_belongs_to(line, chat_active_thread()))) {
        for (std::size_t index = 0; index < chat_peer_count; ++index) {
            if (!chat_line_belongs_to(line, chat_peers[index])) continue;
            if (chat_peers[index].unread < 99U) ++chat_peers[index].unread;
            break;
        }
    }
    chat_sync_unread();
#if defined(LILYSHARK_DEVICE)
    if (chat_open) live_data_dirty = true;
#endif
}

/// The other end has it.
bool chat_mark_delivered(ChatNetwork network, std::uint32_t id) noexcept
{
    if (id == 0U) return false;
    for (std::size_t index = 0; index < chat_log_count; ++index) {
        ChatLine &line = chat_log[(chat_log_start + index) % kChatLogCapacity];
        if (!line.mine || line.acked || line.pending_id != id || line.network != network) continue;
        line.acked = true;
        line.receipt_unsaved = line.on_card;
        chat_card_dirty = true;
#if defined(LILYSHARK_DEVICE)
        live_data_dirty = true;
        chat_log_dirty = true;
        chat_log_save_due_ms = millis() + kChatSaveDebounceMs;
#endif
        return true;
    }
    return false;
}

} // namespace
