#pragma once

// Conversations as text, for the memory card and for the deck's own flash.
//
// One message is one line of tab-separated fields, so the card's copy opens in
// any editor or spreadsheet:
//
//   M  network  peer  key print  key name  flags  receipt id  time  from  text
//   A  network  receipt id                      (that message was delivered)
//
// Channel keys are never written. The messages themselves are, in the clear.

#include "state.h"

namespace {

constexpr const char *kChatHistoryHeader = "LILYSHARK CHAT 1\n";
/// The longest line: every text byte escaped, and the fixed fields.
constexpr std::size_t kChatHistoryLineMax = 2U * kChatTextCapacity + 128U;

enum ChatHistoryFlag : unsigned {
    kChatHistoryMine = 1U,
    kChatHistoryAcked = 2U,
    kChatHistoryViaNet = 4U,
    /// Only in flash: this line is already on the card.
    kChatHistoryOnCard = 8U,
};

std::size_t append_history_field(char *out, std::size_t capacity, std::size_t used,
                                 const char *text, char end) noexcept
{
    for (; *text != '\0'; ++text) {
        const char *escape = *text == '\t' ? "\\t" : *text == '\n' ? "\\n"
                           : *text == '\r' ? "\\r" : *text == '\\' ? "\\\\" : nullptr;
        const std::size_t width = escape != nullptr ? 2U : 1U;
        if (used + width + 2U > capacity) return 0U;
        if (escape != nullptr) {
            out[used++] = escape[0];
            out[used++] = escape[1];
        } else {
            out[used++] = *text;
        }
    }
    if (used + 2U > capacity) return 0U;
    out[used++] = end;
    out[used] = '\0';
    return used;
}

/// Bytes written, newline included, or 0 if it does not fit.
std::size_t encode_chat_line(const ChatLine &line, char *out, std::size_t capacity,
                             bool with_card_flag) noexcept
{
    const unsigned flags = (line.mine ? kChatHistoryMine : 0U) |
                           (line.acked ? kChatHistoryAcked : 0U) |
                           (line.via_net ? kChatHistoryViaNet : 0U) |
                           (with_card_flag && line.on_card ? kChatHistoryOnCard : 0U);
    const int head = std::snprintf(out, capacity, "M\t%u\t%08lx\t",
                                   static_cast<unsigned>(line.network),
                                   static_cast<unsigned long>(line.peer));
    if (head < 0 || static_cast<std::size_t>(head) >= capacity) return 0U;
    std::size_t used = static_cast<std::size_t>(head);
    if ((used = append_history_field(out, capacity, used, line.key_fp, '\t')) == 0U) return 0U;
    if ((used = append_history_field(out, capacity, used, line.key_name, '\t')) == 0U) return 0U;
    const int middle = std::snprintf(out + used, capacity - used, "%u\t%lx\t", flags,
                                     static_cast<unsigned long>(line.pending_id));
    if (middle < 0 || static_cast<std::size_t>(middle) >= capacity - used) return 0U;
    used += static_cast<std::size_t>(middle);
    if ((used = append_history_field(out, capacity, used, line.when, '\t')) == 0U) return 0U;
    if ((used = append_history_field(out, capacity, used, line.from, '\t')) == 0U) return 0U;
    return append_history_field(out, capacity, used, line.text, '\n');
}

/// Read one field and step past its tab. Returns false at the end of the line.
bool take_history_field(const char *&cursor, const char *end, char *out,
                        std::size_t capacity) noexcept
{
    if (cursor > end) return false;
    std::size_t used = 0;
    while (cursor < end && *cursor != '\t') {
        char byte = *cursor++;
        if (byte == '\\' && cursor < end) {
            const char escaped = *cursor++;
            byte = escaped == 't' ? '\t' : escaped == 'n' ? '\n' : escaped == 'r' ? '\r' : escaped;
        }
        if (used + 1U < capacity) out[used++] = byte;
    }
    out[used] = '\0';
    ++cursor;
    return true;
}

bool take_history_number(const char *&cursor, const char *end, int base,
                         std::uint32_t &value) noexcept
{
    char digits[12]{};
    if (!take_history_field(cursor, end, digits, sizeof(digits)) || digits[0] == '\0') return false;
    char *stop = nullptr;
    value = static_cast<std::uint32_t>(std::strtoul(digits, &stop, base));
    return stop != nullptr && *stop == '\0';
}

/// `text` is one line without its newline.
bool decode_chat_line(const char *text, std::size_t length, ChatLine &line) noexcept
{
    if (length < 2U || text[0] != 'M' || text[1] != '\t') return false;
    const char *cursor = text + 2;
    const char *end = text + length;
    line = ChatLine{};
    std::uint32_t network = 0;
    std::uint32_t flags = 0;
    if (!take_history_number(cursor, end, 10, network) || network > 1U ||
        !take_history_number(cursor, end, 16, line.peer) ||
        !take_history_field(cursor, end, line.key_fp, sizeof(line.key_fp)) ||
        !take_history_field(cursor, end, line.key_name, sizeof(line.key_name)) ||
        !take_history_number(cursor, end, 10, flags) ||
        !take_history_number(cursor, end, 16, line.pending_id) ||
        !take_history_field(cursor, end, line.when, sizeof(line.when)) ||
        !take_history_field(cursor, end, line.from, sizeof(line.from)) ||
        !take_history_field(cursor, end, line.text, sizeof(line.text))) {
        return false;
    }
    line.network = static_cast<ChatNetwork>(network);
    line.mine = (flags & kChatHistoryMine) != 0U;
    line.acked = (flags & kChatHistoryAcked) != 0U;
    line.via_net = (flags & kChatHistoryViaNet) != 0U;
    line.on_card = (flags & kChatHistoryOnCard) != 0U;
    return line.text[0] != '\0';
}

/// Put a restored line at the end of the log, without the badges and redraws a
/// new message causes.
ChatLine &chat_append_line(const ChatLine &line) noexcept
{
    ChatLine &slot = chat_log[(chat_log_start + chat_log_count) % kChatLogCapacity];
    slot = line;
    if (chat_log_count < kChatLogCapacity) {
        ++chat_log_count;
    } else {
        chat_log_start = (chat_log_start + 1U) % kChatLogCapacity;
    }
    return slot;
}

/// Read every whole line of `text` into the log. Anything else is skipped: a
/// card pulled mid-write costs the line it was writing.
std::size_t load_chat_history(const char *text, std::size_t length, bool from_card) noexcept
{
    std::size_t loaded = 0;
    std::size_t start = 0;
    for (std::size_t index = 0; index < length; ++index) {
        if (text[index] != '\n') continue;
        const char *line_text = text + start;
        const std::size_t line_length = index - start;
        start = index + 1U;
        ChatLine line{};
        if (decode_chat_line(line_text, line_length, line)) {
            if (from_card) line.on_card = true;
            (void)chat_append_line(line);
            ++loaded;
        } else if (line_length > 2U && line_text[0] == 'A' && line_text[1] == '\t') {
            const char *cursor = line_text + 2;
            std::uint32_t network = 0;
            std::uint32_t receipt = 0;
            if (!take_history_number(cursor, line_text + line_length, 10, network) ||
                !take_history_number(cursor, line_text + line_length, 16, receipt)) {
                continue;
            }
            for (std::size_t back = 0; back < chat_log_count; ++back) {
                ChatLine &sent = chat_log[(chat_log_start + chat_log_count - 1U - back) %
                                          kChatLogCapacity];
                if (sent.mine && receipt != 0U && sent.pending_id == receipt &&
                    sent.network == static_cast<ChatNetwork>(network)) {
                    sent.acked = true;
                    break;
                }
            }
        }
    }
    return loaded;
}

/// Flash holds the newest lines that fit in this. It is the only copy when there
/// is no card, and it shares a small partition with the keys and settings.
constexpr std::size_t kChatArchiveSize = 3600U;

std::size_t encode_chat_archive(char *out, std::size_t capacity) noexcept
{
    const std::size_t header = std::strlen(kChatHistoryHeader);
    if (out == nullptr || capacity <= header) return 0U;
    static char line[kChatHistoryLineMax];
    std::size_t first = chat_log_count;
    std::size_t total = header;
    while (first > 0U) {
        const std::size_t length = encode_chat_line(
            chat_log[(chat_log_start + first - 1U) % kChatLogCapacity], line, sizeof(line), true);
        if (total + length >= capacity) break;
        total += length;
        --first;
    }
    std::memcpy(out, kChatHistoryHeader, header);
    std::size_t used = header;
    for (std::size_t index = first; index < chat_log_count; ++index) {
        used += encode_chat_line(chat_log[(chat_log_start + index) % kChatLogCapacity],
                                 out + used, capacity - used, true);
    }
    return used;
}

bool decode_chat_archive(const char *text, std::size_t length) noexcept
{
    const std::size_t header = std::strlen(kChatHistoryHeader);
    if (text == nullptr || length < header ||
        std::memcmp(text, kChatHistoryHeader, header) != 0) {
        return false;
    }
    chat_log_count = 0;
    chat_log_start = 0;
    (void)load_chat_history(text + header, length - header, false);
    return true;
}

} // namespace
