#pragma once

// The deck's own hardware: screen, backlight, trackball, keyboard, touch and the
// capture files on its card.

#if defined(LILYSHARK_DEVICE)

#include "../current_screen.h"
#include "../event_log.h"
#include "../input/keys.h"
#include "../input/touch.h"
#include "../layout.h"
#include "../map/geometry.h"
#include "../state.h"

namespace {

constexpr uint8_t keyboard_brightness_command = 0x01;
constexpr size_t spectrum_buffer_size = LV_CANVAS_BUF_SIZE(306, 145, 16, LV_DRAW_BUF_STRIDE_ALIGN);

TFT_eSPI device_display;
alignas(4) std::uint8_t device_draw_buffer[theme::screen_width * 20 * sizeof(std::uint16_t)];
TouchPoint touch_last_point{};
TouchPoint touch_start_point{};
TouchPoint touch_drag_point{};
bool touch_dragged = false;
bool touch_was_pressed = false;
uint32_t touch_started_ms = 0;

struct TrackballKey {
    uint8_t pin;
    uint32_t key;
    uint32_t pending_bit;
    uint32_t last_event_ms;
};

std::array<TrackballKey, 5> trackball_keys = {{{tdeck::trackball_up_pin, LV_KEY_UP, 1U << 0U, 0},
                                                {tdeck::trackball_down_pin, LV_KEY_DOWN, 1U << 1U, 0},
                                                {tdeck::trackball_left_pin, LV_KEY_LEFT, 1U << 2U, 0},
                                                {tdeck::trackball_right_pin, LV_KEY_RIGHT, 1U << 3U, 0},
                                                {tdeck::trackball_press_pin, LV_KEY_ENTER, 1U << 4U, 0}}};
portMUX_TYPE trackball_isr_mux = portMUX_INITIALIZER_UNLOCKED;
volatile uint32_t trackball_pending_mask = 0;

void IRAM_ATTR latch_trackball_edge(uint32_t bit)
{
    portENTER_CRITICAL_ISR(&trackball_isr_mux);
    trackball_pending_mask |= bit;
    portEXIT_CRITICAL_ISR(&trackball_isr_mux);
}

void IRAM_ATTR on_trackball_up() { latch_trackball_edge(1U << 0U); }
void IRAM_ATTR on_trackball_down() { latch_trackball_edge(1U << 1U); }
void IRAM_ATTR on_trackball_left() { latch_trackball_edge(1U << 2U); }
void IRAM_ATTR on_trackball_right() { latch_trackball_edge(1U << 3U); }
void IRAM_ATTR on_trackball_press() { latch_trackball_edge(1U << 4U); }

void set_backlight(uint8_t value)
{
    static uint8_t level = 0;
    constexpr uint8_t steps = 16;
    value = value > steps ? steps : value;
    if(value == 0) {
        digitalWrite(tdeck::backlight_pin, LOW);
        delay(3);
        level = 0;
        return;
    }
    if(level == 0) {
        digitalWrite(tdeck::backlight_pin, HIGH);
        level = steps;
        delayMicroseconds(30);
    }
    const int from = steps - level;
    const int to = steps - value;
    const int pulses = (steps + to - from) % steps;
    for(int index = 0; index < pulses; ++index) {
        digitalWrite(tdeck::backlight_pin, LOW);
        digitalWrite(tdeck::backlight_pin, HIGH);
    }
    level = value;
}

uint32_t device_tick_ms()
{
    return millis();
}

void device_flush(lv_display_t * display, const lv_area_t * area, uint8_t * pixels)
{
    const uint32_t width = static_cast<uint32_t>(area->x2 - area->x1 + 1);
    const uint32_t height = static_cast<uint32_t>(area->y2 - area->y1 + 1);
    device_display.startWrite();
    device_display.setAddrWindow(area->x1, area->y1, width, height);
    device_display.pushColors(reinterpret_cast<uint16_t *>(pixels), width * height, true);
    device_display.endWrite();
    lv_display_flush_ready(display);
}

void device_touch_read(lv_indev_t *, lv_indev_data_t *data)
{
    data->point.x = static_cast<lv_coord_t>(touch_last_point.x);
    data->point.y = static_cast<lv_coord_t>(touch_last_point.y);
    data->state = touch_was_pressed ? LV_INDEV_STATE_PRESSED : LV_INDEV_STATE_RELEASED;
}

void poll_touch()
{
    static uint32_t next_poll_ms = 0;
    if(!touch_service.present()) {
        touch_was_pressed = false;
        return;
    }

    const uint32_t now = millis();
    if(!monotonicDeadlineReached(now, next_poll_ms)) return;
    next_poll_ms = now + 16U;

    const bool was_pressed = touch_was_pressed;
    if(!touch_service.poll()) {
        touch_was_pressed = false;
        return;
    }
    const TouchPoint point = touch_service.point();
    touch_was_pressed = point.pressed;
    if(point.pressed) touch_last_point = point;

    if(!was_pressed && point.pressed) {
        touch_start_point = point;
        touch_started_ms = now;
        touch_drag_point = point;
        touch_dragged = false;
        return;
    }
    // Live drag on the map. Panning has to happen while the finger is down —
    // waiting for release and turning the gesture into a LEFT/RIGHT key, which
    // is what used to happen here, navigated away from the map instead of
    // moving it.
    if(was_pressed && point.pressed && current_screen == Screen::map &&
       app_shell.route() == ShellRoute::Analyzer) {
        const int dx = static_cast<int>(point.x) - static_cast<int>(touch_drag_point.x);
        const int dy = static_cast<int>(point.y) - static_cast<int>(touch_drag_point.y);
        if(dx != 0 || dy != 0) {
            const double mpp = map_meters_per_pixel(
                hardware_status.snapshot().gps.latitude_degrees);
            // Drag right moves the world right, so the view centre goes left.
            map_pan_east_m -= static_cast<double>(dx) * mpp;
            map_pan_north_m += static_cast<double>(dy) * mpp;
            map_panned = true;
            touch_drag_point = point;
            const int adx = dx < 0 ? -dx : dx;
            const int ady = dy < 0 ? -dy : dy;
            if(adx + ady >= 3) touch_dragged = true;
            map_popup.open = false;
            // Touch samples arrive every 16 ms and a rebuild is the whole
            // screen: every LVGL object torn down, the imagery cache missed
            // (its key moves with the pan), and the covering tile magnified
            // pixel by pixel. Sixty of those a second is more work than the
            // chip has, and the freeze the operator felt was the loop losing
            // that race. Ten a second pans smoothly and leaves the loop air;
            // release settles the final position exactly.
            const std::uint32_t drag_now = millis();
            if(static_cast<std::uint32_t>(drag_now - map_drag_build_ms) >= 100U) {
                map_drag_build_ms = drag_now;
                build_current_screen();
            }
        }
        return;
    }
    if(was_pressed && !point.pressed) {
        // The throttled drag above may be up to one interval behind the
        // finger; the release draws the view where the finger actually let go.
        if(touch_dragged && current_screen == Screen::map &&
           app_shell.route() == ShellRoute::Analyzer) {
            build_current_screen();
        }
        const int delta_x = static_cast<int>(touch_last_point.x) -
                            static_cast<int>(touch_start_point.x);
        const int delta_y = static_cast<int>(touch_last_point.y) -
                            static_cast<int>(touch_start_point.y);
        const int abs_x = delta_x < 0 ? -delta_x : delta_x;
        const int abs_y = delta_y < 0 ? -delta_y : delta_y;
        if(touch_dragged) {
            // The gesture was a pan; it has already been applied.
            touch_dragged = false;
        } else if(abs_x >= 40 && abs_x > abs_y && touch_start_point.x <= 24U && delta_x > 0) {
            handle_navigation_key(LV_KEY_ESC);
        } else if(abs_x >= 40 && abs_x > abs_y) {
            handle_navigation_key(delta_x < 0 ? LV_KEY_RIGHT : LV_KEY_LEFT);
        } else if(abs_y >= 36) {
            handle_navigation_key(delta_y < 0 ? LV_KEY_DOWN : LV_KEY_UP);
        } else if(now - touch_started_ms <= 800U) {
            handle_touch_tap(touch_last_point.x, touch_last_point.y);
        }
    }
}

void stop_capture_session() noexcept
{
    bool flushed = true;
    if(pcap_recording) flushed = pcap_sink.flush() && flushed;
    if(native_capture_recording) flushed = native_capture_sink.flush() && flushed;
    pcap_sink.close();
    native_capture_sink.close();
    pcap_writer.reset();
    native_capture_writer.reset();
    pcap_recording = false;
    native_capture_recording = false;
    last_pcap_result = PcapWriteResult::NotStarted;
    last_native_capture_result = LilysharkCaptureWriteResult::NotStarted;
    pcap_bandwidth_warning_recorded = false;
    pcap_synthetic_warning_recorded = false;
    // Read the reason before close(), which resets the sink for the next card.
    const lilyshark::CaptureStorageStatus flush_status = native_capture_sink.status();
    if(!flushed) {
        sd_io_error = true;
        capture_storage_status = flush_status;
        char message[kRuntimeEventMessageCapacity]{};
        std::snprintf(message, sizeof(message), "Capture stopped; final SD flush failed: %s",
                      lilyshark::captureStorageStatusSentence(flush_status));
        record_runtime_event(RuntimeEventSeverity::Error, RuntimeEventType::Storage, message);
    } else {
        capture_storage_status = app_settings.capture_enabled
            ? lilyshark::CaptureStorageStatus::NotOpen
            : lilyshark::CaptureStorageStatus::CaptureDisabled;
    }
}

bool start_capture_session() noexcept
{
    if(pcap_recording || native_capture_recording) return true;
    if(sd_io_error) {
        pcap_sink.close();
        native_capture_sink.close();
        SD.end();
        sd_mounted = false;
        sd_io_error = false;
    }
    if(!sd_mounted) {
        const lilyshark::CaptureStorageStatus mount_status = mountTDeckSdStatus(SPI);
        sd_mounted = mount_status == lilyshark::CaptureStorageStatus::Ok;
        if(!sd_mounted) capture_storage_status = mount_status;
    }
    if(!sd_mounted) {
        char message[kRuntimeEventMessageCapacity]{};
        std::snprintf(message, sizeof(message), "Capture requested, but %s",
                      lilyshark::captureStorageStatusSentence(capture_storage_status));
        record_runtime_event(RuntimeEventSeverity::Warning, RuntimeEventType::Storage, message);
        return false;
    }

    pcap_writer.reset();
    native_capture_writer.reset();
    pcap_bandwidth_warning_recorded = false;
    pcap_synthetic_warning_recorded = false;
    pcap_path[0] = '\0';
    native_capture_path[0] = '\0';
    if(pcap_sink.openNextCapture(pcap_path, sizeof(pcap_path))) {
        last_pcap_result = pcap_writer.begin();
        pcap_recording = last_pcap_result == PcapWriteResult::Ok;
        if(!pcap_recording) pcap_sink.close();
    }
    if(native_capture_sink.openNextCapture(native_capture_path, sizeof(native_capture_path),
                                           kLilysharkCaptureExtension)) {
        last_native_capture_result = native_capture_writer.begin();
        native_capture_recording =
            last_native_capture_result == LilysharkCaptureWriteResult::Ok;
        // The file header is the first thing the card is asked to hold, so a
        // card that is full or unwritable fails here. Take the reason before
        // close() clears it, or the screen is back to "unavailable".
        capture_storage_status = native_capture_recording
            ? lilyshark::CaptureStorageStatus::Ok
            : native_capture_sink.status();
        if(!native_capture_recording) native_capture_sink.close();
    } else {
        capture_storage_status = native_capture_sink.status();
    }

    if(app_settings.simulate_mode) {
        if(native_capture_recording) {
            sd_io_error = false;
            record_runtime_event(RuntimeEventSeverity::Success, RuntimeEventType::Capture,
                                 pcap_recording
                                     ? "Synthetic LSCAP started; PCAP will skip simulated frames"
                                     : "Synthetic LSCAP session started");
        } else {
            char message[kRuntimeEventMessageCapacity]{};
            std::snprintf(message, sizeof(message), "Synthetic LSCAP not opened: %s",
                          lilyshark::captureStorageStatusSentence(capture_storage_status));
            record_runtime_event(RuntimeEventSeverity::Error, RuntimeEventType::Capture,
                                 pcap_recording
                                     ? "PCAP cannot store simulation; native LSCAP unavailable"
                                     : message);
        }
        return native_capture_recording;
    }

    if(native_capture_recording && pcap_recording) {
        sd_io_error = false;
        record_runtime_event(RuntimeEventSeverity::Success, RuntimeEventType::Capture,
                             "New LSCAP and PCAP session started");
    } else if(native_capture_recording) {
        sd_io_error = false;
        record_runtime_event(RuntimeEventSeverity::Warning, RuntimeEventType::Capture,
                             "New LSCAP session started; PCAP unavailable");
    } else if(pcap_recording) {
        sd_io_error = false;
        record_runtime_event(RuntimeEventSeverity::Warning, RuntimeEventType::Capture,
                             "PCAP started; native LSCAP unavailable");
    } else {
        sd_io_error = true;
        // Four different card faults used to arrive here as one sentence, so
        // the event log said "could not be opened" whether the card was full,
        // write-protected, or gone. Name the one that happened.
        char message[kRuntimeEventMessageCapacity]{};
        std::snprintf(message, sizeof(message), "No capture file opened: %s",
                      lilyshark::captureStorageStatusSentence(capture_storage_status));
        record_runtime_event(RuntimeEventSeverity::Error, RuntimeEventType::Capture, message);
    }
    return native_capture_recording || pcap_recording;
}

void take_device_screenshot() noexcept
{
    const std::uint32_t started_ms = millis();
    screenshot_attempted = true;
    if(!sd_mounted) {
        screenshot_path[0] = '\0';
        last_screenshot_result = ScreenshotWriteResult::StorageError;
        Serial.println("Lilyshark screenshot: SD unavailable");
        record_runtime_event(RuntimeEventSeverity::Error, RuntimeEventType::Screenshot,
                             "Screenshot failed because no SD card is mounted");
        last_screenshot_gap_ms = millis() - started_ms;
        return;
    }

    // Flush pending LVGL invalidations before reading pixels back from ST7789.
    lv_refr_now(nullptr);
    last_screenshot_result = saveTDeckScreenshot(device_display, screenshot_path,
                                                  sizeof(screenshot_path));
    last_screenshot_gap_ms = millis() - started_ms;
    if(last_screenshot_result == ScreenshotWriteResult::Ok) {
        Serial.printf("Lilyshark screenshot: %s (%lu ms capture gap)\n", screenshot_path,
                      static_cast<unsigned long>(last_screenshot_gap_ms));
        char message[96]{};
        std::snprintf(message, sizeof(message), "%s saved; capture gap %lu ms", screenshot_path,
                      static_cast<unsigned long>(last_screenshot_gap_ms));
        record_runtime_event(RuntimeEventSeverity::Success, RuntimeEventType::Screenshot, message);
    } else {
        Serial.printf("Lilyshark screenshot failed: %u\n",
                      static_cast<unsigned>(last_screenshot_result));
        char message[72]{};
        std::snprintf(message, sizeof(message), "Screenshot failed with error %u",
                      static_cast<unsigned>(last_screenshot_result));
        record_runtime_event(RuntimeEventSeverity::Error, RuntimeEventType::Screenshot, message);
        if(last_screenshot_result == ScreenshotWriteResult::SinkError ||
           last_screenshot_result == ScreenshotWriteResult::StorageError) {
            sd_io_error = true;
        }
    }
    if(current_screen == Screen::events) build_current_screen();
}

void poll_trackball()
{
    const uint32_t now = millis();
    portENTER_CRITICAL(&trackball_isr_mux);
    const uint32_t pending = trackball_pending_mask;
    trackball_pending_mask = 0;
    portEXIT_CRITICAL(&trackball_isr_mux);

    for(TrackballKey & input : trackball_keys) {
        if((pending & input.pending_bit) != 0U && now - input.last_event_ms >= 60U) {
            input.last_event_ms = now;
            handle_navigation_key(input.key);
        }
    }
}

void poll_keyboard()
{
    static uint32_t next_read_ms = 0;
    static uint32_t next_probe_ms = 0;
    const uint32_t now = millis();
    if(!monotonicDeadlineReached(now, next_read_ms)) return;
    next_read_ms = now + 20;

    if(monotonicDeadlineReached(now, next_probe_ms)) {
        next_probe_ms = now + 2000U;
        const bool was_ready = keyboard_ready;
        keyboard_ready = set_keyboard_brightness(app_settings.keyboard_brightness);
        if(keyboard_ready != was_ready) {
            record_runtime_event(keyboard_ready ? RuntimeEventSeverity::Success
                                                : RuntimeEventSeverity::Warning,
                                 RuntimeEventType::Hardware,
                                 keyboard_ready ? "Keyboard reconnected and is ready"
                                                : "Keyboard stopped responding; trackball remains active");
            live_data_dirty = true;
        }
    }
    if(!keyboard_ready) return;

    const uint8_t received = Wire.requestFrom(tdeck::keyboard_address, static_cast<uint8_t>(1));
    if(received == 0) return;
    if(!Wire.available()) return;
    const uint8_t key = Wire.read();
    if(key != 0) handle_navigation_key(key);
}

bool set_keyboard_brightness(uint8_t value)
{
    Wire.beginTransmission(tdeck::keyboard_address);
    Wire.write(keyboard_brightness_command);
    Wire.write(value);
    return Wire.endTransmission() == 0U;
}

[[noreturn]] void halt_device_startup(const char *message)
{
    Serial.printf("Lilyshark fatal: %s\n", message);
    Serial.flush();
    while(true) {
        delay(1000);
    }
}

} // namespace

#endif // LILYSHARK_DEVICE
