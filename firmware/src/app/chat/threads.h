#pragma once

// Which conversation a line belongs to, and moving between conversations.

#include "../layout.h"
#include "state.h"

namespace {

/// The thread the operator is looking at. EVERYONE stands in for an empty
/// list, which is the same public thread the deck boots with.
const ChatPeer &chat_active_thread() noexcept
{
    static const ChatPeer everyone{};
    if (chat_peer_count == 0U) return everyone;
    if (chat_peer_index >= chat_peer_count) chat_peer_index = 0;
    const ChatPeer &thread = chat_peers[chat_peer_index];
    // Every path that changes conversation -- the TAB key, a tap on the tab
    // strip, and the rebuild that drops you back to EVERYONE when a key is
    // removed -- ends up here. Enforcing the draft binding at the accessor
    // rather than at each of those means a path added later cannot forget it,
    // and forgetting it means a message going to the wrong audience.
    chat_forget_draft_on_thread_change(thread.node, thread.key_fp);
    return thread;
}

std::uint32_t chat_active_dest() noexcept
{
    return chat_active_thread().node;
}

/// A thread's identity is the node it addresses AND the key it is sealed
/// under, never one without the other. Comparing both is what keeps the
/// public EVERYONE thread and a keyed broadcast thread apart: they share a
/// destination and differ only in the key, so a comparison on node alone
/// would pour a private channel into the public conversation.
bool chat_line_belongs_to(const ChatLine &line, const ChatPeer &thread) noexcept
{
    return line.network == chat_network && line.peer == thread.node &&
           std::strcmp(line.key_fp, thread.key_fp) == 0;
}

/// Index of the first direct-message thread. EVERYONE holds slot 0 and the
/// stored keys hold the run of slots after it, which `chat_sync_key_threads`
/// maintains, so everything from here on is a person.
std::size_t chat_first_dm_index() noexcept
{
    std::size_t index = 1U;
    while (index < chat_peer_count && chat_peers[index].key_fp[0] != '\0') ++index;
    return index;
}

void chat_remember_peer(std::uint32_t node, const char *name) noexcept
{
    if (node == 0U || node == 0xffffffffU ||
        (chat_network == ChatNetwork::Meshtastic && node == localMeshtasticNodeNum())) {
        return;
    }
    for (std::size_t index = 0; index < chat_peer_count; ++index) {
        if (chat_peers[index].node != node) continue;
        if (name != nullptr && name[0] != '\0') {
            std::snprintf(chat_peers[index].name, sizeof(chat_peers[index].name), "%.15s",
                          name);
        }
        return;
    }
    if (chat_peer_count >= kChatPeerCapacity) {
        // Somebody has to go: the oldest correspondent, never EVERYONE and
        // never a keyed channel, and nobody this deck has a conversation with
        // while there is a stranger to drop instead.
        const std::size_t first = chat_first_dm_index();
        if (first >= kChatPeerCapacity) return;
        std::size_t leaving = first;
        for (std::size_t index = first; index < chat_peer_count; ++index) {
            bool talked = index == chat_peer_index;
            for (std::size_t line = 0; line < chat_log_count && !talked; ++line) {
                talked = chat_line_belongs_to(
                    chat_log[(chat_log_start + line) % kChatLogCapacity], chat_peers[index]);
            }
            if (talked) continue;
            leaving = index;
            break;
        }
        if (chat_peer_index > leaving) --chat_peer_index;
        for (std::size_t index = leaving; index + 1U < chat_peer_count; ++index) {
            chat_peers[index] = chat_peers[index + 1U];
        }
        chat_peer_count = kChatPeerCapacity - 1U;
        if (chat_peer_index >= chat_peer_count) chat_peer_index = 0;
    }
    ChatPeer &peer = chat_peers[chat_peer_count++];
    peer = ChatPeer{};
    peer.node = node;
    if (name != nullptr && name[0] != '\0') {
        std::snprintf(peer.name, sizeof(peer.name), "%.15s", name);
    } else {
        std::snprintf(peer.name, sizeof(peer.name), "%04X",
                      static_cast<unsigned>(node & 0xffffU));
    }
}

/// Rebuild the direct-message threads from the messages themselves, so there is
/// no second list to fall out of step with them.
void chat_remember_peers_from_log() noexcept
{
    for (std::size_t index = 0; index < chat_log_count; ++index) {
        const ChatLine &line = chat_log[(chat_log_start + index) % kChatLogCapacity];
        if (line.network != chat_network || line.key_fp[0] != '\0') continue;
        chat_remember_peer(line.peer, line.mine ? nullptr : line.from);
    }
}

void open_chat_with_node(std::uint32_t id, const char *name) noexcept
{
    chat_remember_peer(id, name);
    for (std::size_t index = 0; index < chat_peer_count; ++index) {
        if (chat_peers[index].node != id) continue;
        chat_peer_index = index;
        break;
    }
    open_field_tab(FieldTab::Chat);
}

bool activate_node_detail_action(bool open_chat) noexcept;

std::size_t chat_tab_first() noexcept
{
    if (chat_peer_count <= kChatTabVisible) return 0U;
    if (chat_peer_index + 1U <= kChatTabVisible) return 0U;
    return chat_peer_index + 1U - kChatTabVisible;
}

std::size_t chat_tab_shown() noexcept
{
    if (chat_peer_count == 0U) return 1U;
    return chat_peer_count < kChatTabVisible ? chat_peer_count : kChatTabVisible;
}

void chat_cycle_dest(int step) noexcept
{
    if (chat_peer_count == 0U) return;
    const std::size_t count = chat_peer_count;
    chat_peer_index = static_cast<std::size_t>(
        (static_cast<int>(chat_peer_index) + step + static_cast<int>(count)) %
        static_cast<int>(count));
    chat_scroll_offset = 0;
}

void chat_sync_unread() noexcept
{
    std::uint16_t total = 0;
    for (std::size_t index = 0; index < chat_peer_count; ++index) {
        total = static_cast<std::uint16_t>(total + chat_peers[index].unread);
    }
    chat_unread = total > 99U ? 99U : static_cast<std::uint8_t>(total);
}

void chat_clear_active_unread() noexcept
{
    if (chat_peer_count == 0U) return;
    if (chat_peer_index >= chat_peer_count) chat_peer_index = 0;
    chat_peers[chat_peer_index].unread = 0;
    chat_sync_unread();
}

} // namespace
