#pragma once

// The desktop simulator: its options, its window and its loop.

#if !defined(LILYSHARK_DEVICE)

#include "../chat/log.h"
#include "../chat/state.h"
#include "../chat/threads.h"
#include "../current_screen.h"
#include "../input/keys.h"
#include "../layout.h"
#include "../state.h"
#include "capture_test.h"
#include "demo.h"
#include "interaction_test.h"
#include "render_test.h"
#include "traffic.h"

int main(int argc, char ** argv)
{
    const bool soak_mode = argc > 1 && std::strcmp(argv[1], "--soak") == 0;
    const bool demo_mode = argc > 1 && std::strcmp(argv[1], "--demo") == 0;
    const bool interaction_test_mode =
        argc > 1 && std::strcmp(argv[1], "--interaction-test") == 0;
    const bool render_test_mode =
        argc > 1 && std::strcmp(argv[1], "--render-test") == 0;
    const bool animation_test_mode =
        argc > 1 && std::strcmp(argv[1], "--animation-test") == 0;
    const bool readme_frames_mode =
        argc > 1 && std::strcmp(argv[1], "--readme-frames") == 0;
    const bool capture_test_mode =
        argc > 1 && std::strcmp(argv[1], "--capture-test") == 0;
    const bool named_screen_mode =
        argc > 1 && std::strcmp(argv[1], "--screen") == 0;
    if(capture_test_mode && (argc != 3 || argv[2][0] == '\0')) {
        std::fprintf(stderr, "Usage: %s --capture-test OUTPUT_DIRECTORY\n", argv[0]);
        return EXIT_FAILURE;
    }
    // Before LVGL: writing a capture file needs no display, and the gate runs
    // this on machines with no window server at all.
    if(capture_test_mode) {
        return run_simulator_capture_test(argv[2]) ? EXIT_SUCCESS : EXIT_FAILURE;
    }
    const bool named_chat = named_screen_mode && argc == 3 &&
        std::strcmp(argv[2], "chat") == 0;
    const bool named_home = named_screen_mode && argc == 3 &&
        std::strcmp(argv[2], "home") == 0;
    if(readme_frames_mode && (argc != 3 || argv[2][0] == '\0')) {
        std::fprintf(stderr, "Usage: %s --readme-frames OUTPUT_DIRECTORY\n", argv[0]);
        return EXIT_FAILURE;
    }
    if(named_screen_mode) {
        if(!named_chat && !named_home &&
           (argc != 3 || !simulator_screen_from_name(argv[2], current_screen))) {
            std::fprintf(stderr,
                         "Usage: %s --screen home|chat|traffic|traffic-filter|protocols|protocol-detail|"
                         "spectrum|nodes|node-detail|packet-detail|map|survey|airtime|timeline|events|watch\n",
                         argv[0]);
            return EXIT_FAILURE;
        }
        simulator_live_telemetry.reset();
        if (named_home) {
            field_tab = FieldTab::Lily;
        } else if (named_chat) {
            field_tab = FieldTab::Chat;
        } else if (current_screen == Screen::map) {
            field_tab = FieldTab::Map;
        } else if (current_screen == Screen::nodes ||
                   current_screen == Screen::node_detail) {
            field_tab = FieldTab::Nodes;
        } else {
            field_tab = FieldTab::Radio;
        }
        if (!named_home && !named_chat) app_shell.closeToAnalyzer();
        if (current_screen == Screen::node_detail) {
            simulator_node_selection = 0U;
            const simulator::NodeSnapshot *node = simulator_established_node(0U);
            if (node != nullptr) {
                simulator_node_selected_id = node->id;
                simulator_node_selection_valid = true;
                simulator_node_detail_id = node->id;
                simulator_node_detail_selection_valid = true;
            }
        }
    } else if(argc > 1 && !soak_mode && !demo_mode && !interaction_test_mode &&
              !render_test_mode && !animation_test_mode && !readme_frames_mode) {
        const int requested = std::atoi(argv[1]);
        if(requested >= 1 && requested <= static_cast<int>(Screen::count)) {
            current_screen = static_cast<Screen>(requested - 1);
            app_shell.closeToAnalyzer();
        }
    }

    lv_init();
    startup_services_complete = true;

    if(render_test_mode) {
        return run_simulator_render_test() ? EXIT_SUCCESS : EXIT_FAILURE;
    }
    if(animation_test_mode) {
        return run_simulator_animation_test() ? EXIT_SUCCESS : EXIT_FAILURE;
    }
    if(readme_frames_mode) {
        return run_simulator_readme_frames(argv[2]) ? EXIT_SUCCESS : EXIT_FAILURE;
    }

    lv_display_t * display = lv_sdl_window_create(theme::screen_width, theme::screen_height);
    lv_sdl_window_set_title(display, "Lilyshark");
    lv_sdl_window_set_resizeable(display, false);
    constexpr int demo_window_zoom = 3;
    lv_sdl_window_set_zoom(display, demo_mode ? demo_window_zoom : 2);
    SDL_Window * simulator_window = nullptr;
    constexpr int demo_window_width = theme::screen_width * demo_window_zoom;
    constexpr int demo_window_height = theme::screen_height * demo_window_zoom;
    if(demo_mode) {
        auto *renderer = static_cast<SDL_Renderer *>(lv_sdl_window_get_renderer(display));
        simulator_window = renderer == nullptr ? nullptr : SDL_RenderGetWindow(renderer);
        if(simulator_window == nullptr) {
            const char *video_driver = SDL_GetCurrentVideoDriver();
            if(video_driver == nullptr || std::strcmp(video_driver, "dummy") != 0) {
                std::fprintf(stderr, "UI tour failed: SDL window is unavailable\n");
                return EXIT_FAILURE;
            }
        } else {
            SDL_SetWindowMinimumSize(simulator_window, demo_window_width, demo_window_height);
            SDL_SetWindowMaximumSize(simulator_window, demo_window_width, demo_window_height);
            SDL_SetWindowSize(simulator_window, demo_window_width, demo_window_height);
            SDL_SetWindowAlwaysOnTop(simulator_window, SDL_TRUE);
        }
        SDL_ShowCursor(SDL_DISABLE);
    }
    if(!demo_mode) {
        auto *renderer = static_cast<SDL_Renderer *>(lv_sdl_window_get_renderer(display));
        SDL_Window *window = renderer == nullptr ? nullptr : SDL_RenderGetWindow(renderer);
        if(window != nullptr) {
            SDL_SetWindowTitle(window, "Lilyshark");
            SDL_RaiseWindow(window);
        }
    }
    lv_sdl_mouse_create();

    lv_indev_t * keyboard = lv_sdl_keyboard_create();
    lv_group_t * group = lv_group_create();
    lv_indev_set_group(keyboard, group);

    lv_obj_t * screen = lv_screen_active();
    lv_obj_add_flag(screen, LV_OBJ_FLAG_CLICKABLE);
    lv_group_add_obj(group, screen);
    lv_group_focus_obj(screen);
    lv_obj_add_event_cb(screen, handle_key, LV_EVENT_KEY, nullptr);
    lv_obj_add_event_cb(screen, handle_pointer_click, LV_EVENT_CLICKED, nullptr);

    if(soak_mode) {
        app_shell.closeToAnalyzer();
        current_screen = Screen::traffic;
    }
    if(demo_mode) reset_simulator_demo();
    if(argc <= 1 || named_home || named_chat) {
        onboarding_complete = true;
        app_settings.onboarding_complete = true;
        app_settings.gps_enabled = true;
        app_shell.finishSplash(true);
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
        if (named_chat) {
            chat_open = true;
            field_tab = FieldTab::Chat;
        } else {
            field_tab = FieldTab::Lily;
        }
    }
    build_current_screen();
    if(interaction_test_mode) {
        return run_simulator_interaction_test() ? EXIT_SUCCESS : EXIT_FAILURE;
    }

    constexpr std::uint64_t soak_screen_interval_ms = 300;
    constexpr std::array<ShellRoute, 17> soak_shell_routes = {{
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
    constexpr std::size_t soak_view_count =
        static_cast<std::size_t>(Screen::count) + soak_shell_routes.size();
    std::uint64_t next_soak_screen_ms = SDL_GetTicks64() + soak_screen_interval_ms;
    std::uint64_t soak_transitions = 0;
    std::size_t soak_view_index = 0U;
    std::size_t demo_step_index = 0U;
    std::uint64_t demo_lead_ms = 5000U;
    std::uint64_t demo_step_override_ms = 0U;
    const char *demo_start_file = std::getenv("LILYSHARK_DEMO_START_FILE");
    const char *demo_done_file = std::getenv("LILYSHARK_DEMO_DONE_FILE");
    bool demo_started = demo_start_file == nullptr || demo_start_file[0] == '\0';
    bool demo_completed = false;
    const bool demo_once = []() noexcept {
        const char *value = std::getenv("LILYSHARK_DEMO_ONCE");
        return value != nullptr && std::strcmp(value, "1") == 0;
    }();
    if(const char *value = std::getenv("LILYSHARK_DEMO_LEAD_MS")) {
        const unsigned long requested = std::strtoul(value, nullptr, 10);
        if(requested <= 60000UL) demo_lead_ms = requested;
    }
    if(const char *value = std::getenv("LILYSHARK_DEMO_STEP_MS")) {
        const unsigned long requested = std::strtoul(value, nullptr, 10);
        if(requested >= 1UL && requested <= 60000UL) demo_step_override_ms = requested;
    }
    std::uint64_t next_demo_step_ms = SDL_GetTicks64() + demo_lead_ms;
    if(demo_mode) {
        char title[112]{};
        if(demo_started) {
            std::snprintf(title, sizeof(title),
                          "Lilyshark UI Tour  -  starts in %.1f seconds",
                          static_cast<double>(demo_lead_ms) / 1000.0);
        } else {
            std::snprintf(title, sizeof(title),
                          "Lilyshark UI Tour  -  waiting for screen recording");
        }
        lv_sdl_window_set_title(display, title);
        if(demo_started) {
            std::fprintf(stderr, "UI tour ready: starts in %.1f seconds\n",
                         static_cast<double>(demo_lead_ms) / 1000.0);
        } else {
            std::fprintf(stderr, "UI tour ready: waiting for recording signal\n");
        }
    }
    std::uint64_t last_live_tick_ms = SDL_GetTicks64();
    while(true) {
        lv_timer_handler();
        if(simulator_window != nullptr) {
            int window_width = 0;
            int window_height = 0;
            SDL_GetWindowSize(simulator_window, &window_width, &window_height);
            if(window_width != demo_window_width || window_height != demo_window_height) {
                std::fprintf(stderr,
                             "UI tour failed: simulator window changed to %dx%d; expected %dx%d\n",
                             window_width, window_height, demo_window_width, demo_window_height);
                return EXIT_FAILURE;
            }
        }
        const std::uint64_t live_now_ms = SDL_GetTicks64();
        const std::uint64_t live_elapsed_ms = live_now_ms - last_live_tick_ms;
        if(live_elapsed_ms > 0U) {
            advance_simulator_live_data(static_cast<std::uint32_t>(
                live_elapsed_ms > UINT32_MAX ? UINT32_MAX : live_elapsed_ms));
            last_live_tick_ms = live_now_ms;
        }
        if(demo_mode && !demo_completed) {
            const std::uint64_t now_ms = SDL_GetTicks64();
            if(!demo_started && simulator_signal_exists(demo_start_file)) {
                demo_started = true;
                next_demo_step_ms = now_ms + demo_lead_ms;
                char title[112]{};
                std::snprintf(title, sizeof(title),
                              "Lilyshark UI Tour  -  starts in %.1f seconds",
                              static_cast<double>(demo_lead_ms) / 1000.0);
                lv_sdl_window_set_title(display, title);
                std::fprintf(stderr, "UI tour recording synchronized; starts in %.1f seconds\n",
                             static_cast<double>(demo_lead_ms) / 1000.0);
            } else if(demo_started && now_ms >= next_demo_step_ms) {
                if(demo_step_index > 0U) {
                    const SimulatorDemoStep &previous =
                        simulator_demo_steps[demo_step_index - 1U];
                    if(demo_step_override_ms != 0U) {
                        // A fast preflight shortens wall-clock holds only. Advance
                        // deterministic telemetry by the scripted hold so scan,
                        // survey, and live-data state remain identical to the
                        // recording-speed tour.
                        advance_simulator_live_data(previous.hold_ms);
                    }
                    if(!validate_simulator_demo_step(demo_step_index - 1U, true)) {
                        return EXIT_FAILURE;
                    }
                }
                if(demo_step_index == simulator_demo_step_count) {
                    const bool signalled = demo_done_file == nullptr || demo_done_file[0] == '\0' ||
                                           write_simulator_signal(demo_done_file);
                    if(!signalled) {
                        std::fprintf(stderr, "UI tour failed: could not write completion signal\n");
                        return EXIT_FAILURE;
                    }
                    if(demo_once && (demo_done_file == nullptr || demo_done_file[0] == '\0')) {
                        std::fprintf(stderr, "Lilyshark UI tour test passed\n");
                        return EXIT_SUCCESS;
                    }
                    if(demo_once) {
                        demo_completed = true;
                        lv_sdl_window_set_title(display, "Lilyshark UI Tour  -  complete");
                        std::fprintf(stderr, "Lilyshark UI tour complete; holding final frame\n");
                    } else {
                        reset_simulator_demo();
                        demo_step_index = 0U;
                        next_demo_step_ms = now_ms + demo_lead_ms;
                        lv_sdl_window_set_title(
                            display, "Lilyshark UI Tour  -  complete; replaying shortly");
                        std::fprintf(stderr, "UI tour complete; replaying shortly\n");
                    }
                } else {
                    const SimulatorDemoStep &step = simulator_demo_steps[demo_step_index];
                    handle_navigation_key(step.key);
                    if(!validate_simulator_demo_step(demo_step_index, false)) {
                        return EXIT_FAILURE;
                    }
                    set_simulator_demo_title(display, step.label, demo_step_index + 1U);
                    next_demo_step_ms = now_ms +
                        (demo_step_override_ms == 0U ? step.hold_ms : demo_step_override_ms);
                    ++demo_step_index;
                }
            }
        }
        if(soak_mode) {
            const std::uint64_t now_ms = SDL_GetTicks64();
            if(now_ms >= next_soak_screen_ms) {
                soak_view_index = (soak_view_index + 1U) % soak_view_count;
                if(soak_view_index < static_cast<std::size_t>(Screen::count)) {
                    app_shell.closeToAnalyzer();
                    current_screen = static_cast<Screen>(soak_view_index);
                } else {
                    (void)app_shell.replace(
                        soak_shell_routes[soak_view_index - static_cast<std::size_t>(Screen::count)]);
                }
                build_current_screen();
                ++soak_transitions;
                next_soak_screen_ms = now_ms + soak_screen_interval_ms;
                if(soak_view_index == 0U) {
                    if(lv_mem_test() != LV_RESULT_OK) {
                        std::fprintf(stderr, "fatal error: LVGL heap integrity check failed\n");
                        return EXIT_FAILURE;
                    }
                    lv_mem_monitor_t memory{};
                    lv_mem_monitor(&memory);
                    std::fprintf(stderr,
                                 "Lilyshark soak cycle %llu passed: used=%u%% frag=%u%% free=%zu max=%zu\n",
                                 static_cast<unsigned long long>(soak_transitions /
                                                                  static_cast<std::uint64_t>(soak_view_count)),
                                 static_cast<unsigned>(memory.used_pct),
                                 static_cast<unsigned>(memory.frag_pct), memory.free_size,
                                 memory.max_used);
                }
            }
        }
        SDL_Delay(5);
    }
}

#endif // !LILYSHARK_DEVICE
