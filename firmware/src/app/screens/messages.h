#pragma once

// Text messages read off the air.

#include "../chat/state.h"
#include "../drawing.h"
#include "../layout.h"
#include "../nodes.h"
#include "../state.h"

namespace {

/// One line of the message log, filled from the capture store on hardware and
/// from the chat log in the simulator so both render the same way.
struct MessageRow {
    char who[16]{};
    char when[10]{};
    char route[8]{};
    char snr[10]{};
    const char *text = nullptr;
    bool mine = false;
    /// Set when one of the operator's stored channel keys opened this message,
    /// empty for the key every radio ships with.
    char key[kChannelKeyNameCapacity]{};
};

void draw_messages_empty(lv_obj_t *parent) noexcept
{
    draw_outline_rect(parent, 16, 84, 288, 92, theme::pink());
    put_label(parent, "NO MESSAGES HEARD YET", 28, 96, theme::pink(), &font_mono_semibold_12);
    put_label(parent, "EVERY TEXT MESSAGE THIS RADIO DECODES", 28, 120,
              theme::text_muted(), &font_pixel_6x8);
    put_label(parent, "LANDS HERE -- YOURS AND EVERYONE ELSE'S,", 28, 132,
              theme::text_muted(), &font_pixel_6x8);
    put_label(parent, "WITH WHO SENT IT AND HOW WELL IT ARRIVED.", 28, 144,
              theme::text_muted(), &font_pixel_6x8);
    put_label(parent, "START A CAPTURE ON SURVEY, OR JUST WAIT.", 28, 160,
              theme::text_muted(), &font_pixel_6x8);
}

void draw_message_rows(lv_obj_t *parent, const MessageRow *rows, std::size_t count,
                       std::size_t senders) noexcept
{
    // Summary panel, in the Home style: a labelled box with the numbers that
    // say whether the log is worth reading.
    draw_outline_rect(parent, 6, kMsgSummaryY, 308, 34, theme::pink());
    char value[24]{};
    put_label(parent, "MESSAGES", 12, kMsgSummaryY + 4, theme::pink(), &font_pixel_6x8);
    std::snprintf(value, sizeof(value), "%u", static_cast<unsigned>(count));
    put_label(parent, value, 12, kMsgSummaryY + 15, theme::text(), &font_mono_semibold_12);
    put_label(parent, "SENDERS", 116, kMsgSummaryY + 4, theme::pink(), &font_pixel_6x8);
    std::snprintf(value, sizeof(value), "%u", static_cast<unsigned>(senders));
    put_label(parent, value, 116, kMsgSummaryY + 15, theme::cyan(), &font_mono_semibold_12);
    put_label(parent, "NEWEST", 220, kMsgSummaryY + 4, theme::pink(), &font_pixel_6x8);
    put_clipped_label(parent, count > 0 ? rows[0].when : "--", 220, kMsgSummaryY + 15, 88,
                      theme::text(), &font_mono_semibold_12);

    if (count == 0U) {
        draw_messages_empty(parent);
        return;
    }
    const std::size_t visible = count < kMsgVisible ? count : kMsgVisible;
    for (std::size_t index = 0; index < visible; ++index) {
        const MessageRow &row = rows[index];
        const lv_coord_t y = kMsgFirstY + static_cast<lv_coord_t>(index) * kMsgRowH;
        const bool keyed = row.key[0] != '\0';
        // The same left/right edge language the chat log uses, so a message
        // you sent looks the same wherever you meet it. A message one of the
        // operator's own keys opened wears the amber a via-net line wears, and
        // names the key beside the sender, so it can never be mistaken for
        // traffic anybody within earshot could read.
        theme::rect(parent, row.mine ? 310 : 4, y, 6, 28,
                    keyed ? theme::amber() : (row.mine ? theme::pink() : theme::cyan()));
        const lv_coord_t text_x = row.mine ? 58 : 14;
        char header[64]{};
        if(keyed) {
            std::snprintf(header, sizeof(header), "%s  %s  %s  KEY %s", row.when, row.who,
                          row.route, row.key);
        } else {
            std::snprintf(header, sizeof(header), "%s  %s  %s", row.when, row.who, row.route);
        }
        // A received row starts at x=14 and the SNR reading begins at 254, so
        // the wider clip a named key needs still stops short of it.
        put_clipped_label(parent, header, text_x, y, row.mine ? 190 : 236,
                          keyed ? theme::amber()
                                : (row.mine ? theme::pink() : theme::cyan()),
                          &font_pixel_6x8);
        if (row.snr[0] != '\0') {
            put_label(parent, row.snr, 254, y, theme::lime(), &font_pixel_6x8);
        }
        put_clipped_label(parent, row.text != nullptr ? row.text : "", text_x, y + 11,
                          row.mine ? 248 : 292, theme::text(), &font_mono_semibold_12);
        theme::rule_line(parent, 6, y + 30, 308, 1, theme::grid());
    }
    if (count > visible) {
        char more[28]{};
        std::snprintf(more, sizeof(more), "%u OLDER NOT SHOWN",
                      static_cast<unsigned>(count - visible));
        put_label(parent, more, 12, kToolStripY - 12, theme::text_muted(), &font_pixel_6x8);
    }
}

void build_messages(lv_obj_t * parent)
{
#if defined(LILYSHARK_DEVICE)
    add_status_bar(parent, "MESSAGES");
    std::array<LiveNodeSummary, 8> nodes{};
    const std::size_t node_count = collect_live_nodes(nodes);
    std::array<MessageRow, 16> rows{};
    std::array<char[kChatTextCapacity], 16> texts{};
    // Keep full LXMF source hashes separate from Meshtastic node numbers.
    std::array<std::array<std::uint8_t, kLxmfHashLength + 1>, 16> senders{};
    std::size_t sender_count = 0;
    std::size_t count = 0;
    const auto &store = capture_runtime.frames();
    for (std::size_t age = 0; age < store.size() && count < rows.size(); ++age) {
        const FrameRecord *record = store.newest(age);
        if (record == nullptr) continue;
        if (record->decoded.payload_length == 0U) continue;
        if (record->raw.captured_length <
            static_cast<std::uint16_t>(record->decoded.payload_offset +
                                       record->decoded.payload_length)) {
            continue;
        }
        // Every kind of readable text lands here: a Meshtastic message under
        // the default key or under a key the operator stored, or an
        // unencrypted LXMF message inside a Reticulum frame. The screen says
        // "every text message heard", and without the other branches it was
        // quietly default-key Meshtastic only.
        char lxmf_text[kChatTextCapacity]{};
        MeshtasticPayload payload{};
        MeshtasticKeyState key_state{};
        LxmfMessage lxmf{};
        std::array<std::uint8_t, kLxmfHashLength + 1> sender{};
        sender[0] = static_cast<std::uint8_t>(record->decoded.protocol);
        bool is_lxmf = false;
        if (record->decoded.protocol == ProtocolId::Meshtastic) {
            if (!read_frame_payload(*record, payload, key_state)) continue;
            if (!payload.has_text) continue;
            std::memcpy(sender.data() + 1, &record->decoded.source, sizeof(record->decoded.source));
        } else if (record->decoded.protocol == ProtocolId::Reticulum) {
            if (!read_frame_lxmf(*record, lxmf)) continue;
            if (!lxmf.has_content) continue;
            std::memcpy(sender.data() + 1, lxmf.source_hash, kLxmfHashLength);
            std::snprintf(lxmf_text, sizeof(lxmf_text), "%s", lxmf.content);
            is_lxmf = true;
        } else {
            continue;
        }
        MessageRow &row = rows[count];
        const char *key_name = stored_key_name(key_state);
        if (key_name != nullptr) std::snprintf(row.key, sizeof(row.key), "%s", key_name);
        row.mine = !is_lxmf && record->decoded.source == localMeshtasticNodeNum();
        if (is_lxmf) {
            std::snprintf(row.who, sizeof(row.who), "RNS %02x%02x%02x%02x...",
                          lxmf.source_hash[0], lxmf.source_hash[1],
                          lxmf.source_hash[2], lxmf.source_hash[3]);
        } else if (row.mine) {
            std::snprintf(row.who, sizeof(row.who), "YOU");
        } else {
            const char *label = nullptr;
            for (std::size_t index = 0; index < node_count; ++index) {
                if (nodes[index].id == record->decoded.source && nodes[index].label[0] != '\0') {
                    label = nodes[index].label;
                    break;
                }
            }
            if (label != nullptr) {
                std::snprintf(row.who, sizeof(row.who), "%s", label);
            } else {
                std::snprintf(row.who, sizeof(row.who), "!%04lx",
                              static_cast<unsigned long>(record->decoded.source & 0xffffU));
            }
        }
        format_age(row.when, sizeof(row.when), record->raw.rf.timestamp_us);
        std::snprintf(row.route, sizeof(row.route), "%s",
                      is_lxmf ? "LXMF"
                              : (record->decoded.destination == 0xffffffffU ? "ALL" : "DM"));
        std::snprintf(row.snr, sizeof(row.snr), "%+.1f",
                      static_cast<double>(record->raw.rf.snr_db_x10) / 10.0);
        std::snprintf(texts[count], kChatTextCapacity, "%s",
                      is_lxmf ? lxmf_text : payload.text);
        row.text = texts[count];
        bool seen = false;
        for (std::size_t index = 0; index < sender_count; ++index) {
            if (senders[index] == sender) { seen = true; break; }
        }
        if (!seen && sender_count < senders.size()) senders[sender_count++] = sender;
        ++count;
    }
    draw_message_rows(parent, rows.data(), count, sender_count);
#else
    add_simulator_live_status_bar(parent, "MESSAGES");
    std::array<MessageRow, 16> rows{};
    std::array<std::uint32_t, 16> senders{};
    std::size_t sender_count = 0;
    std::size_t count = 0;
    for (std::size_t offset = 0; offset < chat_log_count && count < rows.size(); ++offset) {
        const std::size_t slot =
            (chat_log_start + chat_log_count - 1U - offset) % kChatLogCapacity;
        const ChatLine &line = chat_log[slot];
        if (line.text[0] == '\0') continue;
        MessageRow &row = rows[count];
        row.mine = line.mine;
        std::snprintf(row.key, sizeof(row.key), "%s", line.key_name);
        std::snprintf(row.who, sizeof(row.who), "%s", line.mine ? "YOU" : line.from);
        std::snprintf(row.when, sizeof(row.when), "%s",
                      line.when[0] != '\0' ? line.when : "--");
        std::snprintf(row.route, sizeof(row.route), "%s",
                      line.peer == 0xffffffffU ? "ALL" : "DM");
        row.text = line.text;
        bool seen = false;
        for (std::size_t index = 0; index < sender_count; ++index) {
            if (senders[index] == line.peer) { seen = true; break; }
        }
        if (!seen && sender_count < senders.size()) senders[sender_count++] = line.peer;
        ++count;
    }
    draw_message_rows(parent, rows.data(), count, sender_count);
#endif
}

} // namespace
