#pragma once

// What a tap does, on every screen.

#include "../chat/screen.h"
#include "../chat/state.h"
#include "../chat/threads.h"
#include "../current_screen.h"
#include "../drawing.h"
#include "../layout.h"
#include "../map/geometry.h"
#include "../nodes.h"
#include "../screens/nodes.h"
#include "../screens/packet_detail.h"
#include "../screens/protocols.h"
#include "../screens/traffic.h"
#include "../screens/watch.h"
#include "../shell/channel_key_screens.h"
#include "../shell/channel_keys.h"
#include "../simulator/traffic.h"
#include "../state.h"
#include "../view_options.h"
#include "navigation.h"

namespace {

void handle_navigation_key(uint32_t key);

void handle_touch_tap(std::uint16_t x, std::uint16_t y)
{
    const ShellRoute route = app_shell.route();
    if(y < theme::status_height && route != ShellRoute::Splash &&
       !isOnboardingRoute(route)) {
        handle_navigation_key('M');
        return;
    }
    if (field_chrome_active() && field_nav_tap(x, y)) return;

    if(route != ShellRoute::Analyzer && route != ShellRoute::Home &&
       route != ShellRoute::Splash && y >= 204U && y < 240U) {
        if(x < 72U) {
            if(route == ShellRoute::OnboardingWelcome) {
                handle_navigation_key('?');
            } else {
                handle_navigation_key(LV_KEY_ESC);
            }
        } else if(route == ShellRoute::Storage) {
#if defined(LILYSHARK_DEVICE)
            handle_navigation_key('S');
#endif
        } else if(route == ShellRoute::Help) {
            handle_navigation_key(LV_KEY_RIGHT);
        } else if(route == ShellRoute::About) {
            handle_navigation_key(LV_KEY_LEFT);
        } else if(route == ShellRoute::Settings) {
            // Only the CHANNEL KEYS chip does anything down here. The rest of
            // the strip stays inert rather than being an invisible ENTER.
            if(!channel_keys_open && x >= static_cast<std::uint16_t>(kChannelKeyChipX)) {
                open_channel_keys();
            }
        } else if(route != ShellRoute::DisplayInput) {
            handle_navigation_key(LV_KEY_ENTER);
        }
        return;
    }

    if(route == ShellRoute::Splash) {
        handle_navigation_key(LV_KEY_ENTER);
        return;
    }
    if(chat_open) {
        if (field_nav_tap(x, y)) return;
        if (y >= static_cast<std::uint16_t>(kChatTabY) &&
            y < static_cast<std::uint16_t>(kChatRuleY)) {
            const std::size_t tab0 = chat_tab_first();
            const std::size_t shown = chat_tab_shown();
            const lv_coord_t tab_w = static_cast<lv_coord_t>(320 / shown);
            const std::size_t index = static_cast<std::size_t>(x / tab_w);
            const std::size_t peer = tab0 + index;
            if (index < shown && peer < chat_peer_count) {
                chat_peer_index = peer;
                chat_scroll_offset = 0;
                build_current_screen();
            }
            return;
        }
        if (y >= static_cast<std::uint16_t>(kChatOlderY) &&
            y < static_cast<std::uint16_t>(kChatOlderY + kChatOlderH)) {
            const bool hit_older = x >= static_cast<std::uint16_t>(kChatOlderBtnX) &&
                                   x < static_cast<std::uint16_t>(kChatOlderBtnX + kChatOlderBtnW);
            const bool hit_newer = x >= static_cast<std::uint16_t>(kChatNewerBtnX) &&
                                   x < static_cast<std::uint16_t>(kChatNewerBtnX + kChatNewerBtnW);
            if (!hit_older && !hit_newer) return;
            if (hit_older) ++chat_scroll_offset;
            else if (chat_scroll_offset > 0U) --chat_scroll_offset;
            build_current_screen();
            return;
        }
        if (x >= static_cast<std::uint16_t>(kChatSendX) &&
            y >= static_cast<std::uint16_t>(kChatSendY) &&
            x < static_cast<std::uint16_t>(kChatSendX + kChatSendW) &&
            y < static_cast<std::uint16_t>(kChatSendY + kChatSendH)) {
            send_chat_draft();
            build_current_screen();
            return;
        }
        return;
    }
    if(route == ShellRoute::Home) {
        // The call-sign chip is drawn in the same pink outline as SET and HELP
        // beside it, so it reads as a button. It now behaves like one: your own
        // identity opens the device's own status.
        if (x >= static_cast<std::uint16_t>(kHomeIdX) &&
            y >= static_cast<std::uint16_t>(kHomeIdY) &&
            x < static_cast<std::uint16_t>(kHomeIdX + kHomeIdW) &&
            y < static_cast<std::uint16_t>(kHomeIdY + kHomeIdH)) {
            (void)app_shell.open(ShellRoute::DeviceStatus);
            build_current_screen();
            return;
        }
        if (x >= static_cast<std::uint16_t>(kHomeGearX) &&
            y >= static_cast<std::uint16_t>(kHomeGearY) &&
            x < static_cast<std::uint16_t>(kHomeGearX + kHomeGearW) &&
            y < static_cast<std::uint16_t>(kHomeGearY + kHomeGearH)) {
            (void)app_shell.open(ShellRoute::Settings);
            build_current_screen();
            return;
        }
        if (x >= static_cast<std::uint16_t>(kHomeHelpX) &&
            y >= static_cast<std::uint16_t>(kHomeHelpY) &&
            x < static_cast<std::uint16_t>(kHomeHelpX + kHomeHelpW) &&
            y < static_cast<std::uint16_t>(kHomeHelpY + kHomeHelpH)) {
            (void)app_shell.open(ShellRoute::Help);
            build_current_screen();
            return;
        }
        if (y >= 140U && y < 222U) {
            if (x >= 184U) open_field_tab(FieldTab::Map);
            else if (x >= 110U) open_field_tab(FieldTab::Nodes);
            else open_field_tab(FieldTab::Radio);
            return;
        }
        return;
    } else if(route == ShellRoute::OnboardingNetwork && y >= 48U && y < 192U) {
        onboarding_network_selection = (y - 48U) / 36U;
        handle_navigation_key(LV_KEY_ENTER);
        return;
    } else if(route == ShellRoute::RadioProfiles &&
              y >= static_cast<std::uint16_t>(kSettingsFirstY) &&
              y < static_cast<std::uint16_t>(kSettingsFirstY +
                                             static_cast<lv_coord_t>(builtinProfileCount()) *
                                                 kSettingsRowH)) {
        app_shell.setProfileSelection(
            (y - static_cast<std::uint16_t>(kSettingsFirstY)) /
            static_cast<std::uint16_t>(kSettingsRowH),
            builtinProfileCount());
        handle_navigation_key(LV_KEY_ENTER);
        return;
    } else if(route == ShellRoute::Settings && channel_keys_open) {
        handle_channel_keys_touch(x, y);
        return;
    } else if(route == ShellRoute::Settings &&
              y >= static_cast<std::uint16_t>(kSettingsFirstY) &&
              y < static_cast<std::uint16_t>(kSettingsFirstY + 7 * kSettingsRowH)) {
        app_shell.setSettingsSelection(
            (y - static_cast<std::uint16_t>(kSettingsFirstY)) /
            static_cast<std::uint16_t>(kSettingsRowH));
        handle_navigation_key(LV_KEY_ENTER);
        return;
    } else if(route == ShellRoute::DisplayInput &&
              y >= static_cast<std::uint16_t>(kSettingsFirstY) &&
              y < static_cast<std::uint16_t>(kSettingsFirstY +
                                             static_cast<lv_coord_t>(kDisplayInputRows) *
                                                 kSettingsRowH)) {
        display_input_selection = (y - static_cast<std::uint16_t>(kSettingsFirstY)) /
                                  static_cast<std::uint16_t>(kSettingsRowH);
        build_current_screen();
        return;
    } else if(route == ShellRoute::SpectrumConfirmation && y >= 119U && y < 200U) {
        spectrum_confirmation_selection = (y - 119U) / 27U;
        handle_navigation_key(LV_KEY_ENTER);
        return;
    } else if(route == ShellRoute::ResetConfirmation && y >= 100U && y < 164U) {
        reset_confirmation_yes = ((y - 100U) / 32U) == 1U;
        handle_navigation_key(LV_KEY_ENTER);
        return;
    }

    if(route != ShellRoute::Analyzer) return;
    if(current_screen == Screen::traffic_filter &&
       y >= static_cast<std::uint16_t>(kToolStripY) &&
       y < static_cast<std::uint16_t>(theme::nav_top) && x < 72U) {
        current_screen = Screen::traffic;
        build_current_screen();
        return;
    }
    if(current_screen == Screen::traffic_filter &&
       y >= static_cast<std::uint16_t>(kToolStripY) &&
       y < static_cast<std::uint16_t>(theme::nav_top) &&
       x >= static_cast<std::uint16_t>(kToolChipX)) {
        handle_navigation_key('R');
        return;
    }
    if(current_screen == Screen::traffic_filter &&
       y >= static_cast<std::uint16_t>(kFiltFirstY) &&
       y < static_cast<std::uint16_t>(kFiltFirstY + kFiltRowH * 3)) {
        traffic_filter_selection = (y - static_cast<std::uint16_t>(kFiltFirstY)) /
                                   static_cast<std::uint16_t>(kFiltRowH);
        build_current_screen();
        return;
    }
    if(current_screen == Screen::traffic &&
       y >= static_cast<std::uint16_t>(kRadioToolY) &&
       y < static_cast<std::uint16_t>(theme::nav_top)) {
        if (x < 64U) open_radio_tool(Screen::spectrum);
        else if (x < 126U) open_radio_tool(Screen::survey);
        else if (x < 188U) open_radio_tool(Screen::utilization);
        else if (x < 250U) open_radio_tool(Screen::events);
        else {
            traffic_filter_selection = 0U;
            current_screen = Screen::traffic_filter;
            build_current_screen();
        }
        return;
    }
    if(current_screen == Screen::traffic &&
       y >= static_cast<std::uint16_t>(kRadioFooterY) &&
       y < static_cast<std::uint16_t>(kRadioToolY)) {
#if defined(LILYSHARK_DEVICE)
        const TrafficFilterSnapshot filtered =
            trafficFilterSnapshot(capture_runtime.frames(), traffic_filter);
        const std::size_t count = filtered.matching_frames;
        const std::size_t selected_offset = resolve_traffic_selection();
        const std::size_t maximum_visible = count < kRadioVisible ? count : kRadioVisible;
        const std::size_t first_offset = selected_offset < maximum_visible
            ? 0U : selected_offset - maximum_visible + 1U;
        const std::size_t visible = (count - first_offset) < maximum_visible
            ? count - first_offset : maximum_visible;
        if (count > kRadioVisible) {
            std::size_t next = selected_offset;
            if (x >= 160U && first_offset + visible < count) next = first_offset + visible;
            else if (x < 160U && first_offset > 0U) next = first_offset - 1U;
            const FrameRecord *record = newestMatchingFrame(
                capture_runtime.frames(), traffic_filter, next);
            if (record != nullptr) traffic_selected_sequence = record->sequence;
            build_current_screen();
        }
#else
        const std::size_t count = simulator_matching_sample_count();
        const std::size_t selected_offset = resolve_simulator_traffic_selection();
        const std::size_t maximum_visible = count < kRadioVisible ? count : kRadioVisible;
        const std::size_t first_offset = selected_offset < maximum_visible
            ? 0U : selected_offset - maximum_visible + 1U;
        const std::size_t visible = (count - first_offset) < maximum_visible
            ? count - first_offset : maximum_visible;
        if (count > kRadioVisible) {
            if (x >= 160U && first_offset + visible < count) {
                simulator_traffic_selection = first_offset + visible;
            } else if (x < 160U && first_offset > 0U) {
                simulator_traffic_selection = first_offset - 1U;
            }
            const simulator::TrafficSample *sample =
                simulator_matching_sample(simulator_traffic_selection);
            if (sample != nullptr) simulator_traffic_selected_sequence = sample->sequence;
            build_current_screen();
        }
#endif
        return;
    }
    if(current_screen == Screen::traffic && y >= static_cast<std::uint16_t>(kRadioFirstY) &&
       y < static_cast<std::uint16_t>(kRadioFooterY)) {
        const std::size_t row = (y - static_cast<std::uint16_t>(kRadioFirstY)) /
                                static_cast<std::uint16_t>(kRadioRowH);
#if defined(LILYSHARK_DEVICE)
        const auto &store = capture_runtime.frames();
        if(store.empty()) return;
        const std::size_t selected_offset = resolve_traffic_selection();
        const TrafficFilterSnapshot filtered = trafficFilterSnapshot(store, traffic_filter);
        const std::size_t maximum_visible = filtered.matching_frames < kRadioVisible
            ? filtered.matching_frames : kRadioVisible;
        const std::size_t first_offset = selected_offset < maximum_visible
            ? 0U : selected_offset - maximum_visible + 1U;
        const std::size_t visible = (filtered.matching_frames - first_offset) < maximum_visible
            ? filtered.matching_frames - first_offset : maximum_visible;
        if(row >= visible) return;
        const FrameRecord *record = newestMatchingFrame(store, traffic_filter, first_offset + row);
        if(record == nullptr) return;
        traffic_selected_sequence = record->sequence;
#else
        const std::size_t matching_count = simulator_matching_sample_count();
        if(matching_count == 0U) return;
        const std::size_t selected_offset = resolve_simulator_traffic_selection();
        const std::size_t maximum_visible = matching_count < kRadioVisible ? matching_count : kRadioVisible;
        const std::size_t first_offset = selected_offset < maximum_visible
            ? 0U : selected_offset - maximum_visible + 1U;
        const std::size_t visible = (matching_count - first_offset) < maximum_visible
            ? matching_count - first_offset : maximum_visible;
        if(row >= visible) return;
        simulator_traffic_selection = first_offset + row;
        const simulator::TrafficSample *sample =
            simulator_matching_sample(simulator_traffic_selection);
        if(sample == nullptr) return;
        simulator_traffic_selected_sequence = sample->sequence;
#endif
        handle_navigation_key(LV_KEY_ENTER);
        return;
    }
    if(current_screen == Screen::nodes) {
        if (field_nav_tap(x, y)) return;
#if defined(LILYSHARK_DEVICE)
        std::array<LiveNodeSummary, 8> live_nodes{};
        const std::size_t count = collect_live_nodes(live_nodes);
        sync_nodes_scroll(count == 0U ? 0U : resolve_node_selection(live_nodes, count), count);
        if (y >= static_cast<std::uint16_t>(kNodesFooterY) &&
            y < static_cast<std::uint16_t>(theme::nav_top) && count > kNodesVisible) {
            if (x >= 160U && nodes_scroll_offset + kNodesVisible < count) ++nodes_scroll_offset;
            else if (x < 160U && nodes_scroll_offset > 0U) --nodes_scroll_offset;
            build_current_screen();
            return;
        }
        if(y < static_cast<std::uint16_t>(kNodesFirstY) ||
           y >= static_cast<std::uint16_t>(kNodesFooterY)) return;
        const std::size_t row = (y - static_cast<std::uint16_t>(kNodesFirstY)) /
                                static_cast<std::uint16_t>(kNodesRowH);
        const std::size_t node_index = nodes_scroll_offset + row;
        if(node_index >= count) return;
        node_selected_protocol = live_nodes[node_index].protocol;
        node_selected_id = live_nodes[node_index].id;
        node_selection_valid = true;
#else
        const std::size_t count = simulator_established_node_count();
        sync_nodes_scroll(count == 0U ? 0U : resolve_simulator_node_selection(), count);
        if (y >= static_cast<std::uint16_t>(kNodesFooterY) &&
            y < static_cast<std::uint16_t>(theme::nav_top) && count > kNodesVisible) {
            if (x >= 160U && nodes_scroll_offset + kNodesVisible < count) ++nodes_scroll_offset;
            else if (x < 160U && nodes_scroll_offset > 0U) --nodes_scroll_offset;
            build_current_screen();
            return;
        }
        if(y < static_cast<std::uint16_t>(kNodesFirstY) ||
           y >= static_cast<std::uint16_t>(kNodesFooterY)) return;
        const std::size_t row = (y - static_cast<std::uint16_t>(kNodesFirstY)) /
                                static_cast<std::uint16_t>(kNodesRowH);
        const std::size_t node_index = nodes_scroll_offset + row;
        if(node_index >= count) return;
        simulator_node_selection = node_index;
        const simulator::NodeSnapshot *selected_node = simulator_established_node(node_index);
        simulator_node_selected_id = selected_node == nullptr ? 0U : selected_node->id;
        simulator_node_selection_valid = selected_node != nullptr;
#endif
        handle_navigation_key(LV_KEY_ENTER);
        return;
    }
    if(current_screen == Screen::node_detail) {
        if (y >= static_cast<std::uint16_t>(kEventBackY) &&
            y < static_cast<std::uint16_t>(theme::nav_top)) {
            handle_navigation_key(LV_KEY_ESC);
            return;
        }
        if (y >= static_cast<std::uint16_t>(kNodeActionY) &&
            y < static_cast<std::uint16_t>(kNodeActionY + kNodeActionH)) {
#if defined(LILYSHARK_DEVICE)
            std::array<LiveNodeSummary, 8> live_nodes{};
            const std::size_t count = collect_live_nodes(live_nodes);
            const LiveNodeSummary *node = nullptr;
            for (std::size_t index = 0; index < count; ++index) {
                if (!live_node_matches(live_nodes[index], node_detail_protocol, node_detail_id)) {
                    continue;
                }
                node = &live_nodes[index];
                break;
            }
            if (node != nullptr &&
                x >= static_cast<std::uint16_t>(kNodeChatX) &&
                x < static_cast<std::uint16_t>(kNodeChatX + kNodeActionW)) {
                open_chat_with_node(node->id, node->label);
                return;
            }
            if (node != nullptr &&
                x >= static_cast<std::uint16_t>(kNodeMapX) &&
                x < static_cast<std::uint16_t>(kNodeMapX + kNodeActionW)) {
                node_selected_protocol = node->protocol;
                node_selected_id = node->id;
                node_selection_valid = true;
                open_field_tab(FieldTab::Map);
                return;
            }
#else
            const simulator::NodeSnapshot *node = simulator_node_detail_selection_valid
                ? simulator_established_node_by_id(simulator_node_detail_id) : nullptr;
            const char *callsign = "NODE";
            if (node != nullptr) {
                for (std::size_t index = 0; index < simulator::kNodeCount; ++index) {
                    if (simulator_live_telemetry.nodes().nodes[index].id != node->id) continue;
                    callsign = nodes[index % nodes.size()].name;
                    break;
                }
            }
            if (node != nullptr &&
                x >= static_cast<std::uint16_t>(kNodeChatX) &&
                x < static_cast<std::uint16_t>(kNodeChatX + kNodeActionW)) {
                open_chat_with_node(node->id, callsign);
                return;
            }
            if (node != nullptr &&
                x >= static_cast<std::uint16_t>(kNodeMapX) &&
                x < static_cast<std::uint16_t>(kNodeMapX + kNodeActionW)) {
                open_field_tab(FieldTab::Map);
                return;
            }
#endif
        }
        return;
    }
    if(current_screen == Screen::map) {
        const auto inside = [](std::uint16_t px, std::uint16_t py, lv_coord_t bx, lv_coord_t by) {
            return px >= static_cast<std::uint16_t>(bx) &&
                   px < static_cast<std::uint16_t>(bx + kMapCtrlW) &&
                   py >= static_cast<std::uint16_t>(by) &&
                   py < static_cast<std::uint16_t>(by + kMapCtrlH);
        };
        // The card overlaps the chip column (card 26..294, chips 278..318), and
        // it is drawn on top, so it has to be hit-tested first or its right
        // edge would silently change the map layer.
        if (map_popup.open) {
            const auto in_card = [&](lv_coord_t bx, lv_coord_t by, lv_coord_t bw,
                                     lv_coord_t bh) noexcept {
                return x >= static_cast<std::uint16_t>(bx) &&
                       x < static_cast<std::uint16_t>(bx + bw) &&
                       y >= static_cast<std::uint16_t>(by) &&
                       y < static_cast<std::uint16_t>(by + bh);
            };
            if (in_card(kPopCloseX, kPopCloseY, kPopCloseW, 18)) {
                map_popup.open = false;
                build_current_screen();
                return;
            }
            if (in_card(kPopMsgX, kPopBtnY, kPopMsgW, kPopBtnH)) {
                const std::uint32_t id = map_popup.id;
                char name[16]{};
                std::snprintf(name, sizeof(name), "%s", map_popup.name);
                map_popup.open = false;
                open_chat_with_node(id, name);
                return;
            }
            if (in_card(kPopTelX, kPopBtnY, kPopTelW, kPopBtnH)) {
                map_popup.open = false;
                map_opened_node_detail = true;
#if defined(LILYSHARK_DEVICE)
                // The selection was already pinned when the card opened.
                if (select_current_node_for_detail()) {
                    current_screen = Screen::node_detail;
                }
#else
                current_screen = Screen::node_detail;
#endif
                build_current_screen();
                return;
            }
            if (in_card(kPopX, kPopY, kPopW, kPopH)) return;
        }
        if (inside(x, y, kMapCtrlX, kMapPlusY)) {
            if (map_zoom < kMapZoomMax) {
                ++map_zoom;
                build_current_screen();
            }
            return;
        }
        if (inside(x, y, kMapCtrlX, kMapMinusY)) {
            if (map_zoom > kMapZoomMin) {
                --map_zoom;
                build_current_screen();
            }
            return;
        }
        if (inside(x, y, kMapCtrlX, kMapSatY)) {
            if (cycle_map_layer()) build_current_screen();
            return;
        }
        if (map_panned && inside(x, y, kMapCtrlX, kMapMapY)) {
            map_pan_east_m = 0.0;
            map_pan_north_m = 0.0;
            map_panned = false;
            build_current_screen();
            return;
        }
        for (std::size_t index = 0; index < map_hit_count; ++index) {
            const MapHit &hit = map_hits[index];
            if (hit.node_index < 0) continue;
            const int dx = static_cast<int>(x) - static_cast<int>(hit.x);
            const int dy = static_cast<int>(y) - static_cast<int>(hit.y);
            // 20 px radius: a fingertip is far wider than the 6 px dot, and at
            // deep zoom two nodes are still comfortably further apart than this.
            if (dx * dx + dy * dy > 400) continue;
            // Open the card over the map rather than replacing the screen.
            map_popup = MapPopup{};
            map_popup.node_index = hit.node_index;
#if defined(LILYSHARK_DEVICE)
            std::array<LiveNodeSummary, 8> live_nodes{};
            const std::size_t count = collect_live_nodes(live_nodes);
            const std::size_t node_index = static_cast<std::size_t>(hit.node_index);
            if (node_index >= count) return;
            const LiveNodeSummary &tapped = live_nodes[node_index];
            map_popup.id = tapped.id;
            std::snprintf(map_popup.name, sizeof(map_popup.name), "%s",
                          tapped.label[0] != '\0' ? tapped.label : "NODE");
            map_popup.has_position = tapped.has_position;
            map_popup.via_net = tapped.heard_via_net && !tapped.heard_on_radio;
            map_popup.lat = tapped.latitude_degrees;
            map_popup.lon = tapped.longitude_degrees;
            node_selected_protocol = tapped.protocol;
            node_selected_id = tapped.id;
            node_selection_valid = true;
#else
            simulator_node_selection = static_cast<std::size_t>(hit.node_index);
            const simulator::NodeSnapshot *selected_node =
                simulator_established_node(simulator_node_selection);
            if (selected_node == nullptr) return;
            simulator_node_selected_id = selected_node->id;
            simulator_node_selection_valid = true;
            simulator_node_detail_id = selected_node->id;
            simulator_node_detail_selection_valid = true;
            map_popup.id = selected_node->id;
            {
                const std::size_t peer = static_cast<std::size_t>(hit.node_index);
                std::snprintf(map_popup.name, sizeof(map_popup.name), "%s",
                              peer < kFieldPeers.size() ? kFieldPeers[peer].name : "NODE");
                if (peer < kFieldPeers.size()) {
                    map_popup.has_position = true;
                    map_popup.lat = kFieldPeers[peer].lat;
                    map_popup.lon = kFieldPeers[peer].lon;
                }
            }
#endif
            // Range and bearing come from the same projection the marks used,
            // so the card can never disagree with the dot it points at.
            {
                const double de = map_last_origin_valid
                    ? (map_popup.lon - map_last_origin_lon) *
                          (111320.0 * std::cos(map_last_origin_lat * 0.017453292519943295))
                    : 0.0;
                const double dn = map_last_origin_valid
                    ? (map_popup.lat - map_last_origin_lat) * 110540.0 : 0.0;
                map_popup.range_m = std::hypot(de, dn);
                map_popup.bearing_deg = map_bearing_deg(de, dn);
            }
            map_popup.open = true;
            build_current_screen();
            return;
        }
        // A tap on empty map dismisses the card.
        if (map_popup.open) {
            map_popup.open = false;
            build_current_screen();
        }
        return;
    }
    if(current_screen == Screen::protocol_detail &&
       y >= static_cast<std::uint16_t>(kEventBackY) &&
       y < static_cast<std::uint16_t>(theme::nav_top)) {
        handle_navigation_key(LV_KEY_ESC);
        return;
    }
    if(current_screen == Screen::identity) {
        if(identity_detail_open) {
            if(y < static_cast<std::uint16_t>(kEventBackY)) return;
            if(x < 68U) handle_navigation_key(LV_KEY_ESC);
            else if(x < 108U) handle_navigation_key(LV_KEY_UP);
            else if(x < 156U) handle_navigation_key(LV_KEY_DOWN);
            else if(x < static_cast<std::uint16_t>(kWatchAcceptX)) handle_navigation_key('X');
            else handle_navigation_key('A');
            return;
        }
        const std::size_t count =
            identity_watch() == nullptr ? 0U : identity_watch()->alertCount();
        if(y < static_cast<std::uint16_t>(kEventsFirstY)) return;
        const std::size_t first = identity_selection < kEventsVisible
                                      ? 0U : identity_selection + 1U - kEventsVisible;
        const std::size_t row = (y - static_cast<std::uint16_t>(kEventsFirstY)) /
                                static_cast<std::uint16_t>(kEventsRowH);
        if(row >= kEventsVisible) {
            handle_navigation_key(x >= 160U ? LV_KEY_DOWN : LV_KEY_UP);
            return;
        }
        if(first + row >= count) return;
        identity_selection = first + row;
        handle_navigation_key(LV_KEY_ENTER);
        return;
    }
    if(current_screen == Screen::events && !event_detail_open &&
       y < static_cast<std::uint16_t>(kEventsFirstY) &&
       x >= static_cast<std::uint16_t>(kWatchChipX)) {
        handle_navigation_key('W');
        return;
    }
    if(current_screen == Screen::events) {
        if(event_detail_open) {
            if(y >= static_cast<std::uint16_t>(kEventBackY)) {
                if (x < 68U) handle_navigation_key(LV_KEY_ESC);
                else if (x < 108U) handle_navigation_key(LV_KEY_UP);
                else handle_navigation_key(LV_KEY_DOWN);
            }
            return;
        }
#if defined(LILYSHARK_DEVICE)
        if (y >= static_cast<std::uint16_t>(kEventsFooterY) &&
            y < static_cast<std::uint16_t>(theme::nav_top) &&
            runtime_event_history.size() > kEventsVisible) {
            if (x >= 160U && events_scroll_offset + kEventsVisible <
                runtime_event_history.size()) {
                ++events_scroll_offset;
            } else if (x < 160U && events_scroll_offset > 0U) {
                --events_scroll_offset;
            }
            build_current_screen();
            return;
        }
        if(y < static_cast<std::uint16_t>(kEventsFirstY) ||
           y >= static_cast<std::uint16_t>(kEventsFooterY) ||
           runtime_event_history.empty()) return;
        const std::size_t row = (y - static_cast<std::uint16_t>(kEventsFirstY)) /
                                static_cast<std::uint16_t>(kEventsRowH);
        const std::size_t candidate = events_scroll_offset + row;
        if(row >= kEventsVisible || candidate >= runtime_event_history.size()) return;
        events_scroll_offset = candidate;
#else
        const simulator::EventsSnapshot &events = simulator_live_telemetry.events();
        if (y >= static_cast<std::uint16_t>(kEventsFooterY) &&
            y < static_cast<std::uint16_t>(theme::nav_top) &&
            events.size > kEventsVisible) {
            if (x >= 160U && events_scroll_offset + kEventsVisible < events.size) {
                ++events_scroll_offset;
            } else if (x < 160U && events_scroll_offset > 0U) {
                --events_scroll_offset;
            }
            build_current_screen();
            return;
        }
        if(y < static_cast<std::uint16_t>(kEventsFirstY) ||
           y >= static_cast<std::uint16_t>(kEventsFooterY)) return;
        const std::size_t row = (y - static_cast<std::uint16_t>(kEventsFirstY)) /
                                static_cast<std::uint16_t>(kEventsRowH);
        const std::size_t candidate = events_scroll_offset + row;
        if(row >= kEventsVisible || candidate >= events.size) return;
        events_scroll_offset = candidate;
#endif
        event_detail_open = true;
        build_current_screen();
        return;
    }
    if(current_screen == Screen::packet_detail &&
       y >= static_cast<std::uint16_t>(kEventBackY) &&
       y < static_cast<std::uint16_t>(theme::nav_top) &&
       x < static_cast<std::uint16_t>(kEventBackX + kEventBackW)) {
        handle_navigation_key(LV_KEY_ESC);
        return;
    }
    if(current_screen == Screen::packet_detail && x < 38U && y >= 27U &&
       y < static_cast<std::uint16_t>(kEventBackY)) {
        const std::size_t row = (y - 27U) / 37U;
        if(row < packet_detail_tabs.size()) {
            packet_detail_tab = row;
            build_current_screen();
        }
        return;
    }
    if(current_screen == Screen::protocols && y >= 50U && y < 207U) {
        const std::size_t row = (y - 50U) / 26U;
        if(row < protocol_health_labels.size()) {
            protocols_selection = row;
            build_current_screen();
        }
        return;
    }
    if(current_screen == Screen::timeline &&
       y >= static_cast<std::uint16_t>(kTlChipY) &&
       y < static_cast<std::uint16_t>(kTlChipY + kTlChipH + 2) &&
       x >= static_cast<std::uint16_t>(kTlChipX0)) {
        const std::size_t chip = static_cast<std::size_t>(
            (x - static_cast<std::uint16_t>(kTlChipX0)) /
            static_cast<std::uint16_t>(kTlChipGap));
        if (chip < 5U) {
            timeline_filter_selection = chip;
            build_current_screen();
        }
        return;
    }
    if(current_screen == Screen::survey &&
       y >= static_cast<std::uint16_t>(kSurveyActY) &&
       y < static_cast<std::uint16_t>(kSurveyActY + kSurveyActH)) {
        // Where the capture leads. Guarded on there being a result, so the
        // buttons drawn muted before a run do nothing when pressed.
#if defined(LILYSHARK_DEVICE)
        const bool ready = survey_has_result && !survey_running;
#else
        const bool ready = simulator_live_telemetry.survey().complete &&
                           !simulator_live_telemetry.survey().running;
#endif
        if (ready) {
            current_screen = survey_action_screen(x);
            app_shell.closeToAnalyzer();
            build_current_screen();
        }
        return;
    }
    if((current_screen == Screen::spectrum || current_screen == Screen::survey) &&
       y >= static_cast<std::uint16_t>(kToolStripY) &&
       y < static_cast<std::uint16_t>(theme::nav_top)) {
        if (current_screen == Screen::spectrum && x < 118U) {
            const SpectrumScanMode next = x < 62U ? SpectrumScanMode::FastNarrow
                                                  : SpectrumScanMode::DeepBand;
            if (apply_spectrum_scan_mode(next)) build_current_screen();
            return;
        }
        if (x >= static_cast<std::uint16_t>(kToolChipX)) {
            handle_navigation_key(LV_KEY_ENTER);
        }
    }
}

} // namespace
