#pragma once

// Every library and core header the app uses, for whichever build this is, and
// the few declarations that have to live outside the app's own namespace.

#include <array>
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <cstdio>
#include <cstdarg>
#if !defined(ESP_PLATFORM)
#include <sys/stat.h>
#include <unistd.h>
#endif
#include <cstring>
#include <functional>
#include <new>

#if defined(LILYSHARK_DEVICE)
#include <Arduino.h>
#include <Preferences.h>
#include <SD.h>
#include <SPI.h>
#include <TFT_eSPI.h>
#include <Wire.h>
#include <esp_timer.h>
#if defined(ESP_PLATFORM)
#include <esp_heap_caps.h>
#endif
#else
#include <SDL.h>
#endif
#include <lvgl.h>
#if !defined(LILYSHARK_DEVICE)
#include <src/drivers/sdl/lv_sdl_keyboard.h>
#include <src/drivers/sdl/lv_sdl_mouse.h>
#include <src/drivers/sdl/lv_sdl_window.h>
#include "lilyshark/simulator/live_telemetry.h"
#endif

#include "theme.h"
#include "lilyshark/protocols/meshcore_chat.h"
#include "lilyshark/core/app_settings.h"
#include "lilyshark/core/channel_keys.h"
#include "lilyshark/core/identity_watch.h"
#include "lilyshark/core/mesh_identity.h"
#include "lilyshark/core/builtin_profiles.h"
#include "lilyshark/core/diagnostic_tools.h"
#include "lilyshark/core/spectrum.h"
#include "lilyshark/export/capture_storage.h"
#include "lilyshark/ui/app_shell.h"
#include "lilyshark/ui/assets/lilyshark_wordmark_a8.h"
#if !defined(LILYSHARK_DEVICE)
#include "lilyshark/device/simulate_source.h"
#include "lilyshark/export/lilyshark_capture.h"
#include "lilyshark/export/posix_capture_sink.h"
#include "lilyshark/protocols/meshcore_decoder.h"
#include "lilyshark/protocols/meshtastic_decoder.h"
#include "lilyshark/protocols/meshtastic_encode.h"
#include "lilyshark/protocols/meshtastic_payload.h"
#include "lilyshark/protocols/reticulum_decoder.h"
#include "lilyshark/ui/packet_presentation.h"
#endif
#if defined(LILYSHARK_DEVICE)
#include "lilyshark/core/monotonic_time.h"
#include "lilyshark/core/capture_runtime.h"
#include "lilyshark/core/position_sharing.h"
#include "lilyshark/device/simulate_source.h"
#include "lilyshark/core/profile_settings.h"
#include "lilyshark/core/profile_tuning.h"
#include "lilyshark/core/rolling_diagnostics.h"
#include "lilyshark/core/runtime_event_history.h"
#include "lilyshark/core/survey_accumulator.h"
#include "lilyshark/crypto/ed25519.h"
#include "lilyshark/device/hardware_status.h"
#include "lilyshark/device/tdeck_chime.h"
#include "lilyshark/device/tdeck_ble.h"
#include "lilyshark/protocols/meshtastic_api.h"
#include "lilyshark/device/radio_service.h"
#include "lilyshark/device/screenshot.h"
#include "lilyshark/device/tdeck_display_init.h"
#include "lilyshark/device/touch.h"
#include "lilyshark/device/tdeck_sd_sink.h"
#include "lilyshark/export/lilyshark_capture.h"
#include "lilyshark/export/pcap_loratap.h"
#include "lilyshark/protocols/meshcore_decoder.h"
#include "lilyshark/protocols/meshcore_encode.h"
#include "lilyshark/protocols/meshtastic_decoder.h"
#include "lilyshark/protocols/meshtastic_encode.h"
#include "lilyshark/protocols/meshtastic_payload.h"
#include "lilyshark/protocols/lxmf_decoder.h"
#include "lilyshark/protocols/reticulum_decoder.h"
#include "lilyshark/shelby/shelby_pointer_decoder.h"
#include "lilyshark/tdeck.h"
#include "lilyshark/ui/packet_presentation.h"
#endif

/// Which channel a frame goes out on. All-null is the public default channel,
/// which is what every caller but Chat sends on and what this deck did
/// exclusively until it learned to answer a keyed one.
///
/// The three fields are set together or not at all, because they are three
/// views of one decision: `key` seals the body and is half of the header
/// hash, `name` is the other half, and `fingerprint` is the one of the three
/// that is safe to keep — it is what a chat line records so a sent message
/// lands in the conversation it was written in instead of beside the public
/// one. Only `key` is secret; it is handed to AES and never stored.
///
/// Declared for both builds, not just the one that owns a radio: the
/// simulator's Chat has to be able to say which channel a message went out
/// on, and a screen that models the wrong thing is not a rehearsal.
struct MeshtasticChannelSeal {
    const std::uint8_t *key = nullptr;
    const char *name = nullptr;
    const char *fingerprint = nullptr;
};

#if defined(LILYSHARK_DEVICE)
bool transmit_meshtastic(lilyshark::MeshtasticPort port, const char *text,
                         std::uint32_t to_node = 0xffffffffU,
                         const MeshtasticChannelSeal &seal = MeshtasticChannelSeal{}) noexcept;
void transmit_meshtastic_ack(std::uint32_t to_node, std::uint32_t packet_id,
                             const MeshtasticChannelSeal &seal = MeshtasticChannelSeal{}) noexcept;
void announce_local_mesh_identity() noexcept;
bool send_nodeinfo_beacon(std::uint32_t now_ms) noexcept;
const char *transmit_shared_position(std::uint32_t now_ms) noexcept;
/// Queue a MeshCore message: to a person, to Public, or to the seal's channel.
/// Returns nullptr, or the short reason it was not sent.
const char *transmit_meshcore_text(const char *text, std::uint32_t to_contact = 0xffffffffU,
                                   const MeshtasticChannelSeal &seal =
                                       MeshtasticChannelSeal{}) noexcept;
#endif

#if defined(SET_LOOP_TASK_STACK_SIZE)
// The loop task checks signatures as frames arrive. Doubting one goes about
// 6 KB deep on the ESP32-S3, on top of whatever LVGL and the radio callback
// already had on the default 8 KB.
SET_LOOP_TASK_STACK_SIZE(16U * 1024U);
#endif

#if defined(LILYSHARK_DEVICE)
// Defined in firmware/src/assets/map_tiles_baked.cpp, generated by
// scripts/maps/embed_map_tiles.py from firmware/assets/maps/*.rgb565. Declared at global
// scope on purpose: inside the anonymous namespace below this would name a
// different symbol and fail to link.
namespace lilyshark {
const std::uint16_t *bakedMapTile(const char *kind, double cell_lat,
                                  double cell_lon, int zoom) noexcept;
double bakedMapTileLat() noexcept;
double bakedMapTileLon() noexcept;
bool hasBakedMapTiles() noexcept;
int bakedMapTileZoomAtOrBelow(const char *kind, double cell_lat, double cell_lon,
                              int zoom) noexcept;
}
#endif

namespace {
using namespace lilyshark;
} // namespace
