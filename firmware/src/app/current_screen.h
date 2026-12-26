#pragma once

// Builds whichever screen is up.

#include "chat/screen.h"
#include "chat/state.h"
#include "drawing.h"
#include "layout.h"
#include "screens/airtime.h"
#include "screens/events.h"
#include "screens/map.h"
#include "screens/messages.h"
#include "screens/node_detail.h"
#include "screens/nodes.h"
#include "screens/packet_detail.h"
#include "screens/protocols.h"
#include "screens/spectrum.h"
#include "screens/survey.h"
#include "screens/timeline.h"
#include "screens/traffic.h"
#include "screens/watch.h"
#include "shell/settings.h"
#include "state.h"

namespace {

void build_current_screen()
{
    root = lv_screen_active();
    lv_obj_clean(root);
    theme::style_screen(root);
    lv_obj_add_flag(root, LV_OBJ_FLAG_CLICKABLE);
    trace_buffer_index = 0;

    if (chat_open) {
        build_chat(root);
    } else if(app_shell.route() != ShellRoute::Analyzer) {
        build_shell_screen(root);
    } else {
        switch(current_screen) {
            case Screen::traffic: build_traffic(root); break;
            case Screen::traffic_filter: build_traffic_filter(root); break;
            case Screen::protocols: build_protocols(root); break;
            case Screen::protocol_detail: build_protocol_detail(root); break;
            case Screen::spectrum: build_spectrum(root); break;
            case Screen::nodes: build_nodes(root); break;
            case Screen::node_detail: build_node_detail(root); break;
            case Screen::packet_detail: build_packet_detail(root); break;
            case Screen::map: build_map(root); break;
            case Screen::survey: build_survey(root); break;
            case Screen::utilization: build_utilization(root); break;
            case Screen::timeline: build_timeline(root); break;
            case Screen::events: build_events(root); break;
            case Screen::messages: build_messages(root); break;
            case Screen::identity: build_identity(root); break;
            case Screen::count: break;
        }
    }
    if (field_chrome_active()) {
        FieldTab nav = FieldTab::Count;
        const ShellRoute route = app_shell.route();
        if (chat_open) nav = FieldTab::Chat;
        else if (route == ShellRoute::Home) nav = FieldTab::Lily;
        else if (route == ShellRoute::Analyzer) nav = field_tab;
        add_field_nav(root, nav);
    }
}

} // namespace
