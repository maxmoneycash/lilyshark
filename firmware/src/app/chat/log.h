#pragma once

// Adding a line to the chat log, and packing the log so it survives a restart.

#include "../state.h"
#include "state.h"
#include "threads.h"

namespace {

struct ChatArchiveHeader {
    std::uint32_t magic;
    std::uint16_t version;
    std::uint16_t count;
    std::uint16_t start;
    std::uint16_t reserved;
};
constexpr std::uint32_t kChatArchiveMagic = 0x4C534348UL;  // "LSCH"
// v2: ChatLine gained delivery state. A v1 archive has a different record
// size and is refused, which costs one saved conversation once.
// v3: ChatLine records whether a message arrived over the air or over the
// internet bridge. A v2 archive has a different record size and is refused,
// which costs one saved conversation once.
// v4: ChatLine records which stored channel key opened the message. A v3
// archive has a different record size and is refused, which costs one saved
// conversation once.
// v5: ChatLine records that key's fingerprint as well as its name, which is
// what sorts a restored line into the right conversation. A v4 archive has a
// different record size and is refused, which costs one saved conversation
// once. Loading a v4 archive by size alone would be worse than losing it: its
// lines carry a key name and no fingerprint, so every one of them would land
// in the public EVERYONE thread.
constexpr std::uint16_t kChatArchiveVersion = 5U;
constexpr std::size_t kChatArchiveSize = sizeof(ChatArchiveHeader) + sizeof(chat_log);

/// The log as bytes. Kept apart from the NVS call so the round trip can be
/// exercised on the host, where there is no NVS to exercise it against.
std::size_t encode_chat_archive(std::uint8_t *bytes, std::size_t capacity) noexcept
{
    if(bytes == nullptr || capacity < kChatArchiveSize) return 0;
    ChatArchiveHeader header{};
    header.magic = kChatArchiveMagic;
    header.version = kChatArchiveVersion;
    header.count = static_cast<std::uint16_t>(chat_log_count);
    header.start = static_cast<std::uint16_t>(chat_log_start);
    header.reserved = 0U;
    std::memcpy(bytes, &header, sizeof(header));
    std::memcpy(bytes + sizeof(header), chat_log, sizeof(chat_log));
    return kChatArchiveSize;
}

bool decode_chat_archive(const std::uint8_t *bytes, std::size_t size) noexcept
{
    if(bytes == nullptr || size != kChatArchiveSize) return false;
    ChatArchiveHeader header{};
    std::memcpy(&header, bytes, sizeof(header));
    if(header.magic != kChatArchiveMagic || header.version != kChatArchiveVersion) return false;
    if(header.count > kChatLogCapacity || header.start >= kChatLogCapacity) return false;
    std::memcpy(chat_log, bytes + sizeof(header), sizeof(chat_log));
    chat_log_count = header.count;
    chat_log_start = header.start;
    return true;
}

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
    line.pending_id = pending_id;
    line.acked = false;
    line.via_net = via_net;
    std::snprintf(line.key_name, sizeof(line.key_name), "%s",
                  key_name != nullptr ? key_name : "");
    std::snprintf(line.key_fp, sizeof(line.key_fp), "%s",
                  key_fingerprint != nullptr ? key_fingerprint : "");
    std::snprintf(line.from, sizeof(line.from), "%.7s", from);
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

} // namespace
