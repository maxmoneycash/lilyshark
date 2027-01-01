#pragma once

// What the deck accepts over USB and Bluetooth.

#if defined(LILYSHARK_DEVICE)

#include "../chat/threads.h"
#include "../event_log.h"
#include "../spectrum_plot.h"
#include "../state.h"
#include "ingest.h"
#include "link_output.h"
#include "mesh_transmit.h"

void handle_mesh_tx_command(const char *line) noexcept
{
    if (std::strncmp(line, "LSK NODE ", 9) == 0) {
        // LSK NODE <8-hex id> <lat*1e7> <lon*1e7> <label>
        unsigned long id = 0;
        long lat_i = 0;
        long lon_i = 0;
        char label[9]{};
        const int fields = std::sscanf(line + 9, "%8lx %ld %ld %8s", &id, &lat_i, &lon_i, label);
        if (fields < 3 || id == 0UL || id == 0xffffffffUL) {
            emit_lsk_println("LSK ERR {\"reason\":\"bad-node\"}");
            return;
        }
        NetRumourNode *slot = nullptr;
        for (NetRumourNode &candidate : net_rumour_nodes) {
            if (candidate.id == static_cast<std::uint32_t>(id)) { slot = &candidate; break; }
        }
        if (slot == nullptr) {
            for (NetRumourNode &candidate : net_rumour_nodes) {
                if (candidate.id == 0U) { slot = &candidate; break; }
            }
        }
        if (slot == nullptr) {
            // Full: the oldest rumour makes room. Rumours are cheap.
            slot = &net_rumour_nodes[0];
            for (NetRumourNode &candidate : net_rumour_nodes) {
                if (candidate.heard_ms < slot->heard_ms) slot = &candidate;
            }
        }
        slot->id = static_cast<std::uint32_t>(id);
        std::snprintf(slot->label, sizeof(slot->label), "%s", label);
        slot->latitude_degrees = static_cast<double>(lat_i) / 1e7;
        slot->longitude_degrees = static_cast<double>(lon_i) / 1e7;
        slot->heard_ms = millis();
        live_data_dirty = true;
        emit_lsk_println("LSK OK {\"kind\":\"node\"}");
        return;
    }
    // Deliberate advert over USB, for testing next to a stock node. The bare
    // form matches what the deck sends on its own; the flood form is the
    // explicit request that costs the whole mesh airtime, which is why it is
    // never the automatic one.
    const bool advert_flood = std::strcmp(line, "LSK TX meshcore advert flood") == 0;
    if (advert_flood || std::strcmp(line, "LSK TX meshcore advert") == 0) {
        const char *failure = transmit_meshcore_advert(
            advert_flood ? MeshCoreAdvertReach::Flood : MeshCoreAdvertReach::ZeroHop);
        if (failure != nullptr) {
            emit_lsk_printf("LSK ERR {\"proto\":\"meshcore\",\"reason\":\"%s\"}\n", failure);
            return;
        }
        emit_lsk_printf("LSK OK {\"proto\":\"meshcore\",\"kind\":\"advert\",\"reach\":\"%s\"}\n",
                      advert_flood ? "flood" : "zero-hop");
        record_runtime_event(RuntimeEventSeverity::Success, RuntimeEventType::System,
                             advert_flood ? "MeshCore flood advert transmitted"
                                          : "MeshCore advert transmitted");
        return;
    }
    // `LSK TX meshcore public <text>` and `LSK TX meshcore dm <8 hex> <text>`,
    // for testing next to a stock node.
    const bool to_public = std::strncmp(line, "LSK TX meshcore public ", 23) == 0;
    if (to_public || std::strncmp(line, "LSK TX meshcore dm ", 19) == 0) {
        std::uint32_t contact = 0xffffffffU;
        const char *text = line + 23;
        const char *failure = nullptr;
        if (!to_public) {
            char *end = nullptr;
            contact = static_cast<std::uint32_t>(std::strtoul(line + 19, &end, 16));
            if (end != line + 27 || *end != ' ') failure = "bad-contact";
            text = end + 1;
        }
        if (failure == nullptr) failure = transmit_meshcore_text(text, contact);
        if (failure != nullptr) {
            emit_lsk_printf("LSK ERR {\"proto\":\"meshcore\",\"reason\":\"%s\"}\n", failure);
        } else {
            emit_lsk_printf("LSK OK {\"proto\":\"meshcore\",\"kind\":\"%s\"}\n",
                            to_public ? "public" : "dm");
        }
        return;
    }
    if (std::strncmp(line, "LSK TX meshcore", 15) == 0) {
        emit_lsk_println("LSK ERR {\"reason\":\"bad-tx\"}");
        return;
    }
    if (std::strncmp(line, "LSK TX meshtastic text ", 23) == 0) {
        const char *text = line + 23;
        const bool ok = transmit_meshtastic(MeshtasticPort::TextMessage, text);
        emit_lsk_printf("LSK %s {\"proto\":\"meshtastic\",\"kind\":\"text\"}\n", ok ? "OK" : "ERR");
        if (ok) {
            record_runtime_event(RuntimeEventSeverity::Success, RuntimeEventType::System,
                                 "Meshtastic text transmitted");
        }
        return;
    }
    if (std::strncmp(line, "LSK TX meshtastic dm ", 21) == 0) {
        const char *cursor = line + 21;
        std::uint32_t dest = 0;
        bool any_digit = false;
        std::uint8_t digits = 0;
        while (*cursor != '\0' && *cursor != ' ') {
            if (digits >= 8U) {
                emit_lsk_println("LSK ERR {\"reason\":\"bad-tx\"}");
                return;
            }
            dest <<= 4U;
            const char hex = *cursor++;
            ++digits;
            if (hex >= '0' && hex <= '9') {
                dest |= static_cast<std::uint32_t>(hex - '0');
            } else if (hex >= 'a' && hex <= 'f') {
                dest |= static_cast<std::uint32_t>(hex - 'a' + 10);
            } else if (hex >= 'A' && hex <= 'F') {
                dest |= static_cast<std::uint32_t>(hex - 'A' + 10);
            } else {
                emit_lsk_println("LSK ERR {\"reason\":\"bad-tx\"}");
                return;
            }
            any_digit = true;
        }
        if (!any_digit || *cursor != ' ' || cursor[1] == '\0') {
            emit_lsk_println("LSK ERR {\"reason\":\"bad-tx\"}");
            return;
        }
        const char *text = cursor + 1;
        const bool ok = transmit_meshtastic(MeshtasticPort::TextMessage, text, dest);
        emit_lsk_printf("LSK %s {\"proto\":\"meshtastic\",\"kind\":\"dm\"}\n", ok ? "OK" : "ERR");
        if (ok) {
            chat_remember_peer(dest, nullptr);
            record_runtime_event(RuntimeEventSeverity::Success, RuntimeEventType::System,
                                 "Meshtastic DM transmitted");
        }
        return;
    }
    if (std::strcmp(line, "LSK TX meshtastic position") == 0) {
        // An explicit request is still a position: it obeys SHARE POSITION
        // and the precision rule, and says which one stopped it.
        const char *refused = transmit_shared_position(millis());
        if (refused != nullptr) {
            emit_lsk_printf(
                "LSK ERR {\"proto\":\"meshtastic\",\"kind\":\"position\",\"reason\":\"%s\"}\n",
                refused);
        } else {
            emit_lsk_println("LSK OK {\"proto\":\"meshtastic\",\"kind\":\"position\"}");
        }
        return;
    }
    if (std::strcmp(line, "LSK TX meshtastic nodeinfo") == 0) {
        // Explicit, so not held to the automatic floor -- but once sent it
        // counts as the latest NodeInfo, so an automatic one does not follow.
        const bool ok = transmit_meshtastic(MeshtasticPort::NodeInfo, nullptr);
        if (ok) {
            const std::uint32_t sent_ms = millis();
            mesh_beacon_last_nodeinfo_ms = sent_ms == 0U ? 1U : sent_ms;
        }
        emit_lsk_printf("LSK %s {\"proto\":\"meshtastic\",\"kind\":\"nodeinfo\"}\n",
                      ok ? "OK" : "ERR");
        return;
    }
    emit_lsk_println("LSK ERR {\"reason\":\"bad-tx\"}");
}

void handle_mesh_inject_command(const char *line) noexcept
{
    // A frame heard by a radio somewhere else, relayed here over the
    // internet by the linked analyzer. It enters through the same ingest
    // as an over-the-air frame -- nodes, map, chat, notifications, chime
    // -- marked FrameOrigin::Net so provenance survives: the packet
    // inspector says NET, the OTA-only PCAP refuses it, and the .lscap
    // record carries the net-relayed flag. It is never retransmitted on
    // RF; injecting is hearing, not repeating.
    const char *cursor = line + 8;
    std::uint8_t bytes[kMaxFrameBytes]{};
    std::size_t length = 0;
    bool bad = *cursor == '\0';
    while (!bad && *cursor != '\0' && length < kMaxFrameBytes) {
        std::uint8_t value = 0;
        for (int nibble = 0; nibble < 2 && !bad; ++nibble) {
            const char hex = *cursor++;
            value = static_cast<std::uint8_t>(value << 4U);
            if (hex >= '0' && hex <= '9') value |= static_cast<std::uint8_t>(hex - '0');
            else if (hex >= 'a' && hex <= 'f') value |= static_cast<std::uint8_t>(hex - 'a' + 10);
            else if (hex >= 'A' && hex <= 'F') value |= static_cast<std::uint8_t>(hex - 'A' + 10);
            else bad = true;
        }
        if (!bad) bytes[length++] = value;
    }
    if (bad || length == 0U || *cursor != '\0') {
        emit_lsk_println("LSK ERR {\"reason\":\"bad-inj\"}");
        return;
    }
    RawFrame frame{};
    (void)frame.assignPayload(bytes, length);
    const RadioProfile &profile = radio_service.activeProfile();
    #if defined(ESP_PLATFORM)
    frame.rf.timestamp_us = static_cast<std::uint64_t>(esp_timer_get_time());
#else
    frame.rf.timestamp_us = static_cast<std::uint64_t>(millis()) * 1000ULL;
#endif
    frame.rf.center_frequency_hz = profile.center_frequency_hz;
    frame.rf.bandwidth_hz = profile.bandwidth_hz;
    frame.rf.spreading_factor = profile.spreading_factor;
    frame.rf.coding_rate_denominator = profile.coding_rate_denominator;
    frame.rf.sync_word = profile.sync_word;
    frame.rf.profile_id = profile.id;
    frame.rf.present_fields = RfFieldTimestamp | RfFieldFrequency | RfFieldBandwidth;
    frame.rf.modulation = Modulation::LoRa;
    frame.rf.direction = FrameDirection::Receive;
    // The bridging radio validated the CRC before the frame left its air;
    // relaying preserves that claim rather than re-judging it.
    frame.rf.crc = CrcStatus::Valid;
    frame.rf.origin = FrameOrigin::Net;
    ingest_analyzer_frame(frame, profile, true);
    emit_lsk_println("LSK OK {\"kind\":\"inj\"}");
    return;
}

void handle_sweep_link_command(const char *line) noexcept
{
    // "LSK SWEEP start" runs the same SX1262 spectral scan the deck's own
    // SPECTRUM screen starts, with the profile and scan mode currently
    // selected on the deck. The refusals mirror the on-screen ones, because
    // the web analyzer must not do what the operator standing at the deck
    // could not.
    const char *verb = line + 10;
    if (std::strcmp(verb, "start") == 0) {
        if (app_settings.simulate_mode) {
            emit_lsk_println("LSK ERR {\"reason\":\"simulate-mode\"}");
            return;
        }
        if (survey_running) {
            emit_lsk_println("LSK ERR {\"reason\":\"survey-running\"}");
            return;
        }
        if (radio_service.spectrumStatus().active()) {
            emit_lsk_println("LSK ERR {\"reason\":\"sweep-already-running\"}");
            return;
        }
        const SpectrumSweepRequest request = spectrum_request_for_profile(
            radio_service.activeProfile(), spectrum_scan_mode);
        if (!radio_service.startSpectrumSweep(request)) {
            const bool radio_down = radio_service.spectrumStatus().failure ==
                                    SpectrumSweepFailure::RadioUnavailable;
            emit_lsk_printf("LSK ERR {\"reason\":\"%s\"}\n",
                          radio_down ? "radio-unavailable" : "start-failed");
            return;
        }
        // The scan silently pauses packet receive; the event log is how the
        // operator learns the pause was asked for, not a radio fault.
        record_runtime_event(RuntimeEventSeverity::Info, RuntimeEventType::Spectrum,
                             "Web analyzer started a spectrum scan; receive paused");
        emit_lsk_println("LSK OK {\"kind\":\"sweep\",\"state\":\"started\"}");
        return;
    }
    if (std::strcmp(verb, "stop") == 0) {
        // Stopping an already-idle sweep succeeds: the caller wanted no sweep
        // running and none is, and the web side retries stop on reconnect.
        if (radio_service.spectrumStatus().active()) {
            radio_service.cancelSpectrumSweep();
        }
        emit_lsk_println("LSK OK {\"kind\":\"sweep\",\"state\":\"stopped\"}");
        return;
    }
    emit_lsk_println("LSK ERR {\"reason\":\"bad-sweep\"}");
}

/// One line per completed sweep pass, whether the pass was started from this
/// link or from the deck's own SPECTRUM screen. Each frequency point's 33-bin
/// power histogram collapses to the strongest occupied bin -- the same peak
/// the deck's trace draws -- and a point the scanner never filled reports the
/// catch-all floor bin rather than inventing a reading.
void emit_analyzer_sweep_result() noexcept
{
    if (!analyzer_link_active) return;
    const SpectrumSweepResult &result = radio_service.spectrumResult();
    if (result.point_count == 0U) return;
    // f0 and f1 are the OUTER EDGES of the reported bins: the reader places
    // bin i at f0 + (i + 0.5) * (f1 - f0) / bins. The sweep measures AT
    // start, start + step, ... which are bin centres, so sending those as the
    // edges squeezed every reading half a step inward -- the whole trace drawn
    // a little to the wrong side of where the radio actually listened. Half a
    // step outward at each end makes the reader's arithmetic land back on the
    // frequencies the SX1262 was tuned to.
    const std::uint32_t half_step_hz = result.request.step_hz / 2U;
    const std::uint32_t first_hz = result.points[0].frequency_hz;
    const std::uint32_t last_hz = result.points[result.point_count - 1U].frequency_hz;
    emit_lsk_printf("LSK S {\"f0\":%lu,\"f1\":%lu,\"bins\":%u,\"db\":[",
                  static_cast<unsigned long>(first_hz > half_step_hz ? first_hz - half_step_hz
                                                                     : 0U),
                  static_cast<unsigned long>(last_hz + half_step_hz),
                  static_cast<unsigned>(result.point_count));
    for (std::uint16_t point = 0; point < result.point_count; ++point) {
        const SpectrumBinSummary summary = summarizeSpectrumBins(result.points[point].counts);
        const std::size_t bin = summary.has_samples
            ? summary.strongest_nonzero_bin
            : kSpectrumPowerBinCount - 1U;
        emit_lsk_printf("%s%d", point == 0U ? "" : ",",
                      static_cast<int>(spectrumBinDbmX10(bin) / 10));
    }
    emit_lsk_println("]}");
}

void handle_analyzer_link_command(const char *line, bool from_ble) noexcept
{
    if(std::strcmp(line, "LSK HELLO") == 0) {
        const bool first_link = !analyzer_link_active;
        if (from_ble) analyzer_ble_link_active = true;
        else analyzer_usb_link_active = true;
        analyzer_link_active = true;
        analyzer_link_last_telemetry_ms = 0;
        emit_lsk_printf(
            "LSK ID {\"app\":\"lilyshark\",\"fw\":\"%s\",\"board\":\"t-deck\",\"node\":\"!%08lx\"}\n",
            firmware_version, static_cast<unsigned long>(localMeshtasticNodeNum()));
        if(first_link) {
            record_runtime_event(RuntimeEventSeverity::Success, RuntimeEventType::System,
                                 "Web analyzer linked");
            // A new link is a reason to announce, not a reason to spend the
            // channel: the NodeInfo honours the automatic floor, so plugging
            // a cable in and out cannot become a transmit button. It no
            // longer sends a position at all. That is the beacon's job, and
            // this was a second, unpaced path that put the exact fix on the
            // air every time a cable or a Bluetooth client linked.
            if (!app_settings.simulate_mode && radio_service.status().initialized &&
                onboarding_complete) {
                (void)send_nodeinfo_beacon(millis());
            }
        }
    } else if(std::strcmp(line, "LSK BYE") == 0) {
        if(analyzer_link_active) {
            record_runtime_event(RuntimeEventSeverity::Info, RuntimeEventType::System,
                                 "Web analyzer link closed");
        }
        if (from_ble) analyzer_ble_link_active = false;
        else analyzer_usb_link_active = false;
        analyzer_link_active = analyzer_usb_link_active || analyzer_ble_link_active;
    } else if(std::strncmp(line, "LSK TX ", 7) == 0) {
        handle_mesh_tx_command(line);
    } else if(std::strncmp(line, "LSK INJ ", 8) == 0) {
        handle_mesh_inject_command(line);
    } else if(std::strncmp(line, "LSK SWEEP ", 10) == 0) {
        handle_sweep_link_command(line);
    }
}

#endif // LILYSHARK_DEVICE
