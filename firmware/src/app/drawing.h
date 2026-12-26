#pragma once

// The pieces every screen is built from: labels, chips, strips, the status bar,
// gauges and plots.

#include "chat/state.h"
#include "layout.h"
#include "state.h"

namespace {

static std::array<std::array<lv_point_precise_t, 160>, 16> trace_buffers;
size_t trace_buffer_index = 0;

void ascii_upper(char *output, std::size_t capacity, const char *input) noexcept
{
    if (output == nullptr || capacity == 0U) return;
    std::size_t n = 0;
    if (input != nullptr) {
        for (; input[n] != '\0' && n + 1U < capacity; ++n) {
            const char c = input[n];
            output[n] = (c >= 'a' && c <= 'z') ? static_cast<char>(c - ('a' - 'A')) : c;
        }
    }
    output[n] = '\0';
}

lv_obj_t * put_label(lv_obj_t * parent, const char * value, lv_coord_t x, lv_coord_t y,
                     lv_color_t color = theme::text(), const lv_font_t * font = &font_condensed_12)
{
    lv_obj_t * object = theme::label(parent, value, color, font);
    lv_obj_set_pos(object, x, y);
    return object;
}

lv_obj_t * put_clipped_label(lv_obj_t * parent, const char * value, lv_coord_t x,
                             lv_coord_t y, lv_coord_t width,
                             lv_color_t color = theme::text(),
                             const lv_font_t * font = &font_condensed_12)
{
    lv_obj_t * object = put_label(parent, value, x, y, color, font);
    lv_obj_set_width(object, width);
    lv_obj_set_height(object, font->line_height);
    lv_label_set_long_mode(object, LV_LABEL_LONG_CLIP);
    return object;
}

void draw_outline_rect(lv_obj_t *parent, lv_coord_t x, lv_coord_t y, lv_coord_t width,
                       lv_coord_t height, lv_color_t color) noexcept
{
    theme::rule_line(parent, x, y, width, 1, color);
    theme::rule_line(parent, x, y + height - 1, width, 1, color);
    theme::rule_line(parent, x, y, 1, height, color);
    theme::rule_line(parent, x + width - 1, y, 1, height, color);
}

void draw_mode_chip(lv_obj_t *parent, lv_coord_t x, lv_coord_t y, lv_coord_t width,
                    lv_coord_t height, const char *label, bool selected,
                    bool enabled) noexcept
{
    const lv_color_t ink = !enabled ? theme::text_muted() :
                           (selected ? theme::pink() : theme::text());
    theme::rect(parent, x, y, width, height,
                selected && enabled ? lv_color_hex(0x180810) : lv_color_hex(0x050808));
    draw_outline_rect(parent, x, y, width, height, ink);
    const lv_coord_t text_w = static_cast<lv_coord_t>(std::strlen(label) * 6);
    put_label(parent, label, x + (width - text_w) / 2, y + 5, ink, &font_pixel_6x8);
}

void draw_spectrum_mode_chips(lv_obj_t *parent, bool enabled) noexcept
{
    const bool fast = spectrum_scan_mode == SpectrumScanMode::FastNarrow;
    draw_mode_chip(parent, kSpecFastX, kToolStripY, kSpecModeW, kToolChipH, "FAST",
                   fast, enabled);
    draw_mode_chip(parent, kSpecDeepX, kToolStripY, kSpecModeW, kToolChipH, "DEEP",
                   !fast, enabled);
}

/// Which destination a tap on the finished-capture row means. Kept pure and
/// beside the drawing constants so the boxes and the hit targets cannot drift
/// apart the way the chat scroll buttons once did.
Screen survey_action_screen(std::uint16_t x) noexcept
{
    if (x < static_cast<std::uint16_t>(8 + kSurveyActW)) return Screen::messages;
    if (x < static_cast<std::uint16_t>(8 + 2 * (kSurveyActW + 3))) return Screen::traffic;
    return Screen::nodes;
}

/// The three places a finished capture leads. Drawn only once there is
/// something to look at.
void draw_survey_result_actions(lv_obj_t *parent, bool ready) noexcept
{
    const lv_color_t ink = ready ? theme::pink() : theme::text_muted();
    // Not "FRAMES": that word is already a statistic three rows above, and a
    // button wearing the same label as a number reads like it shows that number.
    const std::array<const char *, 3> labels = {{"MESSAGES", "PACKETS", "NODES"}};
    for (std::size_t index = 0; index < labels.size(); ++index) {
        const lv_coord_t x = 8 + static_cast<lv_coord_t>(index) * (kSurveyActW + 3);
        draw_outline_rect(parent, x, kSurveyActY, kSurveyActW, kSurveyActH, ink);
        const lv_coord_t text_w = static_cast<lv_coord_t>(std::strlen(labels[index]) * 6);
        put_label(parent, labels[index], x + (kSurveyActW - text_w) / 2, kSurveyActY + 7,
                  ink, &font_pixel_6x8);
    }
}

void draw_start_stop_strip(lv_obj_t *parent, const char *status, lv_color_t status_color,
                           const char *chip, bool enabled, bool armed = false,
                           lv_coord_t status_x = 8) noexcept
{
    theme::rect(parent, 0, kToolStripY, 320, 20, lv_color_hex(0x050808));
    if (status != nullptr && status[0] != '\0') {
        put_clipped_label(parent, status, status_x, kToolStripY + 6,
                          kToolChipX - status_x - 4, status_color, &font_pixel_6x8);
    }
    const lv_color_t ink = !enabled ? theme::text_muted() :
                           (armed ? theme::amber() : theme::pink());
    const char *label = chip;
    if (std::strcmp(chip, "START") == 0) label = "START";
    else if (std::strcmp(chip, "STOP") == 0) label = "STOP";
    draw_outline_rect(parent, kToolChipX, kToolStripY, kToolChipW, kToolChipH, ink);
    const lv_coord_t text_w = static_cast<lv_coord_t>(std::strlen(label) * 6);
    put_label(parent, label, kToolChipX + (kToolChipW - text_w) / 2, kToolStripY + 5,
              ink, &font_pixel_6x8);
}

void draw_spectrum_action_strip(lv_obj_t *parent, const char *status, lv_color_t status_color,
                                const char *chip, bool enabled, bool armed,
                                bool modes_enabled) noexcept
{
    draw_start_stop_strip(parent, status, status_color, chip, enabled, armed, 118);
    draw_spectrum_mode_chips(parent, modes_enabled);
}

void draw_back_strip(lv_obj_t *parent, const char *note = nullptr) noexcept
{
    theme::rect(parent, 0, kEventBackY, 320, 20, lv_color_hex(0x050808));
    draw_outline_rect(parent, kEventBackX, kEventBackY, kEventBackW, kEventBackH, theme::pink());
    put_label(parent, "BACK", kEventBackX + 4, kEventBackY + 5, theme::pink(),
              &font_pixel_6x8);
    if (note != nullptr && note[0] != '\0') {
        put_clipped_label(parent, note, 72, kEventBackY + 6, 240,
                          theme::text_muted(), &font_pixel_6x8);
    }
}

bool field_chrome_active() noexcept
{
    const ShellRoute route = app_shell.route();
    if (route == ShellRoute::Splash || isOnboardingRoute(route)) return false;
    if (route == ShellRoute::SpectrumConfirmation ||
        route == ShellRoute::ResetConfirmation) {
        return false;
    }
    return true;
}

void add_field_nav(lv_obj_t *parent, FieldTab active) noexcept
{
    theme::rect(parent, 0, theme::nav_top, theme::screen_width, theme::nav_height,
                lv_color_hex(0x050808));
    theme::rule_line(parent, 0, theme::nav_top, theme::screen_width, 1, theme::pink());
    const char *labels[] = {"HOME", "NODES", "MAP", "CHAT", "RADIO"};
    if (active == FieldTab::Radio && app_shell.route() == ShellRoute::Analyzer &&
        !chat_open) {
        if (current_screen == Screen::spectrum) labels[4] = "SPEC";
        else if (current_screen == Screen::survey) labels[4] = "SURV";
        else if (current_screen == Screen::utilization) labels[4] = "AIR";
        else if (current_screen == Screen::events) labels[4] = "EVNT";
        else if (current_screen == Screen::identity) labels[4] = "WATCH";
        else if (current_screen == Screen::protocols ||
                 current_screen == Screen::protocol_detail) {
            labels[4] = "PROTO";
        } else if (current_screen == Screen::timeline) labels[4] = "TIME";
        else if (current_screen == Screen::traffic_filter) labels[4] = "FILT";
    }
    const std::size_t active_index = static_cast<std::size_t>(active);
    for (std::size_t index = 0; index < 5U; ++index) {
        const lv_coord_t x = static_cast<lv_coord_t>(index) * theme::tab_width;
        const bool selected = index == active_index;
        if (selected) {
            draw_outline_rect(parent, x, theme::nav_top, theme::tab_width,
                              theme::nav_height, theme::pink());
        }
        const lv_coord_t text_w = static_cast<lv_coord_t>(std::strlen(labels[index]) * 6);
        const lv_coord_t text_x = x + (theme::tab_width - text_w) / 2;
        put_label(parent, labels[index], text_x, 229,
                  selected ? theme::pink() : theme::text_muted(),
                  &font_pixel_6x8);
        if (index == 3U && chat_unread > 0U) {
            const lv_coord_t badge_x = x + theme::tab_width - 14;
            theme::rect(parent, badge_x, 228, 12, 10, theme::pink());
            char badge[4]{};
            if (chat_unread < 10U) {
                std::snprintf(badge, sizeof(badge), "%u",
                              static_cast<unsigned>(chat_unread));
            } else {
                std::snprintf(badge, sizeof(badge), "+");
            }
            put_label(parent, badge, badge_x + 3, 229, theme::on_accent(),
                      &font_pixel_6x8);
        }
    }
}

void add_status_bar(lv_obj_t * parent, const char * title, const char * left_value = "BAT 100%",
                    const char * middle_value = "GPS LOCK", const char * right_value = "18 PKT/MIN")
{
    lv_color_t middle_color = theme::text();
    lv_color_t right_color = theme::text();
#if defined(LILYSHARK_DEVICE)
    left_value = live_battery_label;
    if(app_settings.simulate_mode) {
        middle_value = "SIM MODE";
        middle_color = theme::amber();
    } else {
        // The bar answers one question: do I have a position, yes or no.
        // "SEARCH" versus "FIX" versus "N/A" made the operator decode radio
        // states to find that out. Device Status still carries the detail.
        const GpsStatus &bar_gps = hardware_status.snapshot().gps;
        const bool located = bar_gps.state == GpsState::Fix && bar_gps.position_valid;
        middle_value = located ? "GPS ON" : "GPS OFF";
        middle_color = located ? theme::lime() : theme::fault();
    }
    // The web analyzer is attached to this device right now; say so where the
    // user is already looking, not only in the event log.
    if(analyzer_link_active) {
        right_value = "USB LINKED";
        right_color = theme::cyan();
    } else {
        right_value = live_radio_label;
    }
#endif
    lv_obj_t * bar = theme::rect(parent, 0, 0, theme::screen_width, theme::status_height, theme::surface());
    theme::rule_line(bar, 0, theme::status_height - 1, theme::screen_width);

#if defined(LILYSHARK_DEVICE)
    // An arrived message takes the whole bar until it expires or the operator
    // opens the conversation. Every screen draws this bar, so there is nowhere
    // to be standing where the alert does not reach.
    if(chat_notice_until_ms != 0U) {
        if(static_cast<std::int32_t>(millis() - chat_notice_until_ms) >= 0) {
            chat_notice_until_ms = 0;
            // One more redraw so the bar returns to battery/GPS/radio rather
            // than holding an expired alert until something else happens.
            live_data_dirty = true;
            if(std::strncmp(shell_notice, "NEW MESSAGE", 11) == 0) shell_notice[0] = '\0';
        } else if(std::strncmp(shell_notice, "NEW MESSAGE", 11) == 0) {
            theme::rect(bar, 0, 0, theme::screen_width, theme::status_height - 1,
                        theme::pink());
            put_clipped_label(bar, shell_notice, 6, 3, 236, theme::on_accent(),
                              &font_mono_semibold_12);
            put_label(bar, "CHAT", 266, 4, theme::on_accent(), &font_mono_semibold_12);
            return;
        }
    }
#endif

    put_clipped_label(bar, title, 4, 2, 86, theme::pink(), &font_condensed_bold_16);
    put_label(bar, left_value, 94, 4, theme::text(), &font_mono_semibold_12);
    theme::rule_line(bar, 160, 3, 1, 15, theme::rule());
    put_label(bar, middle_value, 170, 4, middle_color, &font_mono_semibold_12);
    theme::rule_line(bar, 236, 3, 1, 15, theme::rule());
    put_clipped_label(bar, right_value, 246, 4, 70, right_color, &font_mono_semibold_12);
}

#if !defined(LILYSHARK_DEVICE)
void add_simulator_live_status_bar(lv_obj_t *parent, const char *title,
                                   const char *middle = nullptr)
{
    char packet_rate[20]{};
    std::snprintf(packet_rate, sizeof(packet_rate), "%u PKT/MIN",
                  static_cast<unsigned>(simulator_live_telemetry.traffic().packets_per_minute));
    const char *gps = app_settings.gps_enabled ? "GPS ON" : "GPS OFF";
    add_status_bar(parent, title, "BAT 87%", middle == nullptr ? gps : middle, packet_rate);
}
#endif

void add_gear_status(lv_obj_t *parent, const char *title) noexcept
{
#if defined(LILYSHARK_DEVICE)
    add_status_bar(parent, title);
#else
    add_simulator_live_status_bar(parent, title);
#endif
}

lv_obj_t * put_centered_label(lv_obj_t * parent, const char * value, lv_coord_t y,
                              lv_color_t color = theme::text(),
                              const lv_font_t * font = &font_condensed_12)
{
    lv_obj_t * object = theme::label(parent, value, color, font);
    lv_obj_set_width(object, theme::screen_width);
    lv_obj_set_style_text_align(object, LV_TEXT_ALIGN_CENTER, 0);
    lv_obj_set_pos(object, 0, y);
    return object;
}

void add_setup_header(lv_obj_t *parent, const char *title, const char *step) noexcept
{
    theme::rect(parent, 0, 0, theme::screen_width, theme::status_height, theme::surface());
    theme::rule_line(parent, 0, theme::status_height - 1, theme::screen_width, 1, theme::pink());
    put_label(parent, title, 6, 6, theme::pink(), &font_pixel_6x8);
    if (step != nullptr && step[0] != '\0') {
        const lv_coord_t step_w = static_cast<lv_coord_t>(std::strlen(step) * 6);
        put_label(parent, step, theme::screen_width - 8 - step_w, 6, theme::pink(),
                  &font_pixel_6x8);
    }
}

void add_action_strip(lv_obj_t * parent, const char * left, const char * right,
                      lv_color_t right_color = theme::cyan())
{
    theme::rect(parent, 0, 204, theme::screen_width, 36, lv_color_hex(0x050808));
    theme::rule_line(parent, 0, 204, theme::screen_width, 1, theme::pink());
    put_label(parent, left, 8, 216, theme::text_muted(), &font_pixel_6x8);
    const lv_coord_t right_w = static_cast<lv_coord_t>(std::strlen(right) * 6);
    put_label(parent, right, theme::screen_width - 8 - right_w, 216, right_color,
              &font_pixel_6x8);
}

void add_pixel_list_row(lv_obj_t *parent, lv_coord_t y, lv_coord_t height,
                        const char *label, const char *value, bool selected,
                        lv_color_t value_color = theme::text_muted()) noexcept
{
    if (selected) {
        theme::rect(parent, 0, y, theme::screen_width, height, lv_color_hex(0x0C1A18));
        theme::rect(parent, 0, y, 3, height, theme::pink());
    }
    const lv_coord_t label_y = y + (height > 26 ? (height - 8) / 2 : 8);
    const lv_coord_t value_y = y + (height > 26 ? (height - 12) / 2 : 8);
    put_clipped_label(parent, label, 10, label_y, 168,
                      selected ? theme::pink() : theme::text(), &font_pixel_6x8);
    if (value != nullptr && value[0] != '\0') {
        lv_obj_t *value_label = theme::label(parent, value,
            selected ? theme::lime() : value_color, &font_mono_10);
        lv_obj_align_to(value_label, parent, LV_ALIGN_TOP_RIGHT, -8, value_y);
    }
    theme::rule_line(parent, 6, y + height - 1, 308, 1, theme::grid());
}

lv_obj_t * add_wordmark(lv_obj_t * parent, lv_coord_t x, lv_coord_t y,
                        std::uint32_t scale = LV_SCALE_NONE)
{
    lv_obj_t * logo = lv_image_create(parent);
    lv_image_set_src(logo, &lilyshark_wordmark_a8);
    lv_obj_set_style_image_recolor(logo, theme::pink(), 0);
    lv_obj_set_style_image_recolor_opa(logo, LV_OPA_COVER, 0);
    if(scale != LV_SCALE_NONE) lv_image_set_scale(logo, scale);
    lv_obj_set_pos(logo, x, y);
    return logo;
}

lv_obj_t * add_scaled_wordmark(lv_obj_t * parent, lv_coord_t left, lv_coord_t top,
                               lv_coord_t visual_width)
{
    const std::uint32_t scale = static_cast<std::uint32_t>(visual_width) * LV_SCALE_NONE /
                                LILYSHARK_WORDMARK_A8_WIDTH;
    const lv_coord_t visual_height = static_cast<lv_coord_t>(
        (LILYSHARK_WORDMARK_A8_HEIGHT * scale) / LV_SCALE_NONE);
    const lv_coord_t object_x = left -
        (static_cast<lv_coord_t>(LILYSHARK_WORDMARK_A8_WIDTH) - visual_width) / 2;
    const lv_coord_t object_y = top -
        (static_cast<lv_coord_t>(LILYSHARK_WORDMARK_A8_HEIGHT) - visual_height) / 2;
    return add_wordmark(parent, object_x, object_y, scale);
}

void add_grid(lv_obj_t * parent, lv_coord_t x, lv_coord_t y, lv_coord_t width, lv_coord_t height,
              lv_coord_t x_step, lv_coord_t y_step)
{
    for(lv_coord_t px = x; px <= x + width; px += x_step) theme::rule_line(parent, px, y, 1, height, theme::grid());
    for(lv_coord_t py = y; py <= y + height; py += y_step) theme::rule_line(parent, x, py, width, 1, theme::grid());
}

int plot_scale(int value, int low, int high, int height) noexcept
{
    if (high <= low || height <= 1) return 0;
    int bar = ((value - low) * (height - 1)) / (high - low);
    if (bar < 0) bar = 0;
    if (bar > height - 1) bar = height - 1;
    return bar;
}

int plot_sample_at(const int *values, std::size_t count, int column, int columns) noexcept
{
    if (values == nullptr || count == 0U || columns <= 0) return 0;
    if (count == 1U) return values[0];
    if (columns == 1) return values[count - 1U];
    const int span = static_cast<int>(count - 1U);
    const int num = column * span;
    const int den = columns - 1;
    const int i0 = num / den;
    const int i1 = i0 + 1 < static_cast<int>(count) ? i0 + 1 : i0;
    const int frac = num - i0 * den;
    return (values[i0] * (den - frac) + values[i1] * frac) / den;
}

void draw_plot_columns(lv_obj_t *parent, lv_coord_t x, lv_coord_t y, lv_coord_t width,
                       lv_coord_t height, const int *values, std::size_t count,
                       int low, int high, lv_color_t fill, lv_color_t tip) noexcept
{
    if (count == 0U || width < 2 || height < 4) return;
    int columns = width;
    int col_w = 1;
    if (columns > 96) {
        col_w = 2;
        columns = width / 2;
    }
    if (columns > 120) columns = 120;
    int prev_top = -1;
    for (int column = 0; column < columns; ++column) {
        const int value = plot_sample_at(values, count, column, columns);
        const int bar = plot_scale(value, low, high, height);
        const lv_coord_t px = x + static_cast<lv_coord_t>((column * width) / columns);
        const lv_coord_t top = y + height - static_cast<lv_coord_t>(bar);
        if (prev_top >= 0) {
            const lv_coord_t lo = prev_top < top ? prev_top : top;
            const lv_coord_t hi = prev_top > top ? prev_top : top;
            theme::rect(parent, px, lo, static_cast<lv_coord_t>(col_w),
                        hi - lo + 1, fill);
        }
        theme::rect(parent, px, top, static_cast<lv_coord_t>(col_w), 2, tip);
        prev_top = top;
    }
}

void draw_field_plot(lv_obj_t *parent, int slot, lv_coord_t x, lv_coord_t y,
                     lv_coord_t width, lv_coord_t height, const int *values,
                     std::size_t count, int low, int high, lv_color_t fill,
                     lv_color_t tip, bool mark_zero) noexcept
{
    if (width < 8 || height < 8 || width > kPlotMaxW || height > kPlotMaxH) return;
    std::uint16_t *pixels = plot_pixels(slot);
    if (pixels == nullptr) {
        theme::rect(parent, x, y, width, height, lv_color_hex(0x040C0B));
        for (lv_coord_t gy = y + 8; gy < y + height; gy += 8) {
            theme::rect(parent, x, gy, width, 1, lv_color_hex(0x142826));
        }
        draw_plot_columns(parent, x, y, width, height, values, count, low, high, fill, tip);
        return;
    }
    const std::uint16_t bg = lv_color_to_u16(lv_color_hex(0x040C0B));
    const std::uint16_t grid = lv_color_to_u16(lv_color_hex(0x142826));
    const std::uint16_t axis = lv_color_to_u16(lv_color_hex(0x2A4A46));
    const std::uint16_t body = lv_color_to_u16(fill);
    const std::uint16_t cap = lv_color_to_u16(tip);
    const std::uint16_t stem = lv_color_to_u16(lv_color_mix(fill, lv_color_hex(0x040C0B), 160));
    const int stride = width;
    for (int row = 0; row < height; ++row) {
        std::uint16_t *line = pixels + row * stride;
        const std::uint16_t row_color = (row % 8 == 0) ? grid : bg;
        for (int col = 0; col < width; ++col) line[col] = row_color;
    }
    if (mark_zero && low < 0 && high > 0) {
        const int zero_y = height - 1 - plot_scale(0, low, high, height);
        if (zero_y >= 0 && zero_y < height) {
            std::uint16_t *line = pixels + zero_y * stride;
            for (int col = 0; col < width; ++col) line[col] = axis;
        }
    }
    if (count > 0U) {
        int prev_y = -1;
        for (int col = 0; col < width; ++col) {
            const int value = plot_sample_at(values, count, col, width);
            const int bar = plot_scale(value, low, high, height);
            const int y0 = height - 1 - bar;
            if (prev_y >= 0) {
                const int lo = prev_y < y0 ? prev_y : y0;
                const int hi = prev_y > y0 ? prev_y : y0;
                for (int row = lo; row <= hi && row < height; ++row) {
                    pixels[row * stride + col] = body;
                }
            }
            for (int row = y0; row <= y0 + 3 && row < height; ++row) {
                pixels[row * stride + col] = stem;
            }
            if (y0 >= 0 && y0 < height) pixels[y0 * stride + col] = cap;
            if (y0 > 0) pixels[(y0 - 1) * stride + col] = cap;
            prev_y = y0;
        }
    }
    lv_obj_t *canvas = lv_canvas_create(parent);
    theme::reset(canvas);
    lv_canvas_set_buffer(canvas, pixels, width, height, LV_COLOR_FORMAT_RGB565);
    lv_obj_set_pos(canvas, x, y);
}

void draw_linear_gauge(lv_obj_t *parent, lv_coord_t x, lv_coord_t y, lv_coord_t width,
                       lv_coord_t height, int value, int low, int high,
                       lv_color_t fill) noexcept
{
    theme::rect(parent, x, y, width, height, lv_color_hex(0x040C0B));
    draw_outline_rect(parent, x, y, width, height, theme::grid());
    const int fill_w = plot_scale(value, low, high, width);
    if (fill_w > 1) {
        theme::rect(parent, x + 1, y + 2, static_cast<lv_coord_t>(fill_w - 1),
                    height - 4, fill);
        theme::rect(parent, x + static_cast<lv_coord_t>(fill_w) - 1, y + 1, 2,
                    height - 2, theme::text());
    }
    for (int tick = 1; tick < 10; ++tick) {
        const lv_coord_t tx = x + static_cast<lv_coord_t>((tick * (width - 1)) / 10);
        theme::rect(parent, tx, y + height - 4, 1, 3, theme::rule());
    }
}

void draw_up_down_chips(lv_obj_t *parent, lv_coord_t y, bool up, bool down) noexcept
{
    if (up) {
        draw_outline_rect(parent, 220, y, 26, 12, theme::pink());
        put_label(parent, "UP", 226, y + 2, theme::pink(), &font_pixel_6x8);
    }
    if (down) {
        draw_outline_rect(parent, 252, y, 36, 12, theme::pink());
        put_label(parent, "DOWN", 256, y + 2, theme::pink(), &font_pixel_6x8);
    }
}

} // namespace
