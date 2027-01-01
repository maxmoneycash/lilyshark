#pragma once

// Power on.

#if defined(LILYSHARK_DEVICE)

#include "../current_screen.h"
#include "../event_log.h"
#include "../input/navigation.h"
#include "../shell/channel_keys.h"
#include "../state.h"
#include "ingest.h"
#include "link_output.h"
#include "peripherals.h"
#include "storage.h"

void setup()
{
    Serial.begin(115200);
    Serial.println("Lilyshark starting");
    setLocalMeshtasticNodeNum(deriveMeshtasticNodeNum(ESP.getEfuseMac()));
    runtime_event_history.clear();
    first_frame_event_recorded = false;
    record_runtime_event(RuntimeEventSeverity::Info, RuntimeEventType::System,
                         "Firmware boot started");

    pinMode(tdeck::power_enable_pin, OUTPUT);
    digitalWrite(tdeck::power_enable_pin, HIGH);
    pinMode(tdeck::sd_cs_pin, OUTPUT);
    pinMode(tdeck::radio_cs_pin, OUTPUT);
    pinMode(tdeck::display_cs_pin, OUTPUT);
    pinMode(tdeck::backlight_pin, OUTPUT);
    digitalWrite(tdeck::sd_cs_pin, HIGH);
    digitalWrite(tdeck::radio_cs_pin, HIGH);
    digitalWrite(tdeck::display_cs_pin, HIGH);
    digitalWrite(tdeck::backlight_pin, LOW);
    delay(500);

    pinMode(tdeck::spi_miso_pin, INPUT_PULLUP);
    SPI.begin(tdeck::spi_sck_pin, tdeck::spi_miso_pin, tdeck::spi_mosi_pin);
    device_display.begin();
    applyTDeckDisplayInit(device_display);
    device_display.setRotation(1);
    device_display.fillScreen(TFT_BLACK);

    const bool app_settings_loaded = load_app_settings();
    // Conversations survive a power cycle; losing them on every reboot made the
    // chat feel like a toy rather than a log of what was said in the field.
    (void)load_chat_log();
    // Channel keys the operator typed survive a power cycle too; a key that
    // had to be re-entered after every reboot would not be worth entering.
    (void)load_channel_keys();
    (void)load_identity_pins();
    // Minted once and kept: this key is how peers address us privately.
    Serial.printf("Lilyshark identity: %s\n",
                  load_or_create_pkc_identity() ? "public key ready" : "channel key only");
    // The MeshCore half of the same idea, and a separate key: on that network
    // the Ed25519 public key is the address, and its first byte is the path
    // hash every peer files us under.
    load_meshcore_advert_clock();
    if(meshcore_chat() != nullptr) {
        meshcore_chat()->configure(
            []() noexcept -> std::uint8_t {
#if defined(ESP_PLATFORM)
                return static_cast<std::uint8_t>(esp_random());
#else
                return 0U;
#endif
            },
            [](std::size_t length) noexcept -> std::uint32_t {
                return radio_service.airtimeUsFor(length) / 1000U + 1U;
            });
        (void)load_meshcore_contacts();
    }
    if(load_or_create_meshcore_identity()) {
        Serial.printf("Lilyshark MeshCore identity: %02x%02x%02x%02x\n",
                      meshcore_public_key[0], meshcore_public_key[1], meshcore_public_key[2],
                      meshcore_public_key[3]);
    } else {
        Serial.println("Lilyshark MeshCore identity: unavailable");
    }
    onboarding_complete = app_settings_loaded && app_settings.onboarding_complete;

    lv_init();
    lv_tick_set_cb(device_tick_ms);
    lv_display_t * display = lv_display_create(theme::screen_width, theme::screen_height);
    if(display == nullptr) halt_device_startup("LVGL display allocation failed");
    lv_display_set_color_format(display, LV_COLOR_FORMAT_RGB565);
    lv_display_set_buffers(display, device_draw_buffer, nullptr, sizeof(device_draw_buffer),
                           LV_DISPLAY_RENDER_MODE_PARTIAL);
    lv_display_set_flush_cb(display, device_flush);

    build_current_screen();
    lv_refr_now(display);
    const std::uint32_t splash_started_ms = millis();
    set_backlight(app_settings.display_brightness == 0U ? 1U : app_settings.display_brightness);
    Serial.println("Lilyshark display: ready");
    record_runtime_event(RuntimeEventSeverity::Success, RuntimeEventType::Hardware,
                         "Display initialized; pink boot mark shown");

    Wire.begin(tdeck::i2c_sda_pin, tdeck::i2c_scl_pin, tdeck::i2c_frequency_hz);
    keyboard_ready = set_keyboard_brightness(app_settings.keyboard_brightness);
    const bool touch_ready = touch_service.begin(Wire);
    Serial.printf("Lilyshark keyboard: %s\n", keyboard_ready ? "ready" : "not found");
    Serial.printf("Lilyshark touch: %s (0x%02X)\n", touch_ready ? "ready" : "not found",
                  touch_service.address());
    record_runtime_event(keyboard_ready && touch_ready
                             ? RuntimeEventSeverity::Success : RuntimeEventSeverity::Warning,
                         RuntimeEventType::Hardware,
                         keyboard_ready && touch_ready
                             ? "Keyboard, trackball, and touch initialized"
                             : (!keyboard_ready && !touch_ready
                                 ? "Keyboard and touch unavailable; trackball remains active"
                                 : (!keyboard_ready
                                     ? "Keyboard unavailable; trackball and touch remain active"
                                     : "Touch unavailable; keyboard and trackball remain active")));
    hardware_status.begin(app_settings.gps_enabled);
    update_live_hardware_labels();
    for(TrackballKey & input : trackball_keys) {
        pinMode(input.pin, INPUT_PULLUP);
    }
    attachInterrupt(tdeck::trackball_up_pin, on_trackball_up, FALLING);
    attachInterrupt(tdeck::trackball_down_pin, on_trackball_down, FALLING);
    attachInterrupt(tdeck::trackball_left_pin, on_trackball_left, FALLING);
    attachInterrupt(tdeck::trackball_right_pin, on_trackball_right, FALLING);
    attachInterrupt(tdeck::trackball_press_pin, on_trackball_press, FALLING);

    spectrum_buffer = static_cast<uint8_t *>(ps_malloc(spectrum_buffer_size));
    if(spectrum_buffer == nullptr) {
        Serial.println("Spectrum unavailable: PSRAM allocation failed");
        record_runtime_event(RuntimeEventSeverity::Warning, RuntimeEventType::Hardware,
                             "PSRAM unavailable; spectrum view disabled");
    }

    lv_indev_t *touch = lv_indev_create();
    if(touch == nullptr) halt_device_startup("LVGL touch input allocation failed");
    lv_indev_set_type(touch, LV_INDEV_TYPE_POINTER);
    lv_indev_set_read_cb(touch, device_touch_read);

    const lilyshark::CaptureStorageStatus boot_mount_status = mountTDeckSdStatus(SPI);
    sd_mounted = boot_mount_status == lilyshark::CaptureStorageStatus::Ok;
    capture_storage_status = sd_mounted
        ? (app_settings.capture_enabled ? lilyshark::CaptureStorageStatus::NotOpen
                                        : lilyshark::CaptureStorageStatus::CaptureDisabled)
        : boot_mount_status;
    load_chat_history_from_card();
    if(app_settings.capture_enabled) (void)start_capture_session();
    // Both boot lines used to end at "unavailable", which was the same word
    // for a card that was never inserted, a card that refused the file, and a
    // setting the operator had turned off. That is the line a person reads off
    // a serial monitor when the deck comes back from the field with an empty
    // card, so it now names which of those happened.
    if(pcap_recording) {
        Serial.printf("Lilyshark SD capture: recording %s\n", pcap_path);
    } else {
        Serial.printf("Lilyshark SD capture: unavailable (%s)\n",
                      lilyshark::captureStorageStatusSentence(capture_storage_status));
    }
    if(native_capture_recording) {
        Serial.printf("Lilyshark native capture: recording %s\n", native_capture_path);
    } else {
        Serial.printf("Lilyshark native capture: unavailable (%s)\n",
                      lilyshark::captureStorageStatusSentence(capture_storage_status));
    }
    if(!app_settings.capture_enabled) {
        record_runtime_event(RuntimeEventSeverity::Info, RuntimeEventType::Capture,
                             "Capture disabled in Settings; analysis remains in memory");
    }

    capture_runtime.addDecoder(meshtastic_decoder);
    capture_runtime.addDecoder(meshcore_decoder);
    capture_runtime.addDecoder(reticulum_decoder);
    // Registered last: it enriches recognized enclosing protocols with the
    // Shelby marker and claims standalone pointer frames itself.
    capture_runtime.addDecoder(shelby_pointer_decoder);
    RadioProfile initial_profile = builtinProfiles()[active_profile_index];
    bool restored_profile = load_saved_profile(initial_profile);
    bool fallback_profile_save_failed = false;
    bool radio_ready = radio_service.begin(initial_profile, on_radio_frame, nullptr);
    if(!radio_ready && restored_profile && !radio_service.status().initialized) {
        Serial.println("Lilyshark saved profile failed; retrying its built-in preset");
        restored_profile = false;
        initial_profile = builtinProfiles()[active_profile_index];
        radio_ready = radio_service.begin(initial_profile, on_radio_frame, nullptr);
        if(radio_ready && !save_active_profile()) {
            fallback_profile_save_failed = true;
            Serial.println("Lilyshark fallback profile settings were not saved");
        }
    }
    if(app_settings.simulate_mode) {
        radio_service.stop();
        radio_service.clearSpectrumResult();
        simulate_source.reset();
        reset_analysis_for_source_change();
    }
    update_live_radio_label();
    const char *radio_state = app_settings.simulate_mode ? "simulate mode / SX1262 paused" :
        (radio_ready ? "listening" :
         (radio_service.status().initialized ? "recovering" : "failed"));
    Serial.printf("Lilyshark radio: %s%s (%s, error %d)\n", initial_profile.name,
                  restored_profile ? " [saved settings]" : "",
                  radio_state, radio_service.status().last_error);
    observed_radio_initialized = radio_service.status().initialized;
    observed_radio_receiving = radio_service.status().receiving;
    char radio_event[88]{};
    if(app_settings.simulate_mode) {
        std::snprintf(radio_event, sizeof(radio_event),
                      "Simulate mode restored; SX1262 receive paused");
    } else if(fallback_profile_save_failed) {
        std::snprintf(radio_event, sizeof(radio_event), "%s: listening, fallback save failed",
                      initial_profile.name);
    } else {
        std::snprintf(radio_event, sizeof(radio_event), "%s: %s, error %d", initial_profile.name,
                      radio_state, radio_service.status().last_error);
    }
    record_runtime_event(app_settings.simulate_mode ? RuntimeEventSeverity::Warning :
                         (fallback_profile_save_failed ? RuntimeEventSeverity::Warning :
                         (radio_service.status().receiving ? RuntimeEventSeverity::Success
                                                           : RuntimeEventSeverity::Warning)),
                         RuntimeEventType::Radio, radio_event);

    startup_services_complete = true;
    build_current_screen();
    lv_refr_now(display);
    const std::uint32_t splash_elapsed_ms = millis() - splash_started_ms;
    if(splash_elapsed_ms < 650U) delay(650U - splash_elapsed_ms);
    app_shell.finishSplash(onboarding_complete);
    if(onboarding_complete && app_settings.resume_last_view) {
        const std::size_t index = app_settings.last_primary_diagnostic_index % primary_screens.size();
        current_screen = primary_screens[index];
        app_shell.closeToAnalyzer();
    }
    build_current_screen();
    lv_refr_now(display);
    {
        // A phone app finds the deck by the Meshtastic service UUID, so the
        // advertised name only has to be recognisable to a human.
        char ble_name[24]{};
        char ble_short[8]{};
        formatLocalMeshtasticShortName(ble_short, sizeof(ble_short));
        std::snprintf(ble_name, sizeof(ble_name), "Lilyshark %s", ble_short);
        Serial.printf("Lilyshark bluetooth: %s\n",
                      startTDeckBle(ble_name) ? "advertising" : "unavailable");
    }
    Serial.println("Lilyshark UI ready");
    Serial.printf(
        "LSK ID {\"app\":\"lilyshark\",\"fw\":\"%s\",\"board\":\"t-deck\",\"node\":\"!%08lx\"}\n",
        firmware_version, static_cast<unsigned long>(localMeshtasticNodeNum()));
    if (onboarding_complete) announce_local_mesh_identity();
    record_runtime_event(RuntimeEventSeverity::Success, RuntimeEventType::System,
                         !onboarding_complete ? "First-run setup ready" :
                         (app_settings.resume_last_view ? "Last live view ready" : "Home ready"));
}

#endif // LILYSHARK_DEVICE
