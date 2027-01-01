#pragma once

// The main loop.

#if defined(LILYSHARK_DEVICE)

#include "../chat/state.h"
#include "../current_screen.h"
#include "../event_log.h"
#include "../state.h"
#include "ble_api.h"
#include "ingest.h"
#include "link_commands.h"
#include "link_output.h"
#include "mesh_transmit.h"
#include "peripherals.h"
#include "storage.h"

void loop()
{
    poll_trackball();
    poll_keyboard();
    poll_touch();
    hardware_status.poll();
    if(!app_settings.simulate_mode) radio_service.poll();

    // Web-analyzer link: consume newline-delimited commands from USB CDC.
    while(Serial.available() > 0) {
        const char received = static_cast<char>(Serial.read());
        if(received == '\n' || received == '\r') {
            if(!analyzer_link_line_discarding && analyzer_link_line_length > 0U) {
                analyzer_link_line[analyzer_link_line_length] = '\0';
                handle_analyzer_link_command(analyzer_link_line, false);
            }
            analyzer_link_line_length = 0;
            analyzer_link_line_discarding = false;
        } else if(analyzer_link_line_discarding) {
            continue;
        } else if(analyzer_link_line_length + 1U < sizeof(analyzer_link_line)) {
            analyzer_link_line[analyzer_link_line_length++] = received;
        } else {
            analyzer_link_line_length = 0;
            analyzer_link_line_discarding = true;
        }
    }

#if defined(ESP_PLATFORM)
    service_ble_api();
#endif

    if(chat_log_dirty && static_cast<std::int32_t>(millis() - chat_log_save_due_ms) >= 0) {
        (void)write_chat_log();
        chat_log_dirty = false;
    }

    const uint32_t now = millis();
    service_identity_pins(now);
    service_meshcore(now);
    service_meshcore_contacts(now);
    service_chat_history(now);
    bool redraw = false;

    // Beacon on the mesh, not on the cable. This used to be gated on
    // analyzer_link_active, so a device with no laptop attached never
    // announced its position — which is exactly the field case, and it meant
    // two T-Decks could never place each other on a map. The radio is the
    // product; USB is an accessory.
    //
    // Not before first-run setup is finished, either. Until the operator has
    // chosen a network the deck has no business announcing itself on
    // whatever profile it happened to boot with; setup() and
    // finish_first_run() already waited for this, and the loop did not.
    if(!app_settings.simulate_mode && radio_service.status().initialized &&
       onboarding_complete) {
        const RadioProfile &beacon_profile = radio_service.activeProfile();
        // Beacon in the language of the band you are tuned to. Meshtastic
        // NodeInfo on MeshCore's channel is noise nobody can read, and the
        // deck now has something better to say there.
        if(beacon_profile.protocol_hint == ProtocolId::Meshtastic) {
            // Only with SHARE POSITION on, which it is not by default, and
            // only a plausible fix at stock's public-channel precision. The
            // first one goes out as soon as there is one -- a peer should see
            // you arrive -- and then hourly while the cell changes, six-hourly
            // while it does not. The attempt is paced whether or not the
            // radio took it, so a failing radio is not retried every loop.
            const ::lilyshark::SharedPosition shared = current_shared_position(now);
            if(::lilyshark::positionBeaconDue(position_beacon, shared, now)) {
                ::lilyshark::notePositionBeaconSent(position_beacon, shared, now);
                (void)transmit_meshtastic(MeshtasticPort::Position, nullptr);
            }
            if(mesh_beacon_last_nodeinfo_ms == 0U ||
               static_cast<std::uint32_t>(now - mesh_beacon_last_nodeinfo_ms) >=
                   kNodeInfoBeaconMs) {
                (void)send_nodeinfo_beacon(now);
            }
        } else if(beacon_profile.protocol_hint == ProtocolId::MeshCore &&
                  meshcore_identity_ready) {
            // Arriving on a MeshCore profile advertises at once — a node
            // walking into range should appear while someone is still looking
            // at the screen — and after that only every kMeshCoreAdvertMs.
            // Leaving the profile clears the marker, so coming back is an
            // arrival again.
            // Arriving on a MeshCore profile used to advertise immediately,
            // unconditionally. That let the profile picker become a transmit
            // button: flipping between two MeshCore profiles put an advert on
            // the air per press, with no floor at all. The spacing is not a
            // performance tuning knob -- it is this deck's share of a channel
            // everyone else is also trying to use -- so it now holds whatever
            // the operator does with the picker. A first advert still goes out
            // at once, because nothing has been spent yet.
            const bool arrived = meshcore_advert_profile_id != beacon_profile.id;
            const bool never_advertised = meshcore_last_advert_ms == 0U;
            if(never_advertised ||
               static_cast<std::uint32_t>(now - meshcore_last_advert_ms) >=
                   kMeshCoreAdvertMs) {
                (void)arrived;
                // The attempt is paced whether or not it succeeded: a deck
                // that cannot advertise must not spend the loop retrying, and
                // the reason is already on the event log.
                meshcore_advert_profile_id = beacon_profile.id;
                meshcore_last_advert_ms = now == 0U ? 1U : now;
                const char *failure = transmit_meshcore_advert(MeshCoreAdvertReach::ZeroHop);
                if(failure != nullptr) {
                    char message[80]{};
                    std::snprintf(message, sizeof(message), "MeshCore advert not sent: %s",
                                  failure);
                    record_runtime_event(RuntimeEventSeverity::Warning, RuntimeEventType::Radio,
                                         message);
                }
            }
        }
        if(beacon_profile.protocol_hint != ProtocolId::MeshCore) meshcore_advert_profile_id = 0U;
    }

    if(analyzer_link_active &&
       static_cast<std::uint32_t>(now - analyzer_link_last_telemetry_ms) >= 2000U) {
        analyzer_link_last_telemetry_ms = now;
        const HardwareStatusSnapshot &hardware = hardware_status.snapshot();
        const FrameRecord *newest = capture_runtime.frames().newest();
        const RadioProfile &link_profile = radio_service.activeProfile();
        // Signal numbers share the newest frame's presence and direction. A
        // transmitted or relayed frame may carry zero-filled storage without
        // any receive measurement; zero remains valid when its bit is present.
        const auto latest_fields = static_cast<unsigned long>(
            newest != nullptr ? newest->raw.rf.present_fields : 0U);
        const auto latest_direction = static_cast<unsigned>(
            newest != nullptr ? newest->raw.rf.direction : FrameDirection::Unknown);
        if(hardware.gps.state == GpsState::Fix && hardware.gps.position_valid) {
            emit_lsk_printf(
                "LSK T {\"bat\":\"%s\",\"gps\":\"%s\",\"profile\":\"%s\",\"frames\":%lu,"
                "\"rssi_x10\":%d,\"snr_x10\":%d,\"latest_pf\":%lu,\"latest_dir\":%u,"
                "\"sim\":%s,\"lat\":%.6f,\"lon\":%.6f,"
                "\"mv\":%lu,\"pct\":%u,\"sat\":%u,\"freq_hz\":%lu,\"sf\":%u,\"bw_hz\":%lu,"
                "\"rx\":%lu,\"crc\":%lu,\"drop_crc\":%lu,\"drop_bad\":%lu,"
                "\"drop_nosrc\":%lu,\"drop_sd\":%lu,\"sd\":\"%s\"}\n",
                hardware.battery_label, hardware.gps_label, link_profile.name,
                static_cast<unsigned long>(newest != nullptr ? newest->sequence : 0U),
                newest != nullptr ? static_cast<int>(newest->raw.rf.rssi_dbm_x10) : 0,
                newest != nullptr ? static_cast<int>(newest->raw.rf.snr_db_x10) : 0,
                latest_fields, latest_direction,
                app_settings.simulate_mode ? "true" : "false",
                hardware.gps.latitude_degrees, hardware.gps.longitude_degrees,
                static_cast<unsigned long>(hardware.battery.voltage_millivolts),
                static_cast<unsigned>(hardware.battery.approximate_percent),
                static_cast<unsigned>(hardware.gps.satellites),
                static_cast<unsigned long>(link_profile.center_frequency_hz),
                static_cast<unsigned>(link_profile.spreading_factor),
                static_cast<unsigned long>(link_profile.bandwidth_hz),
                static_cast<unsigned long>(radio_service.status().received_frames),
                static_cast<unsigned long>(radio_service.status().crc_errors),
                static_cast<unsigned long>(heard_but_unreported.crc_failed),
                static_cast<unsigned long>(heard_but_unreported.malformed),
                static_cast<unsigned long>(heard_but_unreported.no_source),
                static_cast<unsigned long>(capture_unwritten.total()),
                lilyshark::captureStorageStatusLabel(capture_storage_status));
        } else {
            emit_lsk_printf(
                "LSK T {\"bat\":\"%s\",\"gps\":\"%s\",\"profile\":\"%s\",\"frames\":%lu,"
                "\"rssi_x10\":%d,\"snr_x10\":%d,\"latest_pf\":%lu,\"latest_dir\":%u,\"sim\":%s,"
                "\"mv\":%lu,\"pct\":%u,\"sat\":%u,\"freq_hz\":%lu,\"sf\":%u,\"bw_hz\":%lu,"
                "\"rx\":%lu,\"crc\":%lu,\"drop_crc\":%lu,\"drop_bad\":%lu,"
                "\"drop_nosrc\":%lu,\"drop_sd\":%lu,\"sd\":\"%s\"}\n",
                hardware.battery_label, hardware.gps_label, link_profile.name,
                static_cast<unsigned long>(newest != nullptr ? newest->sequence : 0U),
                newest != nullptr ? static_cast<int>(newest->raw.rf.rssi_dbm_x10) : 0,
                newest != nullptr ? static_cast<int>(newest->raw.rf.snr_db_x10) : 0,
                latest_fields, latest_direction,
                app_settings.simulate_mode ? "true" : "false",
                static_cast<unsigned long>(hardware.battery.voltage_millivolts),
                static_cast<unsigned>(hardware.battery.approximate_percent),
                static_cast<unsigned>(hardware.gps.satellites),
                static_cast<unsigned long>(link_profile.center_frequency_hz),
                static_cast<unsigned>(link_profile.spreading_factor),
                static_cast<unsigned long>(link_profile.bandwidth_hz),
                static_cast<unsigned long>(radio_service.status().received_frames),
                static_cast<unsigned long>(radio_service.status().crc_errors),
                static_cast<unsigned long>(heard_but_unreported.crc_failed),
                static_cast<unsigned long>(heard_but_unreported.malformed),
                static_cast<unsigned long>(heard_but_unreported.no_source),
                static_cast<unsigned long>(capture_unwritten.total()),
                lilyshark::captureStorageStatusLabel(capture_storage_status));
        }
    }
    // Synthetic traffic exercises the real decoder, analyzer and native
    // capture path. The live radio is stopped, and PCAP explicitly excludes
    // synthetic frames because LoRaTap v0 has no provenance field.
    if(app_settings.simulate_mode && simulate_source.due(now)) {
        const RadioProfile &profile = radio_service.activeProfile();
        const RawFrame frame = simulate_source.next(now,
                                                    profile.center_frequency_hz,
                                                    profile.bandwidth_hz,
                                                    profile.spreading_factor,
                                                    profile.coding_rate_denominator,
                                                    profile.id,
                                                    profile.protocol_hint);
        ingest_analyzer_frame(frame, profile, true);
        redraw = true;
    }

    const RadioStatus &radio_status = radio_service.status();
    if(radio_status.initialized != observed_radio_initialized ||
       radio_status.receiving != observed_radio_receiving) {
        char message[80]{};
        const char *state = radio_status.receiving ? "listening" :
                            (radio_status.initialized ? "recovering" : "offline");
        std::snprintf(message, sizeof(message), "SX1262 %s; error %d", state,
                      radio_status.last_error);
        record_runtime_event(radio_status.receiving ? RuntimeEventSeverity::Success
                                                    : RuntimeEventSeverity::Warning,
                             RuntimeEventType::Radio, message);
        observed_radio_initialized = radio_status.initialized;
        observed_radio_receiving = radio_status.receiving;
    }
    const SpectrumSweepStatus &spectrum_status = radio_service.spectrumStatus();
    if(spectrum_status.state != observed_spectrum_state ||
       spectrum_status.points_completed != observed_spectrum_points) {
        if(spectrum_status.state != observed_spectrum_state) {
            char message[88]{};
            if(spectrum_status.state == SpectrumSweepState::Complete) {
                std::snprintf(message, sizeof(message), "Scan complete with %u frequency points",
                              spectrum_status.points_completed);
                record_runtime_event(RuntimeEventSeverity::Success, RuntimeEventType::Spectrum,
                                     message);
                emit_analyzer_sweep_result();
            } else if(spectrum_status.state == SpectrumSweepState::Failed) {
                std::snprintf(message, sizeof(message), "Scan failed: cause %u, radio %d, restore %d",
                              static_cast<unsigned>(spectrum_status.failure),
                              spectrum_status.radio_error, spectrum_status.restore_error);
                record_runtime_event(RuntimeEventSeverity::Error, RuntimeEventType::Spectrum,
                                     message);
            } else if(spectrum_status.state == SpectrumSweepState::Cancelled) {
                std::snprintf(message, sizeof(message), "Scan cancelled after %u frequency points",
                              spectrum_status.points_completed);
                record_runtime_event(RuntimeEventSeverity::Warning, RuntimeEventType::Spectrum,
                                     message);
            }
        }
        observed_spectrum_state = spectrum_status.state;
        observed_spectrum_points = spectrum_status.points_completed;
        if(current_screen == Screen::spectrum) redraw = true;
    }
    if(survey_running) {
        const std::uint32_t since_last_accounting = now - survey_last_accounted_ms;
        survey_last_accounted_ms = now;
        // Count only time in which the receiver is genuinely listening. Radio
        // recovery and spectrum standby must not make a 60-second survey claim
        // observation time that never occurred.
        if((app_settings.simulate_mode || radio_status.receiving) &&
           !spectrum_status.active()) {
            const std::uint32_t remaining = 60000U - survey_elapsed_ms;
            survey_elapsed_ms += since_last_accounting < remaining
                ? since_last_accounting : remaining;
        }
        if(survey_elapsed_ms >= 60000U) {
            survey_running = false;
            survey_has_result = true;
            char message[88]{};
            const SurveySnapshot survey = survey_accumulator.snapshot();
            std::snprintf(message, sizeof(message), "Survey complete: %llu frames, %lu sources",
                          static_cast<unsigned long long>(survey.total_frames),
                          static_cast<unsigned long>(survey.unique_sources));
            record_runtime_event(RuntimeEventSeverity::Success, RuntimeEventType::Survey, message);
            redraw = true;
        }
    }
    if(now - last_hardware_ui_refresh_ms >= 1000U) {
        last_hardware_ui_refresh_ms = now;
        (void)rolling_diagnostics.advanceTo(now);
        const bool hardware_labels_changed = update_live_hardware_labels();
        const bool radio_label_changed = update_live_radio_label();
        redraw = hardware_labels_changed || radio_label_changed || redraw;
    }
    if(now - last_capture_flush_ms >= 5000U) {
        last_capture_flush_ms = now;
        if(pcap_recording && !pcap_sink.flush()) {
            pcap_recording = false;
            sd_io_error = true;
            last_pcap_result = PcapWriteResult::SinkError;
            pcap_sink.close();
            record_runtime_event(RuntimeEventSeverity::Error, RuntimeEventType::Storage,
                                 "PCAP flush failed; recording stopped");
            live_data_dirty = true;
        }
        if(native_capture_recording && !native_capture_sink.flush()) {
            native_capture_recording = false;
            sd_io_error = true;
            last_native_capture_result = LilysharkCaptureWriteResult::SinkError;
            capture_storage_status = native_capture_sink.status();
            native_capture_sink.close();
            // Bytes this sink accepted never reached the card, so the file on
            // it is short by an unknown amount. Say which fault, and leave the
            // count to the frames that arrive after this: inventing a number
            // for the bytes already lost would be worse than naming the cause.
            char message[kRuntimeEventMessageCapacity]{};
            std::snprintf(message, sizeof(message), "LSCAP flush failed: %s",
                          lilyshark::captureStorageStatusSentence(capture_storage_status));
            record_runtime_event(RuntimeEventSeverity::Error, RuntimeEventType::Storage, message);
            live_data_dirty = true;
        }
    }
    if(live_data_dirty && now - last_ui_refresh_ms >= 250U) {
        live_data_dirty = false;
        last_ui_refresh_ms = now;
        if(current_screen != Screen::map) {
            redraw = true;
        }
    }
    const bool scan_active = app_shell.route() == ShellRoute::Analyzer &&
                             current_screen == Screen::spectrum &&
                             radio_service.spectrumStatus().active();
    const bool shell_time_driven = app_shell.route() == ShellRoute::Home ||
                                   app_shell.route() == ShellRoute::OnboardingReadiness ||
                                   app_shell.route() == ShellRoute::Storage ||
                                   app_shell.route() == ShellRoute::DeviceStatus;
    const bool time_driven_screen = shell_time_driven ||
                                    (app_shell.route() == ShellRoute::Analyzer &&
                                     (current_screen == Screen::survey ||
                                      current_screen == Screen::events ||
                                      current_screen == Screen::protocols ||
                                      current_screen == Screen::nodes ||
                                      current_screen == Screen::node_detail ||
                                      current_screen == Screen::map ||
                                      current_screen == Screen::utilization ||
                                      current_screen == Screen::timeline));
    // This cadence is for AMBIENT change only -- a new position, a node
    // heard -- because every direct interaction with the map already rebuilds
    // the screen on the spot: the zoom chips, the layer chip, trackball pan
    // and click, and touch drag all call build_current_screen() themselves.
    //
    // The map was singled out for 200 ms on the theory that being dragged and
    // zoomed made it need a faster tick. It does not, and the tick was not
    // free: a rebuild tears down and recreates every LVGL object on the
    // screen, then re-checks the imagery cache whose key is quantised to
    // pixels -- so at deep zoom ordinary GPS jitter missed the cache and
    // repainted 320x204 pixels of layered double-precision noise, five times
    // a second, on a chip with no hardware doubles. Sitting still on the map
    // cost more than doing anything else on the device, and it competed with
    // the input handling, which is what made pressing the buttons feel slow.
    const std::uint32_t dynamic_interval_ms = scan_active ? 150U : 1000U;
    if((scan_active || time_driven_screen) &&
       now - last_dynamic_ui_refresh_ms >= dynamic_interval_ms) {
        last_dynamic_ui_refresh_ms = now;
        redraw = true;
    }
    if(redraw) build_current_screen();

    lv_timer_handler();
    delay(5);
}

#endif // LILYSHARK_DEVICE
