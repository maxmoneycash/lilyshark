#pragma once

// Reads the simulator's screen back as pixels: the golden hashes, the animation
// test and the README's live frames.

#if !defined(LILYSHARK_DEVICE)

#include "../chat/log.h"
#include "../chat/state.h"
#include "../chat/threads.h"
#include "../current_screen.h"
#include "../input/keys.h"
#include "../input/navigation.h"
#include "../input/touch.h"
#include "../layout.h"
#include "../shell/channel_keys.h"
#include "../spectrum_plot.h"
#include "../state.h"
#include "interaction_test.h"
#include "traffic.h"

namespace {

constexpr std::size_t simulator_frame_pixel_count =
    static_cast<std::size_t>(theme::screen_width) *
    static_cast<std::size_t>(theme::screen_height);
alignas(4) std::array<std::uint16_t, simulator_frame_pixel_count> simulator_frame_buffer{};

void simulator_frame_flush(lv_display_t *display, const lv_area_t *, std::uint8_t *) noexcept
{
    lv_display_flush_ready(display);
}

std::uint64_t hash_simulator_frame() noexcept
{
    // Hash logical RGB565 values in a fixed byte order so the golden output is
    // independent of host endianness.
    std::uint64_t hash = 14695981039346656037ULL;
    for(const std::uint16_t pixel : simulator_frame_buffer) {
        hash ^= static_cast<std::uint8_t>(pixel >> 8U);
        hash *= 1099511628211ULL;
        hash ^= static_cast<std::uint8_t>(pixel & 0xffU);
        hash *= 1099511628211ULL;
    }
    return hash;
}

std::uint64_t hash_simulator_region(std::size_t x, std::size_t y,
                                    std::size_t width, std::size_t height) noexcept
{
    std::uint64_t hash = 14695981039346656037ULL;
    const std::size_t maximum_x = (x + width) < static_cast<std::size_t>(theme::screen_width)
        ? x + width : static_cast<std::size_t>(theme::screen_width);
    const std::size_t maximum_y = (y + height) < static_cast<std::size_t>(theme::screen_height)
        ? y + height : static_cast<std::size_t>(theme::screen_height);
    for(std::size_t row = y; row < maximum_y; ++row) {
        for(std::size_t column = x; column < maximum_x; ++column) {
            const std::uint16_t pixel = simulator_frame_buffer[
                row * static_cast<std::size_t>(theme::screen_width) + column];
            hash ^= static_cast<std::uint8_t>(pixel >> 8U);
            hash *= 1099511628211ULL;
            hash ^= static_cast<std::uint8_t>(pixel & 0xffU);
            hash *= 1099511628211ULL;
        }
    }
    return hash;
}

std::uint64_t hash_simulator_spectrum_canvas() noexcept
{
    // The scan cursor and status copy are drawn outside this buffer. Hashing
    // the canvas itself proves that measured-power cells changed, rather than
    // letting moving chrome satisfy the animation gate.
    std::uint64_t hash = 14695981039346656037ULL;
    for(const std::uint8_t value : spectrum_buffer) {
        hash ^= value;
        hash *= 1099511628211ULL;
    }
    return hash;
}

bool write_simulator_frame(const char *directory, const char *group,
                           std::size_t index) noexcept
{
    if(directory == nullptr || directory[0] == '\0') return false;
    char path[512]{};
    if(std::strcmp(group, "live") == 0) {
        std::snprintf(path, sizeof(path), "%s/%s-%03zu.ppm", directory, group, index + 1U);
    } else {
        std::snprintf(path, sizeof(path), "%s/%s-%02zu.ppm", directory, group, index + 1U);
    }
    std::FILE *file = std::fopen(path, "wb");
    if(file == nullptr) return false;
    std::fprintf(file, "P6\n%d %d\n255\n", theme::screen_width, theme::screen_height);
    bool wrote = true;
    for(const std::uint16_t pixel : simulator_frame_buffer) {
        const std::uint8_t red = static_cast<std::uint8_t>(((pixel >> 11U) & 0x1fU) * 255U / 31U);
        const std::uint8_t green = static_cast<std::uint8_t>(((pixel >> 5U) & 0x3fU) * 255U / 63U);
        const std::uint8_t blue = static_cast<std::uint8_t>((pixel & 0x1fU) * 255U / 31U);
        const std::uint8_t rgb[3] = {red, green, blue};
        wrote = std::fwrite(rgb, 1U, sizeof(rgb), file) == sizeof(rgb) && wrote;
    }
    return std::fclose(file) == 0 && wrote;
}

bool run_simulator_animation_test() noexcept
{
    constexpr std::array<Screen, 11> animated_screens = {{
        Screen::traffic, Screen::protocols, Screen::protocol_detail, Screen::spectrum, Screen::nodes,
        Screen::node_detail, Screen::map, Screen::survey, Screen::utilization,
        Screen::timeline, Screen::events,
    }};
    lv_display_t *display = lv_display_create(theme::screen_width, theme::screen_height);
    if(!expect_simulator_state(display != nullptr, "animation display allocation")) return false;
    lv_display_set_color_format(display, LV_COLOR_FORMAT_RGB565);
    lv_display_set_buffers(display, simulator_frame_buffer.data(), nullptr,
                           sizeof(simulator_frame_buffer), LV_DISPLAY_RENDER_MODE_FULL);
    lv_display_set_flush_cb(display, simulator_frame_flush);

    bool passed = true;
    app_shell.closeToAnalyzer();
    for(const Screen screen : animated_screens) {
        simulator_live_telemetry.reset();
        map_zoom = kMapZoomDefault;
        map_satellite = true;
        map_chart = false;
        nodes_scroll_offset = 0;
        simulator_node_detail_id = 0U;
        simulator_node_detail_selection_valid = false;
        if(screen == Screen::node_detail) {
            simulator_node_selection = 0U;
            const simulator::NodeSnapshot *node = simulator_established_node(0U);
            if(node != nullptr) {
                simulator_node_detail_id = node->id;
                simulator_node_detail_selection_valid = true;
            }
        }
        simulator_survey_running = screen == Screen::survey;
        if(simulator_survey_running) (void)simulator_live_telemetry.setSurveyRunning(true);
        simulator_spectrum_scanning = screen == Screen::spectrum;
        simulator_spectrum_cancelled = false;
        simulator_spectrum_partial_points = 0U;
        spectrum_scan_mode = SpectrumScanMode::FastNarrow;
        if(simulator_spectrum_scanning) {
            simulator_spectrum_started_ms = simulator_live_telemetry.elapsedMilliseconds();
            simulator_live_telemetry.setCapturePaused(true);
        }
        events_scroll_offset = 0U;
        event_detail_open = false;
        current_screen = screen;
        build_current_screen();
        lv_refr_now(display);
        const bool spectrum_plot = screen == Screen::spectrum;
        const std::uint64_t before = spectrum_plot
            ? hash_simulator_spectrum_canvas()
            : hash_simulator_region(0U, 22U, 320U, 201U);

        const std::uint32_t duration_ms = screen == Screen::events ? 8500U :
            (screen == Screen::node_detail ? 12000U : 2500U);
        std::uint32_t advanced_ms = 0U;
        while(advanced_ms < duration_ms) {
            const std::uint32_t step = (duration_ms - advanced_ms) < 100U
                ? duration_ms - advanced_ms : 100U;
            advance_simulator_live_data(step);
            advanced_ms += step;
        }
        build_current_screen();
        lv_refr_now(display);
        const std::uint64_t after = spectrum_plot
            ? hash_simulator_spectrum_canvas()
            : hash_simulator_region(0U, 22U, 320U, 201U);
        std::fprintf(stderr, "Lilyshark motion %s: %016llx -> %016llx\n",
                     screen_names[static_cast<std::size_t>(screen)],
                     static_cast<unsigned long long>(before),
                     static_cast<unsigned long long>(after));
        if(before == after) {
            std::fprintf(stderr, "Simulator animation failed: %s is frozen\n",
                         screen_names[static_cast<std::size_t>(screen)]);
            passed = false;
        }
    }
    if(passed) std::fprintf(stderr, "Lilyshark simulator animation test passed\n");
    return passed;
}

bool run_simulator_render_test() noexcept
{
    // Hash pixels only against tiles that are committed to the repository. A
    // /tmp cache left by an earlier run, or a live tile fetch, would otherwise
    // make a "deterministic pixel" test depend on the machine it runs on.
    map_bundled_tiles_only = true;
    // Seeded before the sweep so MESSAGES and CHAT are both hashed with real
    // content. An empty screen hashes just as stably and catches nothing.
    chat_push("RANGER", "AT THE GATE, HEADING UP", false, 0xffffffffU, "09:14");
    chat_push("LILY", "COPY. TEN MINUTES OUT.", true, 0xffffffffU, "09:15");
    chat_push("RANGER", "TRACK IS WASHED OUT PAST THE CREEK", false, 0xffffffffU, "09:18");
    constexpr std::array<std::uint64_t, static_cast<std::size_t>(Screen::count)> expected_hashes = {{
        0xa9a8caf8710d718cULL, 0x1ece8eb6c377bf50ULL, 0x589780aa76be3d04ULL,
        0x932ca408b25d655fULL, 0x585c646383e0891bULL, 0x3d61199a6d61d28cULL,
        0xf4b6c2d6b15e0fb6ULL, 0xc65716ef1a15e073ULL, 0xa8eff425eda6052fULL,
        0xdd632ff9d4435212ULL, 0xcf2986864dd6c8e7ULL, 0xae5f04f11f7d4fb1ULL,
        0x20e13b07fdb6ce16ULL, 0x30bec8074daba286ULL, 0xf7376fa9618b21f1ULL,
    }};
    constexpr std::array<ShellRoute, 17> shell_routes = {{
        ShellRoute::Splash,
        ShellRoute::OnboardingWelcome,
        ShellRoute::OnboardingCapabilities,
        ShellRoute::OnboardingNetwork,
        ShellRoute::OnboardingProfile,
        ShellRoute::OnboardingControls,
        ShellRoute::OnboardingReadiness,
        ShellRoute::Home,
        ShellRoute::RadioProfiles,
        ShellRoute::Settings,
        ShellRoute::Storage,
        ShellRoute::DeviceStatus,
        ShellRoute::DisplayInput,
        ShellRoute::Help,
        ShellRoute::About,
        ShellRoute::SpectrumConfirmation,
        ShellRoute::ResetConfirmation,
    }};
    constexpr std::array<const char *, shell_routes.size()> shell_names = {{
        "SPLASH", "SETUP WELCOME", "SETUP CAPABILITIES", "SETUP NETWORK", "SETUP PROFILE",
        "SETUP CONTROLS", "SETUP READY",
        "HOME", "RADIO PROFILE", "SETTINGS", "STORAGE", "DEVICE STATUS",
        "DISPLAY & INPUT", "HELP", "ABOUT", "SPECTRUM WARNING", "RESET SETUP",
    }};
    constexpr std::array<std::uint64_t, shell_routes.size()> shell_expected_hashes = {{
        0xa066240e572f0e6aULL, 0xc5b0a37165196304ULL, 0x5a888ea669861709ULL,
        0x0e1e58dbe10ceb99ULL, 0xf09c94be29f485c8ULL, 0xe0b75191155d9d8dULL,
        0x0e8d5caa0f3b18beULL, 0x43e1c64bb1473281ULL, 0xa5f1195758e803beULL,
        0x88a5b508b56dff44ULL, 0x8328031fef8d34f8ULL, 0x1e803963e44d0632ULL,
        0xde0a7b1d16ecf53aULL, 0x8c8db5916ad0173eULL, 0x14f80c364b5d4568ULL,
        0xf578164f2be03c49ULL, 0x32d5549990606725ULL,
    }};

    lv_display_t *display = lv_display_create(theme::screen_width, theme::screen_height);
    if(!expect_simulator_state(display != nullptr, "headless display allocation")) return false;
    lv_display_set_color_format(display, LV_COLOR_FORMAT_RGB565);
    lv_display_set_buffers(display, simulator_frame_buffer.data(), nullptr,
                           sizeof(simulator_frame_buffer), LV_DISPLAY_RENDER_MODE_FULL);
    lv_display_set_flush_cb(display, simulator_frame_flush);

    std::array<std::uint64_t, static_cast<std::size_t>(Screen::count)> observed_hashes{};
    const char *render_directory = std::getenv("LILYSHARK_RENDER_DIR");
    const std::uint16_t background = lv_color_to_u16(theme::background());
    bool passed = true;
    simulator_live_telemetry.reset();
    map_zoom = kMapZoomDefault;
    map_satellite = true;
    map_chart = false;
    nodes_scroll_offset = 0;
    map_opened_node_detail = false;
    traffic_filter = TrafficFilter{};
    focus_simulator_inspector_packet();
    simulator_packet_detail_sample_valid = false;
    (void)select_simulator_packet_for_detail();
    simulator_node_selection = 0U;
    simulator_node_selection_valid = false;
    (void)resolve_simulator_node_selection();
    const simulator::NodeSnapshot *render_node =
        simulator_established_node(simulator_node_selection);
    simulator_node_detail_id = render_node == nullptr ? 0U : render_node->id;
    simulator_node_detail_selection_valid = render_node != nullptr;
    app_shell.closeToAnalyzer();
    for(std::size_t index = 0; index < static_cast<std::size_t>(Screen::count); ++index) {
        current_screen = static_cast<Screen>(index);
        if (current_screen == Screen::map) field_tab = FieldTab::Map;
        else if (current_screen == Screen::nodes ||
                 current_screen == Screen::node_detail) {
            field_tab = FieldTab::Nodes;
        } else {
            field_tab = FieldTab::Radio;
        }
        build_current_screen();
        lv_refr_now(display);
        write_simulator_frame(render_directory, "analyzer", index);

        const std::uint64_t hash = hash_simulator_frame();
        observed_hashes[index] = hash;
        std::size_t foreground_pixels = 0;
        for(const std::uint16_t pixel : simulator_frame_buffer) {
            if(pixel != background) ++foreground_pixels;
        }

        std::fprintf(stderr,
                     "Lilyshark render %s: fnv1a=%016llx foreground=%zu\n",
                     screen_names[index], static_cast<unsigned long long>(hash),
                     foreground_pixels);
        if(foreground_pixels < 1000U) {
            std::fprintf(stderr, "Simulator render failed: %s is nearly blank\n",
                         screen_names[index]);
            passed = false;
        }
        if(hash != expected_hashes[index]) {
            std::fprintf(stderr,
                         "Simulator render failed: %s expected %016llx\n",
                         screen_names[index],
                         static_cast<unsigned long long>(expected_hashes[index]));
            passed = false;
        }
    }

    for(std::size_t left = 0; left < observed_hashes.size(); ++left) {
        for(std::size_t right = left + 1; right < observed_hashes.size(); ++right) {
            if(observed_hashes[left] == observed_hashes[right]) {
                std::fprintf(stderr, "Simulator render failed: %s and %s are identical\n",
                             screen_names[left], screen_names[right]);
                passed = false;
            }
        }
    }
    std::array<std::uint64_t, shell_routes.size()> shell_observed_hashes{};
    for(std::size_t index = 0; index < shell_routes.size(); ++index) {
        (void)app_shell.replace(shell_routes[index]);
        build_current_screen();
        lv_refr_now(display);
        write_simulator_frame(render_directory, "shell", index);
        const std::uint64_t hash = hash_simulator_frame();
        shell_observed_hashes[index] = hash;
        std::size_t foreground_pixels = 0;
        for(const std::uint16_t pixel : simulator_frame_buffer) {
            if(pixel != background) ++foreground_pixels;
        }
        std::fprintf(stderr,
                     "Lilyshark render %s: fnv1a=%016llx foreground=%zu\n",
                     shell_names[index], static_cast<unsigned long long>(hash), foreground_pixels);
        if(foreground_pixels < 1000U) {
            std::fprintf(stderr, "Simulator render failed: %s is nearly blank\n",
                         shell_names[index]);
            passed = false;
        }
        if(hash != shell_expected_hashes[index]) {
            std::fprintf(stderr,
                         "Simulator render failed: %s expected %016llx\n",
                         shell_names[index],
                         static_cast<unsigned long long>(shell_expected_hashes[index]));
            passed = false;
        }
    }
    for(std::size_t left = 0; left < shell_observed_hashes.size(); ++left) {
        for(std::size_t right = left + 1; right < shell_observed_hashes.size(); ++right) {
            if(shell_observed_hashes[left] == shell_observed_hashes[right]) {
                std::fprintf(stderr, "Simulator render failed: %s and %s are identical\n",
                             shell_names[left], shell_names[right]);
                passed = false;
            }
        }
    }

    constexpr std::array<const char *, 8> interaction_names = {{
        "PACKET PKT", "PACKET RF", "PACKET DEC", "PACKET HEX",
        "PACKET RAW", "PACKET HEX PAGE 2", "PACKET HEX PAGE 3", "EVENT DETAIL",
    }};
    constexpr std::array<std::uint64_t, interaction_names.size()> interaction_expected_hashes = {{
        0xc65716ef1a15e073ULL, 0xf547fbe95b5fade1ULL, 0x6a4a768a9799b435ULL,
        0x4083790c3d07ccf8ULL, 0x583291435b1ac2d5ULL, 0xc8878fdbe8501d07ULL,
        0x5645d3e05546937fULL, 0xaa632a3721716d88ULL,
    }};
    traffic_filter = TrafficFilter{};
    focus_simulator_inspector_packet();
    simulator_packet_detail_sample_valid = false;
    (void)select_simulator_packet_for_detail();
    for(std::size_t index = 0; index < interaction_names.size(); ++index) {
        app_shell.closeToAnalyzer();
        event_detail_open = index == interaction_names.size() - 1U;
        events_scroll_offset = 0U;
        if(event_detail_open) {
            current_screen = Screen::events;
        } else {
            current_screen = Screen::packet_detail;
            packet_detail_tab = index < 5U ? index : 3U;
            packet_detail_byte_offset = index < 5U ? 0U : (index - 4U) * 40U;
        }
        build_current_screen();
        lv_refr_now(display);
        write_simulator_frame(render_directory, "interaction", index);
        const std::uint64_t hash = hash_simulator_frame();
        std::size_t foreground_pixels = 0U;
        for(const std::uint16_t pixel : simulator_frame_buffer) {
            if(pixel != background) ++foreground_pixels;
        }
        std::fprintf(stderr,
                     "Lilyshark render %s: fnv1a=%016llx foreground=%zu\n",
                     interaction_names[index], static_cast<unsigned long long>(hash),
                     foreground_pixels);
        if(foreground_pixels < 1000U) {
            std::fprintf(stderr, "Simulator render failed: %s is nearly blank\n",
                         interaction_names[index]);
            passed = false;
        }
        if(hash != interaction_expected_hashes[index]) {
            std::fprintf(stderr,
                         "Simulator render failed: %s expected %016llx\n",
                         interaction_names[index],
                         static_cast<unsigned long long>(interaction_expected_hashes[index]));
            passed = false;
        }
    }
    event_detail_open = false;
    events_scroll_offset = 0U;
    packet_detail_byte_offset = 0U;
    packet_detail_tab = 0U;
    // The map node card: a screen state with no other coverage, and the
    // one an operator uses to reach a peer's numbers or message them.
    app_shell.closeToAnalyzer();
    current_screen = Screen::map;
    field_tab = FieldTab::Map;
    app_settings.gps_enabled = true;
    build_current_screen();
    int card_row = -1;
    lv_coord_t card_x = 0;
    lv_coord_t card_y = 0;
    while (map_zoom > kMapZoomMin && card_row < 0) {
        for (std::size_t index = 0; index < map_hit_count; ++index) {
            if (map_hits[index].node_index < 0) continue;
            card_row = map_hits[index].node_index;
            card_x = map_hits[index].x;
            card_y = map_hits[index].y;
            break;
        }
        if (card_row < 0) handle_navigation_key('-');
    }
    if (card_row >= 0) {
        handle_touch_tap(static_cast<std::uint16_t>(card_x),
                         static_cast<std::uint16_t>(card_y));
        lv_refr_now(display);
        if (render_directory != nullptr) {
                (void)write_simulator_frame(render_directory, "field", 1);
            }
        // Hashed as well as written: the marks used to draw over the card,
        // and no behavioural test noticed because every assertion about it
        // passed while it was being painted through.
        constexpr std::uint64_t kMapNodeCardHash = 0xb536a512743c1bc2ULL;
        const std::uint64_t card_hash = hash_simulator_frame();
        std::fprintf(stderr, "Lilyshark render MAP NODE CARD: fnv1a=%016llx\n",
                     static_cast<unsigned long long>(card_hash));
        if(card_hash != kMapNodeCardHash) {
            std::fprintf(stderr,
                         "Simulator render failed: MAP NODE CARD expected %016llx\n",
                         static_cast<unsigned long long>(kMapNodeCardHash));
            passed = false;
        }
        map_popup.open = false;
        build_current_screen();
    }

    // Somewhere there is no picture of. It must say so, and draw nothing that
    // could be taken for a street.
    {
        const int saved_zoom = map_zoom;
        map_zoom = 22;
        build_current_screen();
        lv_refr_now(display);
        if (render_directory != nullptr) {
            (void)write_simulator_frame(render_directory, "map-empty", 0);
        }
        constexpr std::uint64_t kMapEmptyHash = 0xd9d326fd14a6cad7ULL;
        const std::uint64_t hash = hash_simulator_frame();
        std::fprintf(stderr, "Lilyshark render MAP EMPTY: fnv1a=%016llx\n",
                     static_cast<unsigned long long>(hash));
        if(hash != kMapEmptyHash) {
            std::fprintf(stderr, "Simulator render failed: MAP EMPTY expected %016llx\n",
                         static_cast<unsigned long long>(kMapEmptyHash));
            passed = false;
        }
        map_zoom = saved_zoom;
        build_current_screen();
    }

    // Chat had no pixel coverage of any kind, despite being one of the two
    // screens the device exists to drive. A conversation with lines in it,
    // hashed like everything else.
    {
        open_field_tab(FieldTab::Chat);
        build_current_screen();
        lv_refr_now(display);
        if (render_directory != nullptr) {
            (void)write_simulator_frame(render_directory, "chat", 0);
        }
        constexpr std::uint64_t kChatHash = 0xce68cfe6c5188638ULL;
        const std::uint64_t chat_hash = hash_simulator_frame();
        std::size_t chat_ink = 0U;
        for(const std::uint16_t pixel : simulator_frame_buffer) {
            if(pixel != background) ++chat_ink;
        }
        std::fprintf(stderr, "Lilyshark render CHAT: fnv1a=%016llx foreground=%zu\n",
                     static_cast<unsigned long long>(chat_hash), chat_ink);
        if(chat_ink < 1000U) {
            std::fprintf(stderr, "Simulator render failed: CHAT is nearly blank\n");
            passed = false;
        }
        if(chat_hash != kChatHash) {
            std::fprintf(stderr, "Simulator render failed: CHAT expected %016llx\n",
                         static_cast<unsigned long long>(kChatHash));
            passed = false;
        }
        // The same screen on MeshCore: a long message wraps, a receipt shows, and
        // the Meshtastic conversation above is nowhere in it.
        chat_use_network(ChatNetwork::MeshCore);
        chat_push("Ana", "Snow line is at 2100 m. We are turning back at the saddle and "
                         "should reach the hut before dark.", false, 0xffffffffU, "16:20");
        chat_push("ME", "Copy. Kettle is on.", true, 0xffffffffU, "16:22");
        chat_push("Ana", "Meet at the lower gate instead?", false, 0x9c41d207U, "16:31");
        chat_push("ME", "Yes. Bring the long rope, the short one is wet.", true, 0x9c41d207U,
                  "16:32", 77U);
        (void)chat_mark_delivered(ChatNetwork::MeshCore, 77U);
        chat_remember_peer(0x9c41d207U, "Ana");
        constexpr std::uint64_t kMeshCorePublicHash = 0x0491398495927c2bULL;
        constexpr std::uint64_t kMeshCoreDirectHash = 0xcddf8c3c99d05655ULL;
        for(std::size_t thread = 0; thread < 2U; ++thread) {
            chat_peer_index = thread;
            build_current_screen();
            lv_refr_now(display);
            if (render_directory != nullptr) {
                (void)write_simulator_frame(render_directory, "meshcore-chat", thread);
            }
            const char *name = thread == 0U ? "MESHCORE PUBLIC" : "MESHCORE DIRECT";
            const std::uint64_t expected = thread == 0U ? kMeshCorePublicHash
                                                        : kMeshCoreDirectHash;
            const std::uint64_t hash = hash_simulator_frame();
            std::fprintf(stderr, "Lilyshark render %s: fnv1a=%016llx\n", name,
                         static_cast<unsigned long long>(hash));
            if(hash != expected) {
                std::fprintf(stderr, "Simulator render failed: %s expected %016llx\n", name,
                             static_cast<unsigned long long>(expected));
                passed = false;
            }
        }
        chat_use_network(ChatNetwork::Meshtastic);
        open_field_tab(FieldTab::Map);
        build_current_screen();
    }

    // The channel key list, holding a key. It is the only screen that draws a
    // fingerprint, and the one screen where a drawing mistake would put key
    // material into a screenshot, so it is hashed with a key in it rather than
    // in the empty state that says nothing about either.
    {
        std::uint8_t golden_key[kChannelKeySize]{};
        (void)parseChannelKeyHex("8a1c0f43d29b57e6104fb8237ce5a90d", golden_key,
                                 sizeof(golden_key));
        std::size_t golden_slot = 0U;
        const bool staged =
            channel_keys.add("NORTH RIDGE", golden_key, sizeof(golden_key), golden_slot) ==
            ChannelKeyResult::Ok;
        (void)app_shell.replace(ShellRoute::Settings);
        open_channel_keys();
        build_current_screen();
        lv_refr_now(display);
        if (render_directory != nullptr) {
            (void)write_simulator_frame(render_directory, "channel-keys", 0);
        }
        constexpr std::uint64_t kChannelKeysHash = 0x7041927866f86d8aULL;
        const std::uint64_t keys_hash = hash_simulator_frame();
        std::size_t keys_ink = 0U;
        for(const std::uint16_t pixel : simulator_frame_buffer) {
            if(pixel != background) ++keys_ink;
        }
        std::fprintf(stderr, "Lilyshark render CHANNEL KEYS: fnv1a=%016llx foreground=%zu\n",
                     static_cast<unsigned long long>(keys_hash), keys_ink);
        if(keys_ink < 1000U) {
            std::fprintf(stderr, "Simulator render failed: CHANNEL KEYS is nearly blank\n");
            passed = false;
        }
        if(keys_hash != kChannelKeysHash) {
            std::fprintf(stderr, "Simulator render failed: CHANNEL KEYS expected %016llx\n",
                         static_cast<unsigned long long>(kChannelKeysHash));
            passed = false;
        }
        close_channel_keys();
        if(staged) (void)channel_keys.remove(golden_slot);
        build_current_screen();
    }

    // A completed sweep, with the traces and the channel marker over it. The
    // spectrum screen's golden frame is otherwise the empty state, which hashes
    // just as stably while covering none of the drawing that matters.
    {
        current_screen = Screen::spectrum;
        app_shell.closeToAnalyzer();
        simulator_spectrum_scanning = false;
        simulator_spectrum_cancelled = false;
        simulator_spectrum_started_ms = 0U;
        simulator_spectrum_partial_points = simulator_spectrum_total_points();
        for(std::size_t step = 0U; step < 12U; ++step) advance_simulator_live_data(1000U);
        build_current_screen();
        lv_refr_now(display);
        if (render_directory != nullptr) {
            (void)write_simulator_frame(render_directory, "spectrum", 0);
        }
        constexpr std::uint64_t kSpectrumSweptHash = 0xffcf0ecfb8d8ec86ULL;
        const std::uint64_t swept_hash = hash_simulator_frame();
        std::size_t swept_ink = 0U;
        for(const std::uint16_t pixel : simulator_frame_buffer) {
            if(pixel != background) ++swept_ink;
        }
        std::fprintf(stderr, "Lilyshark render SPECTRUM SWEPT: fnv1a=%016llx foreground=%zu\n",
                     static_cast<unsigned long long>(swept_hash), swept_ink);
        if(swept_ink < 1000U) {
            std::fprintf(stderr, "Simulator render failed: SPECTRUM SWEPT is nearly blank\n");
            passed = false;
        }
        if(swept_hash != kSpectrumSweptHash) {
            std::fprintf(stderr, "Simulator render failed: SPECTRUM SWEPT expected %016llx\n",
                         static_cast<unsigned long long>(kSpectrumSweptHash));
            passed = false;
        }
        simulator_spectrum_partial_points = 0U;
        current_screen = Screen::map;
        field_tab = FieldTab::Map;
        app_shell.closeToAnalyzer();
        build_current_screen();
    }

    // One finding, opened: the frame that has to explain itself to somebody
    // who has never heard of a public key.
    {
        current_screen = Screen::identity;
        field_tab = FieldTab::Radio;
        app_shell.closeToAnalyzer();
        identity_selection = 1U;
        identity_detail_open = true;
        build_current_screen();
        lv_refr_now(display);
        if (render_directory != nullptr) {
            (void)write_simulator_frame(render_directory, "watch", 0);
        }
        constexpr std::uint64_t kWatchDetailHash = 0x30d0e7052bff19d5ULL;
        const std::uint64_t watch_hash = hash_simulator_frame();
        std::size_t watch_ink = 0U;
        for(const std::uint16_t pixel : simulator_frame_buffer) {
            if(pixel != background) ++watch_ink;
        }
        std::fprintf(stderr, "Lilyshark render WATCH DETAIL: fnv1a=%016llx foreground=%zu\n",
                     static_cast<unsigned long long>(watch_hash), watch_ink);
        if(watch_hash != kWatchDetailHash) {
            std::fprintf(stderr, "Simulator render failed: WATCH DETAIL expected %016llx\n",
                         static_cast<unsigned long long>(kWatchDetailHash));
            passed = false;
        }
        identity_detail_open = false;
        identity_selection = 0U;
        current_screen = Screen::map;
        field_tab = FieldTab::Map;
        build_current_screen();
    }

    if(passed) std::fprintf(stderr, "Lilyshark simulator render test passed\n");
    if (render_directory != nullptr) {
        chat_remember_peer(0x11223344U, "FJELL");
        chat_remember_peer(0x55667788U, "HYTTA");
        chat_push("FJELL", "anyone on LongFast", false, 0xffffffffU, "12:01");
        chat_push("ME", "here. twin peaks", true, 0xffffffffU, "12:02");
        chat_push("HYTTA", "copy. lunch at 13", false, 0xffffffffU, "12:03");
        chat_push("FJELL", "trail is clear", false, 0xffffffffU, "12:04");
        chat_push("ME", "moving north", true, 0xffffffffU, "12:05");
        chat_push("HYTTA", "ack. see you there", false, 0xffffffffU, "12:06");
        chat_push("FJELL", "trailhead in 10", false, 0x11223344U, "12:07");
        chat_push("HYTTA", "bring water", false, 0x55667788U, "12:08");
        chat_open = true;
        field_tab = FieldTab::Chat;
        build_current_screen();
        lv_refr_now(display);
        (void)write_simulator_frame(render_directory, "field", 0);
        chat_open = false;

    }

    return passed;
}

bool run_simulator_readme_frames(const char *directory) noexcept
{
    if(directory == nullptr || directory[0] == '\0') {
        std::fprintf(stderr, "--readme-frames requires an existing output directory\n");
        return false;
    }

    lv_display_t *display = lv_display_create(theme::screen_width, theme::screen_height);
    if(!expect_simulator_state(display != nullptr, "README display allocation")) return false;
    lv_display_set_color_format(display, LV_COLOR_FORMAT_RGB565);
    lv_display_set_buffers(display, simulator_frame_buffer.data(), nullptr,
                           sizeof(simulator_frame_buffer), LV_DISPLAY_RENDER_MODE_FULL);
    lv_display_set_flush_cb(display, simulator_frame_flush);

    reset_simulator_demo();
    onboarding_complete = true;
    app_settings.onboarding_complete = true;
    app_shell.closeToAnalyzer();
    current_screen = Screen::traffic;

    // Fill the rolling windows before recording. Fixed 100 ms increments keep
    // this byte-identical across hosts and exercise the normal redraw path.
    for(std::size_t step = 0U; step < 120U; ++step) {
        advance_simulator_live_data(100U);
    }

    std::size_t frame_index = 0U;
    auto write_phase = [&](Screen screen, std::size_t frame_count) noexcept {
        current_screen = screen;
        field_tab = screen == Screen::nodes ? FieldTab::Nodes : FieldTab::Radio;
        for(std::size_t frame = 0U; frame < frame_count; ++frame) {
            advance_simulator_live_data(250U);
            build_current_screen();
            lv_refr_now(display);
            if(!write_simulator_frame(directory, "live", frame_index)) return false;
            ++frame_index;
        }
        return true;
    };

    // These phases are diagnostic motion, not decorative animation. The deep
    // sweep freezes packet-derived views exactly as the single SX1262 does on
    // hardware, then capture resumes for the remaining views.
    protocols_selection = 1U;
    if(!write_phase(Screen::traffic, 8U) ||
       !write_phase(Screen::protocols, 8U) ||
       !write_phase(Screen::protocol_detail, 8U)) return false;

    spectrum_scan_mode = SpectrumScanMode::DeepBand;
    simulator_spectrum_scanning = true;
    simulator_spectrum_cancelled = false;
    simulator_spectrum_partial_points = 0U;
    simulator_spectrum_started_ms = simulator_live_telemetry.elapsedMilliseconds();
    simulator_live_telemetry.setCapturePaused(true);
    if(!write_phase(Screen::spectrum, 28U)) return false;

    // The recording now moves to receive-derived views. End the sweep and
    // resume the one simulated receiver before starting their field survey.
    simulator_spectrum_scanning = false;
    simulator_spectrum_partial_points = simulator_spectrum_total_points();
    simulator_live_telemetry.setCapturePaused(false);

    simulator_survey_running = true;
    (void)simulator_live_telemetry.setSurveyRunning(true);
    if(!write_phase(Screen::nodes, 8U) ||
       !write_phase(Screen::survey, 8U) ||
       !write_phase(Screen::utilization, 8U) ||
       !write_phase(Screen::timeline, 8U) ||
       !write_phase(Screen::events, 34U)) return false;

    // The website and iOS Deck tour also show a selected packet after live RX.
    // Keep it outside live-* so the README animation remains 118 frames long.
    focus_simulator_inspector_packet();
    if(!select_simulator_packet_for_detail()) return false;
    current_screen = Screen::packet_detail;
    packet_detail_tab = 0U;
    advance_simulator_live_data(250U);
    build_current_screen();
    lv_refr_now(display);
    if(!write_simulator_frame(directory, "packet-live", 0U)) return false;

    std::fprintf(stderr, "Lilyshark README live frames written: %zu\n", frame_index);
    return frame_index == 118U;
}

} // namespace

#endif // !LILYSHARK_DEVICE
