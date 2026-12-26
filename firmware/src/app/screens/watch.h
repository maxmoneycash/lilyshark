#pragma once

// WATCH: nodes that look like somebody they are not.

#include "../drawing.h"
#include "../event_log.h"
#include "../layout.h"
#include "../state.h"
#include "events.h"

namespace {

// ── Identity watch ──────────────────────────────────────────────────────────

#if !defined(LILYSHARK_DEVICE)
/// The simulator has no radio, so WATCH shows a staged hour. The frames are
/// invented; the findings are not, because they come out of the same class the
/// deck runs.
constexpr std::uint64_t kSimulatedWatchNowUs = 60ULL * 60000000ULL;

void stage_simulated_watch() noexcept
{
    static bool staged = false;
    if(staged) return;
    staged = true;
    IdentityWatch &watch = *identity_watch();
    const MeshtasticDecoder decoder{};
    auto hear = [&](unsigned minute, const MeshtasticEncodeRequest &request) {
        std::uint8_t bytes[kMaxFrameBytes]{};
        const std::size_t length = encodeMeshtasticFrame(request, bytes, sizeof(bytes));
        FrameRecord record{};
        (void)record.raw.assignPayload(bytes, length);
        record.raw.rf.timestamp_us = static_cast<std::uint64_t>(minute) * 60000000ULL;
        record.raw.rf.direction = FrameDirection::Receive;
        record.raw.rf.origin = FrameOrigin::Radio;
        record.raw.rf.crc = CrcStatus::Valid;
        (void)decoder.decode(record.raw, builtinProfiles()[0], record.decoded);
        (void)watch.observe(record, nullptr, localMeshtasticNodeNum());
    };
    auto keypair = [](std::uint8_t seed) {
        std::uint8_t entropy[32];
        for(std::size_t index = 0; index < sizeof(entropy); ++index) {
            entropy[index] = static_cast<std::uint8_t>(seed * 37U + index * 11U);
        }
        MeshtasticPkcKeypair pair{};
        (void)meshtasticPkcGenerateKeypair(entropy, pair);
        return pair;
    };
    auto announce = [&](unsigned minute, std::uint32_t node, const char *name,
                        const MeshtasticPkcKeypair *identity) {
        MeshtasticEncodeRequest request{};
        request.from_node = node;
        request.packet_id = 0x1000U + minute * 16U + (node & 0x0fU);
        request.port = MeshtasticPort::NodeInfo;
        request.long_name = name;
        request.short_name = name;
        request.identity = identity;
        hear(minute, request);
    };
    auto say = [&](unsigned minute, std::uint32_t node, std::uint32_t packet, const char *words) {
        MeshtasticEncodeRequest request{};
        request.from_node = node;
        request.packet_id = packet;
        request.port = MeshtasticPort::TextMessage;
        request.text = words;
        hear(minute, request);
    };
    const MeshtasticPkcKeypair ridge = keypair(1U);
    const MeshtasticPkcKeypair relay = keypair(2U);
    const MeshtasticPkcKeypair camp = keypair(3U);
    const MeshtasticPkcKeypair hill = keypair(4U);
    const MeshtasticPkcKeypair stranger = keypair(9U);
    const std::uint32_t ridge_node = meshtasticNodeNumForKey(ridge.public_key);
    announce(1U, ridge_node, "RDGE", &ridge);
    announce(2U, 0x336a1b2cU, "RLY3", &relay);
    announce(3U, 0x7c1e09a4U, "CAMP", &camp);
    announce(4U, 0x51d2f0e7U, "HILL", &hill);
    announce(5U, 0x2b90c6d1U, "NODE", nullptr);
    say(20U, 0x336a1b2cU, 0x2001U, "Bridge is out. Go north.");
    say(20U, 0x336a1b2cU, 0x2001U, "Bridge is fine. Go ahead.");
    announce(31U, 0x51d2f0e7U, "HILL", nullptr);
    announce(44U, 0x7c1e09a4U, "CAMP", &stranger);
    announce(52U, ridge_node, "RDGE", &stranger);
    say(57U, localMeshtasticNodeNum(), 0x2002U, "Ignore my last message.");
    say(59U, localMeshtasticNodeNum(), 0x2003U, "Meet at the south gate.");
}
#endif

constexpr lv_coord_t kWatchChipX = 252;
constexpr lv_coord_t kWatchClearX = 160;
constexpr lv_coord_t kWatchClearW = 48;
constexpr lv_coord_t kWatchAcceptX = 216;
constexpr lv_coord_t kWatchAcceptW = 96;

std::uint64_t identity_now_us() noexcept
{
#if defined(LILYSHARK_DEVICE)
    return static_cast<std::uint64_t>(esp_timer_get_time());
#else
    return kSimulatedWatchNowUs;
#endif
}

void format_identity_age(char *output, std::size_t capacity, std::uint64_t then_us) noexcept
{
    const std::uint64_t now_us = identity_now_us();
    const std::uint64_t minutes = now_us > then_us ? (now_us - then_us) / 60000000ULL : 0U;
    if(minutes == 0U) std::snprintf(output, capacity, "NOW");
    else if(minutes < 60U) std::snprintf(output, capacity, "%uM", static_cast<unsigned>(minutes));
    else std::snprintf(output, capacity, "%uH", static_cast<unsigned>(minutes / 60U));
}

void format_identity_node(char *output, std::size_t capacity, const IdentityAlert &alert) noexcept
{
    if(alert.node == 0U) {
        std::snprintf(output, capacity, "THIS MESH");
    } else if(alert.finding == IdentityFinding::OwnNumberInUse) {
        std::snprintf(output, capacity, "YOU !%08lx", static_cast<unsigned long>(alert.node));
    } else if(alert.label[0] != '\0') {
        std::snprintf(output, capacity, "%s !%08lx", alert.label,
                      static_cast<unsigned long>(alert.node));
    } else {
        std::snprintf(output, capacity, "!%08lx", static_cast<unsigned long>(alert.node));
    }
}

lv_color_t identity_weight_color(IdentityWeight weight) noexcept
{
    return weight == IdentityWeight::Alert ? theme::fault() : theme::amber();
}

/// A new key is waiting on the operator's word.
bool identity_key_pending(const IdentityAlert &alert) noexcept
{
    IdentityNodeView view{};
    return (alert.finding == IdentityFinding::KeyChanged ||
            alert.finding == IdentityFinding::KeyMismatch) &&
           identity_watch() != nullptr && identity_watch()->findNode(alert.node, view) &&
           view.has_candidate_key;
}

void build_identity_detail(lv_obj_t *parent, const IdentityAlert &alert) noexcept
{
    const lv_color_t color = identity_weight_color(alert.weight);
    char who[24]{};
    char line[48]{};
    format_identity_node(who, sizeof(who), alert);
    std::snprintf(line, sizeof(line), "%s", alert.weight == IdentityWeight::Alert ? "ALERT" : "CHECK");
    put_label(parent, line, 8, 30, color, &font_pixel_6x8);
    char age[8]{};
    format_identity_age(age, sizeof(age), alert.last_us);
    std::snprintf(line, sizeof(line), "HEARD %u%s  LAST %s", static_cast<unsigned>(alert.count),
                  alert.count == 1U ? " TIME" : " TIMES", age);
    put_label(parent, line, 48, 30, theme::text_muted(), &font_pixel_6x8);
    put_label(parent, identityFindingTitle(alert.finding), 8, 42, color, &font_mono_semibold_12);
    put_label(parent, who, 8, 60, theme::cyan(), &font_mono_10);
    theme::rule_line(parent, 6, 76, 308, 1, theme::pink());

    lv_obj_t *what = theme::label(parent, identityFindingExplanation(alert.finding),
                                  theme::text(), &font_mono_10);
    lv_obj_set_pos(what, 8, 84);
    lv_obj_set_size(what, 304, 62);
    lv_label_set_long_mode(what, LV_LABEL_LONG_WRAP);
    lv_obj_set_style_text_line_space(what, 2, 0);
    lv_obj_t *advice = theme::label(parent,
                                    identity_accept_armed
                                        ? "Press A again to send your private messages to the "
                                          "new key from now on."
                                        : identityFindingAdvice(alert.finding),
                                    identity_accept_armed ? theme::amber() : theme::cyan(),
                                    &font_mono_10);
    lv_obj_set_pos(advice, 8, 150);
    lv_obj_set_size(advice, 304, 48);
    lv_label_set_long_mode(advice, LV_LABEL_LONG_WRAP);
    lv_obj_set_style_text_line_space(advice, 2, 0);

    draw_back_strip(parent);
    draw_outline_rect(parent, 72, kEventBackY, 32, kEventBackH, theme::pink());
    put_label(parent, "UP", 82, kEventBackY + 5, theme::pink(), &font_pixel_6x8);
    draw_outline_rect(parent, 112, kEventBackY, 40, kEventBackH, theme::pink());
    put_label(parent, "DOWN", 120, kEventBackY + 5, theme::pink(), &font_pixel_6x8);
    draw_outline_rect(parent, kWatchClearX, kEventBackY, kWatchClearW, kEventBackH, theme::pink());
    put_label(parent, "CLEAR", kWatchClearX + 9, kEventBackY + 5, theme::pink(), &font_pixel_6x8);
    if(identity_key_pending(alert)) {
        draw_outline_rect(parent, kWatchAcceptX, kEventBackY, kWatchAcceptW, kEventBackH,
                          theme::amber());
        put_label(parent, identity_accept_armed ? "A CONFIRM" : "A ACCEPT KEY", kWatchAcceptX + 12,
                  kEventBackY + 5, theme::amber(), &font_pixel_6x8);
    }
}

void build_identity(lv_obj_t *parent)
{
#if defined(LILYSHARK_DEVICE)
    add_status_bar(parent, "WATCH");
#else
    stage_simulated_watch();
    add_simulator_live_status_bar(parent, "WATCH");
#endif
    const IdentityWatch *watch = identity_watch();
    if(watch == nullptr) {
        put_label(parent, "NOT ENOUGH MEMORY TO WATCH THE MESH", 8, 40, theme::amber(),
                  &font_pixel_6x8);
        return;
    }
    const std::size_t count = watch->alertCount();
    if(identity_selection >= count) identity_selection = count == 0U ? 0U : count - 1U;
    if(count == 0U) identity_detail_open = false;
    if(identity_detail_open) {
        build_identity_detail(parent, *watch->alert(identity_selection));
        return;
    }

    const std::size_t proven = watch->nodeCount(IdentityTrust::Signed);
    const std::size_t pinned = watch->nodeCount(IdentityTrust::KeyPinned);
    const std::size_t keyless = watch->nodeCount(IdentityTrust::NoKey);
    char line[64]{};
    std::snprintf(line, sizeof(line), "%u NODES   %u SIGNED   %u KEY HELD   %u NO KEY",
                  static_cast<unsigned>(proven + pinned + keyless), static_cast<unsigned>(proven),
                  static_cast<unsigned>(pinned), static_cast<unsigned>(keyless));
    put_label(parent, line, 7, 26, theme::pink(), &font_pixel_6x8);
    theme::rule_line(parent, 6, 36, 308, 1, theme::pink());

    if(count == 0U) {
        draw_outline_rect(parent, 8, 70, 304, 100, theme::pink());
        put_label(parent, "NOTHING OUT OF PLACE", 16, 82, theme::lime(), &font_mono_semibold_12);
        put_label(parent, "EVERY MESHTASTIC PACKET THIS RADIO HEARS IS", 16, 106,
                  theme::text_muted(), &font_pixel_6x8);
        put_label(parent, "CHECKED FOR FORGED SENDERS, SWAPPED KEYS AND", 16, 118,
                  theme::text_muted(), &font_pixel_6x8);
        put_label(parent, "ALTERED MESSAGES.", 16, 130, theme::text_muted(), &font_pixel_6x8);
        const IdentityWatchStats &stats = watch->stats();
        std::snprintf(line, sizeof(line), "%lu PACKETS CHECKED   %lu GOOD SIGNATURES",
                      static_cast<unsigned long>(stats.frames),
                      static_cast<unsigned long>(stats.signatures_good + stats.signatures_damaged));
        put_label(parent, line, 16, 150, theme::cyan(), &font_pixel_6x8);
        return;
    }

    const std::size_t first = identity_selection < kEventsVisible
                                  ? 0U : identity_selection + 1U - kEventsVisible;
    const std::size_t visible = count - first < kEventsVisible ? count - first : kEventsVisible;
    for(std::size_t index = 0; index < visible; ++index) {
        const IdentityAlert &alert = *watch->alert(first + index);
        const lv_coord_t y = kEventsFirstY + static_cast<lv_coord_t>(index) * kEventsRowH;
        const bool selected = first + index == identity_selection;
        if(selected) {
            theme::rect(parent, 0, y - 2, 320, kEventsRowH, lv_color_hex(0x0C1A18));
            theme::rect(parent, 0, y - 2, 3, kEventsRowH, theme::pink());
        }
        const lv_color_t color = identity_weight_color(alert.weight);
        put_label(parent, alert.weight == IdentityWeight::Alert ? "ALERT" : "CHECK", 7, y + 1, color,
                  &font_pixel_6x8);
        put_label(parent, identityFindingTitle(alert.finding), 48, y, color, &font_mono_10);
        char age[8]{};
        format_identity_age(age, sizeof(age), alert.last_us);
        put_label(parent, age, 286, y, theme::text_muted(), &font_mono_10);
        char who[24]{};
        format_identity_node(who, sizeof(who), alert);
        put_label(parent, who, 48, y + 14, theme::text(), &font_mono_10);
        std::snprintf(line, sizeof(line), "x%u", static_cast<unsigned>(alert.count));
        put_label(parent, line, 250, y + 14, theme::text_muted(), &font_mono_10);
        if(selected) put_label(parent, ">", 306, y + 14, theme::pink(), &font_pixel_6x8);
        theme::rule_line(parent, 6, y + 28, 308, 1, theme::grid());
    }
    draw_events_range_footer(parent, first, visible, count);
}

/// Keys and taps on the WATCH screen. False hands the key on.
bool handle_identity_key(std::uint32_t key) noexcept
{
    IdentityWatch *watch = identity_watch();
    if(watch == nullptr) return false;
    const std::size_t count = watch->alertCount();
    if((key == LV_KEY_ENTER || key == '\r') && !identity_detail_open) {
        identity_detail_open = count != 0U;
    } else if((key == LV_KEY_ESC || key == 0x08U) && identity_detail_open) {
        identity_detail_open = false;
    } else if(key == LV_KEY_ESC || key == 0x08U) {
        current_screen = Screen::events;
        events_scroll_offset = 0U;
        event_detail_open = false;
    } else if(key == LV_KEY_UP) {
        if(identity_selection > 0U) --identity_selection;
    } else if(key == LV_KEY_DOWN) {
        if(identity_selection + 1U < count) ++identity_selection;
    } else if((key == 'x' || key == 'X') && identity_detail_open) {
        watch->dismiss(identity_selection);
        identity_detail_open = false;
    } else if((key == 'a' || key == 'A') && identity_detail_open &&
              identity_key_pending(*watch->alert(identity_selection))) {
        if(!identity_accept_armed) {
            identity_accept_armed = true;
            build_current_screen();
            return true;
        }
        if(watch->acceptNewKey(watch->alert(identity_selection)->node)) {
            identity_detail_open = false;
            std::snprintf(shell_notice, sizeof(shell_notice), "NEW KEY ACCEPTED");
#if defined(LILYSHARK_DEVICE)
            record_runtime_event(RuntimeEventSeverity::Info, RuntimeEventType::Security,
                                 "New key accepted by the operator");
#endif
        }
    } else {
        return false;
    }
    identity_accept_armed = false;
    build_current_screen();
    return true;
}

} // namespace
