#pragma once

// What the deck is doing right now: which screen is up, what is selected, and
// what the radio and the card are in the middle of.

#include "platform.h"

namespace {

enum class Screen : uint8_t {
    traffic,
    traffic_filter,
    protocols,
    protocol_detail,
    spectrum,
    nodes,
    node_detail,
    packet_detail,
    map,
    survey,
    utilization,
    timeline,
    events,
    messages,
    identity,
    count,
};

enum class SpectrumScanMode : std::uint8_t {
    FastNarrow = 0U,
    DeepBand,
};

struct PacketRow {
    const char * time;
    const char * source;
    const char * destination;
    const char * port;
    const char * hops;
    const char * snr;
};

struct NodeRow {
    const char * name;
    const char * seen;
    const char * battery;
    uint8_t spark_seed;
};

struct Point {
    lv_coord_t x;
    lv_coord_t y;
};

constexpr std::array<const char *, static_cast<size_t>(Screen::count)> screen_names = {
    "TRAFFIC", "TRAFFIC FILTER", "PROTOCOLS", "PROTOCOL DETAIL", "SPECTRUM", "NODES", "NODE DETAIL", "PACKET DETAIL",
    "MAP", "SURVEY", "UTILIZATION", "TIMELINE", "EVENTS", "MESSAGES", "WATCH",
};

constexpr std::array<PacketRow, 15> packets = {{
    {"14:02:11", "Yosemite",  "^all",   "POS",   "3", "-7.2"},
    {"14:02:09", "Hilltop7",  "Node42", "TEXT",  "1", "-11.4"},
    {"14:02:07", "Relay-3",   "^all",   "TELE",  "2", "-9.1"},
    {"14:02:05", "Node42",    "^all",   "ROUTE", "1", "-14.0"},
    {"14:02:05", "Node42",    "^all",   "ROUTE", "1", "-14.0"},
    {"14:02:03", "Tracker-9", "^all",   "POS",   "1", "-14.0"},
    {"14:02:01", "Relay-3",   "^all",   "HUKE",  "2", "-12.0"},
    {"14:01:59", "Mearnes-7", "^all",   "ROUTE", "1", "-14.4"},
    {"14:01:57", "Node42",    "^all",   "ROUTE", "1", "-14.0"},
    {"14:01:55", "Tracker-9", "^all",   "POS",   "1", "-14.0"},
    {"14:01:53", "Hilltop7",  "Node42", "TEXT",  "1", "-14.0"},
    {"14:01:51", "Node42",    "^all",   "ROUTE", "2", "-14.0"},
    {"14:01:49", "Tracker-9", "^all",   "POS",   "1", "-5.2"},
    {"14:01:47", "Relay-3",   "^all",   "TELE",  "2", "-8.6"},
    {"14:01:45", "Yosemite",  "Node42", "ROUTE", "1", "-10.1"},
}};

constexpr std::array<NodeRow, 8> nodes = {{
    {"Yosemite",  "12s", "85%",  3},
    {"Hilltop7",  "1m",  "100%", 7},
    {"Relay3",    "4m",  "78%",  11},
    {"BaseCamp",  "7m",  "92%",  17},
    {"Mobile-4",  "12m", "61%",  23},
    {"Tracker-9", "15m", "55%",  29},
    {"Node42",    "18m", "67%",  31},
    {"RidgeLink", "22m", "48%",  37},
}};

struct FieldPeerFix {
    const char *name;
    double lat;
    double lon;
};

constexpr std::array<FieldPeerFix, 8> kFieldPeers = {{
    {"Yosemite",  37.77850, -122.42180},
    {"Hilltop7",  37.78180, -122.41250},
    {"Relay3",    37.77210, -122.40600},
    {"BaseCamp",  37.78750, -122.42800},
    {"Mobile-4",  37.77300, -122.42400},
    {"Tracker-9", 37.77650, -122.40050},
    {"Node42",    37.76680, -122.41600},
    {"RidgeLink", 37.78400, -122.41480},
}};

constexpr char firmware_version[] = "v0.1.0-alpha.9";
Screen current_screen = Screen::traffic;
AppShell app_shell{};
AppSettings app_settings = defaultAppSettings();
std::size_t onboarding_network_selection = 0;
std::size_t onboarding_profile_selection = 0;
std::size_t display_input_selection = 0;
bool onboarding_complete = false;
bool onboarding_save_failed = false;
bool reset_save_failed = false;
bool display_settings_save_failed = false;
bool capture_settings_save_failed = false;
bool startup_services_complete = false;
bool reset_confirmation_yes = false;
std::size_t spectrum_confirmation_selection = 1U;
SpectrumScanMode spectrum_scan_mode = SpectrumScanMode::FastNarrow;
char shell_notice[64]{};
// A message banner should fade on its own; a stale "NEW MESSAGE" is worse than
// none. Zero means nothing is pending.
std::uint32_t chat_notice_until_ms = 0;
// Nodes we have already announced. The capture store is bounded, so a node
// can drop out of it and come back; without this the same neighbour would be
// announced as new over and over.
std::array<std::uint32_t, 16> announced_nodes{};
std::size_t announced_node_count = 0;

// The internet's view of the neighbourhood, pushed down the USB link by the
// web analyzer as "LSK NODE" lines. Rumour, not reception: these fill the
// node list and map only behind everything the radio itself heard, and carry
// the same via-net provenance as bridged frames.
struct NetRumourNode {
    std::uint32_t id = 0;
    char label[9]{};
    double latitude_degrees = 0.0;
    double longitude_degrees = 0.0;
    std::uint32_t heard_ms = 0;
};
std::array<NetRumourNode, 16> net_rumour_nodes{};

// Where the PHONE says it is.
//
// The deck's GPS is a patch antenna behind a plastic case; indoors it often
// never fixes. The phone in the same pocket almost always has a fix and a far
// better antenna, and Meshtastic's own app already sends its position to the
// radio -- so an ordinary client expects the radio to be able to use it.
//
// Using it is a decision about the operator's location, so it is held to the
// same rule as the deck's own GPS and decided in one place,
// selectSharedPosition(): nothing goes out unless SHARE POSITION is on, and
// then only at stock Meshtastic's public-channel precision -- the same thing
// stock firmware does to a phone's position (PositionModule::
// alterReceivedProtobuf truncates it to the channel's precision). It used to
// be broadcast exact, with no setting at all, whenever the deck lacked a fix.
//
// It is a FALLBACK, never an override: the deck's own receiver is the better
// evidence about where the DECK is, and a phone left on a desk while the deck
// walks away would otherwise place the desk. It goes stale on its own
// schedule so a disconnected phone stops speaking for the deck within the
// hour.
struct PhoneFix {
    bool valid = false;
    double latitude_degrees = 0.0;
    double longitude_degrees = 0.0;
    std::uint32_t received_ms = 0;
};
PhoneFix phone_fix{};

/// A phone fix is good for an hour. Long enough that a phone that briefly
/// drops Bluetooth keeps the deck placed, short enough that a deck carried
/// away from its phone stops claiming the phone's last known corner.
constexpr std::uint32_t kPhoneFixStaleMs = 3600000U;

bool phone_fix_usable(std::uint32_t now_ms) noexcept
{
    if (!phone_fix.valid) return false;
    return now_ms - phone_fix.received_ms < kPhoneFixStaleMs;
}

// Our Curve25519 identity, and the public keys peers have published in their
// NodeInfo. A direct message can only be sealed to someone whose key we hold;
// everyone else still gets the channel-key message they can read, because a
// message nobody can open is worse than one the channel can.
::lilyshark::MeshtasticPkcKeypair pkc_identity{};
bool pkc_identity_ready = false;

// Who is on the mesh, which keys they hold to, and what does not add up. The
// watch owns peer keys because a key is only as good as the care taken over
// replacing it: a direct message is sealed to the first key heard from a node,
// and stays sealed to that one until the operator says otherwise.
#if defined(ESP_PLATFORM)
/// 25 KB, so PSRAM. The heap is a fallback and a missing watch is survivable:
/// peers then have no key, and a message to one says so by going out under the
/// channel key as it would to any node that never published one.
IdentityWatch *identity_watch() noexcept
{
    static IdentityWatch *watch = nullptr;
    static bool tried = false;
    if (!tried) {
        tried = true;
        void *memory = heap_caps_malloc(sizeof(IdentityWatch), MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
        if (memory == nullptr) memory = heap_caps_malloc(sizeof(IdentityWatch), MALLOC_CAP_8BIT);
        if (memory != nullptr) watch = new (memory) IdentityWatch;
    }
    return watch;
}
#else
IdentityWatch *identity_watch() noexcept
{
    static IdentityWatch watch;
    return &watch;
}
#endif

/// The key we hold for `node`, or nullptr when we have never heard its
/// NodeInfo carry one.
const std::uint8_t *peer_public_key_for(std::uint32_t node) noexcept
{
    const IdentityWatch *watch = identity_watch();
    return watch == nullptr ? nullptr : watch->keyFor(node);
}
// Why the capture path is not writing, right now. Held next to the counters
// below because a count with no cause is half an answer: "eleven frames did
// not reach the card" is only actionable once it also says the card was full.
lilyshark::CaptureStorageStatus capture_storage_status =
    lilyshark::CaptureStorageStatus::CaptureDisabled;

// Frames that arrived while the operator had capture switched ON and no LSCAP
// file was taking them.
//
// The deck already logs one event when a write fails and stops recording.
// What it did not do is account for everything that arrived afterwards: the
// radio kept decoding, the screens kept filling, and the .lscap on the card
// ended at a clean record boundary, so it read back as a complete, valid
// capture of a quiet hour. Nothing anywhere said the hour had not been quiet.
//
// This is the same shape as heard_but_unreported below, and for the same
// reason: an instrument that discards evidence has to say how much it
// discarded and why. Bucketed by cause because "the card was full" and "the
// card was pulled" cost the operator different things.
struct CaptureUnwritten {
    std::uint32_t no_card = 0;
    std::uint32_t card_full = 0;
    std::uint32_t write_refused = 0;
    std::uint32_t card_gone = 0;
    std::uint32_t other = 0;

    std::uint32_t total() const noexcept
    {
        return no_card + card_full + write_refused + card_gone + other;
    }
};
CaptureUnwritten capture_unwritten{};

// Count one frame the capture file did not get, under whatever the storage
// path last said was wrong with it.
void count_unwritten_frame() noexcept
{
    switch(capture_storage_status) {
    case lilyshark::CaptureStorageStatus::NoCard:
        ++capture_unwritten.no_card;
        break;
    case lilyshark::CaptureStorageStatus::CardFull:
        ++capture_unwritten.card_full;
        break;
    case lilyshark::CaptureStorageStatus::WriteRefused:
        ++capture_unwritten.write_refused;
        break;
    case lilyshark::CaptureStorageStatus::CardStoppedAnswering:
        ++capture_unwritten.card_gone;
        break;
    default:
        // Every other status is a real cause too -- a refused folder, 9999
        // used names -- and lumping them into one bucket is honest as long as
        // the label beside the count still names the specific status.
        ++capture_unwritten.other;
        break;
    }
}

lv_obj_t * root = nullptr;
#if defined(LILYSHARK_DEVICE)
static uint8_t * spectrum_buffer = nullptr;
CaptureRuntime<64> capture_runtime{};
MeshtasticDecoder meshtastic_decoder{};
MeshCoreDecoder meshcore_decoder{};
ReticulumDecoder reticulum_decoder{};
ShelbyPointerDecoder shelby_pointer_decoder{};
TDeckRadioService radio_service{};
TDeckHardwareStatus hardware_status{};
// Simulate mode exercises the real decoder and analyzer path. Its frames carry
// explicit provenance in native captures, stay out of LoRaTap PCAP, and cannot
// mix with live SX1262 traffic because receive is paused while the mode is on.
lilyshark::device::SimulateSource simulate_source{};
TDeckTouch touch_service{};
TDeckSdByteSink pcap_sink{};
PcapLoraTapWriter pcap_writer{pcap_sink};
TDeckSdByteSink native_capture_sink{};
LilysharkCaptureWriter native_capture_writer{native_capture_sink};
std::size_t active_profile_index = 0;
bool live_data_dirty = false;
bool sd_mounted = false;
bool sd_io_error = false;
bool keyboard_ready = false;
bool screenshot_attempted = false;
bool pcap_recording = false;
bool native_capture_recording = false;
bool survey_running = false;
bool survey_has_result = false;
SurveyAccumulator survey_accumulator{};
RollingDiagnosticAccumulator rolling_diagnostics{};
RuntimeEventHistory runtime_event_history{};
bool first_frame_event_recorded = false;
// Defined with the ingest path below; the packet inspector renders with them.
void format_unix_date(std::uint32_t unix_seconds, char *out, std::size_t capacity) noexcept;
bool decode_frame_shelby_pointer(const FrameRecord &record, ShelbyPointer &out) noexcept;
// Defined with the channel-key store below, and declared here because the node
// summary and the packet inspector are built above it. Every screen that shows
// a decoded Meshtastic payload reads it through this pair, so the rule that a
// borrowed key never looks like the public one holds in one place rather than
// having to be remembered at each call site.
bool read_frame_payload(const FrameRecord &record, MeshtasticPayload &payload,
                        MeshtasticKeyState &key_state) noexcept;
bool read_frame_lxmf(const FrameRecord &record, LxmfMessage &message) noexcept;
const char *stored_key_name(const MeshtasticKeyState &key_state) noexcept;
void format_key_provenance(char *out, std::size_t capacity,
                           const MeshtasticKeyState &key_state) noexcept;

// Web-analyzer links share the LSK command path over USB CDC and BLE. The
// aggregate state gates telemetry; each carrier retains its own session flag.
bool analyzer_link_active = false;
bool analyzer_usb_link_active = false;
bool analyzer_ble_link_active = false;

// Frames the radio decoded cleanly and the analyzer link still did not
// report, counted rather than merely not sent.
//
// emit_analyzer_heard_frame drops anything that fails contributesToNodeSummary:
// a bad CRC, a malformed decode, or -- the one that surprises people -- a
// frame carrying no SOURCE at all. That last is not a bug: Reticulum names a
// destination and no sender, and MeshCore names neither, so there is
// genuinely nobody to attribute those to and inventing an attribution would
// be worse than dropping them.
//
// What WAS a bug is that the drop left no trace. The radio would count
// eighty received frames while the analyzer showed two, and every screen and
// script downstream reported "heard nothing" -- which reads as a dead band
// rather than as a band full of traffic this build cannot attribute. An
// instrument that discards evidence has to say how much.
struct HeardButUnreported {
    std::uint32_t crc_failed = 0;
    std::uint32_t malformed = 0;
    std::uint32_t no_source = 0;

    std::uint32_t total() const noexcept { return crc_failed + malformed + no_source; }
};
HeardButUnreported heard_but_unreported{};
std::uint32_t analyzer_link_last_telemetry_ms = 0;
// Mesh beacons run off the radio, independent of any USB link.
//
// Position pacing lives in PositionBeaconState (core/position_sharing): one
// hour between sends while the deck moves from one precision cell to
// another, six hours while it stays in the same one -- stock Meshtastic 2.8's
// default interval and stationary floor. And none of it runs unless the
// operator turned SHARE POSITION on, which a new or reset deck has not.
//
// The history matters. These were 60 s and 90 s, chosen when two decks on a
// private LongFast channel were the entire mesh. Measured on the Bay Area
// community slot they came to 42 transmissions in 24 minutes -- one every 34
// seconds -- into a channel shared with everyone else in the region, and the
// position they carried was the exact GPS fix. On a slow LoRa channel airtime
// is the one resource nobody can make more of, and a position is not the
// operator's alone to spend either: it says where they live.
::lilyshark::PositionBeaconState position_beacon{};
std::uint32_t mesh_beacon_last_nodeinfo_ms = 0;
// Stock's default NodeInfo interval (default_node_info_broadcast_secs).
constexpr std::uint32_t kNodeInfoBeaconMs = 10800000U;
// Stock never sends an unsolicited NodeInfo within ten minutes of the last
// one (NodeInfoModule's timeout before congestion scaling). Every automatic
// path -- boot, finishing setup, leaving Simulate mode, the analyzer linking
// -- goes through this floor, which is what stops them stacking: the boot
// announcement and the first pass of loop() used to send two NodeInfos
// back to back.
constexpr std::uint32_t kNodeInfoMinimumSpacingMs = 600000U;

// Our MeshCore identity. The public key IS the address on that network, so
// this has the same all-or-nothing rule as the Curve25519 keypair above: a
// deck that mints a new key every boot is a different stranger every boot.
// Only the expanded private key is persisted, because the public half is
// derivable from it and a second stored copy would be a second thing to go
// stale — the same choice MeshCore's own LocalIdentity::readFrom makes.
std::uint8_t meshcore_public_key[::lilyshark::crypto::kEd25519PublicKeySize]{};
std::uint8_t meshcore_private_key[::lilyshark::crypto::kEd25519PrivateKeySize]{};
bool meshcore_identity_ready = false;

// The people, messages and receipts of the MeshCore side.
#if defined(ESP_PLATFORM)
/// About 30 KB, so PSRAM. Without it the deck still analyses MeshCore.
::lilyshark::MeshCoreChat *meshcore_chat() noexcept
{
    static ::lilyshark::MeshCoreChat *chat = nullptr;
    static bool tried = false;
    if (!tried) {
        tried = true;
        void *memory = heap_caps_malloc(sizeof(::lilyshark::MeshCoreChat),
                                        MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
        if (memory != nullptr) chat = new (memory) ::lilyshark::MeshCoreChat;
    }
    return chat;
}
#else
::lilyshark::MeshCoreChat *meshcore_chat() noexcept
{
    static ::lilyshark::MeshCoreChat chat;
    return &chat;
}
#endif
::lilyshark::MeshCoreIdentity meshcore_identity() noexcept
{
    if (!meshcore_identity_ready) return {};
    return {meshcore_public_key, meshcore_private_key};
}
std::uint32_t meshcore_last_introduction_ms = 0;

// The advert clock. The deck has no real-time clock, and MeshCore receivers
// enforce per-identity monotonicity, so what is persisted is a floor rather
// than a time: seconds are reserved in NVS *before* any of them go on the air,
// which means every timestamp actually transmitted is below the stored floor
// and a power cycle mid-block resumes above everything already emitted.
// Persisting after transmitting would leave exactly the gap that makes a deck
// advertise perfectly and stay invisible.
std::uint32_t meshcore_clock_floor = 0;
std::uint32_t meshcore_clock_reserved_through = 0;
std::uint32_t meshcore_last_advert_timestamp = 0;
// Where the clock starts on a deck that has never advertised. Any plausible
// recent epoch works, because peers compare an advert only against the last
// one they stored for this key and never against their own clock; starting
// near this firmware's own age just keeps the number from looking absurd in a
// stock app's contact list. 2026-09-01T00:00:00Z.
constexpr std::uint32_t kMeshCoreAdvertEpochFloor = 1788220800U;
// One hour of seconds per NVS write. Long enough that the deck writes flash
// once an hour rather than once an advert, short enough that a reboot does not
// jump the identity's clock far enough to look like a different node's.
constexpr std::uint32_t kMeshCoreClockReserveSeconds = 3600U;

// MeshCore advert pacing. Zero is "not advertised on this profile yet", which
// is how walking into a MeshCore profile produces an immediate advert.
std::uint16_t meshcore_advert_profile_id = 0;
std::uint32_t meshcore_last_advert_ms = 0;
// A 107-byte advert at MeshCore's SF7/62.5 kHz costs about 0.42 s of airtime,
// so a quarter of an hour between them is roughly 0.05 % duty — fifteen times
// more sparing than the position beacon above, which is the floor this had to
// clear. An advert is a discovery packet rather than telemetry: a node that
// has heard us once keeps the contact, so repeating faster buys nothing and
// spends everybody's airtime. Arrival on the profile is what needs to be
// prompt, and that is handled separately.
constexpr std::uint32_t kMeshCoreAdvertMs = 900000U;

char analyzer_link_line[240]{};
std::size_t analyzer_link_line_length = 0;
bool analyzer_link_line_discarding = false;

bool observed_radio_initialized = false;
bool observed_radio_receiving = false;
bool pcap_bandwidth_warning_recorded = false;
bool pcap_synthetic_warning_recorded = false;
std::uint32_t last_ui_refresh_ms = 0;
std::uint32_t last_hardware_ui_refresh_ms = 0;
std::uint32_t last_dynamic_ui_refresh_ms = 0;
std::uint32_t last_capture_flush_ms = 0;
std::uint32_t last_screenshot_gap_ms = 0;
std::uint32_t survey_elapsed_ms = 0;
std::uint32_t survey_last_accounted_ms = 0;
SpectrumSweepState observed_spectrum_state = SpectrumSweepState::Idle;
std::uint16_t observed_spectrum_points = 0;
std::uint64_t traffic_selected_sequence = 0;
std::uint64_t packet_detail_sequence = 0;
ProtocolId node_selected_protocol = ProtocolId::Unknown;
std::uint32_t node_selected_id = 0;
bool node_selection_valid = false;
ProtocolId node_detail_protocol = ProtocolId::Unknown;
std::uint32_t node_detail_id = 0;
bool node_detail_selection_valid = false;
PcapWriteResult last_pcap_result = PcapWriteResult::NotStarted;
LilysharkCaptureWriteResult last_native_capture_result = LilysharkCaptureWriteResult::NotStarted;
ScreenshotWriteResult last_screenshot_result = ScreenshotWriteResult::StorageError;
char pcap_path[48]{};
char native_capture_path[48]{};
char screenshot_path[48]{};
char live_battery_label[16] = "BAT --";
char live_gps_label[16] = "GPS --";
char live_radio_label[16] = "RX INIT";
Preferences profile_preferences{};
bool profile_preferences_ready = false;
const char *protocol_abbreviation(ProtocolId protocol) noexcept;

bool touch_input_ready() noexcept
{
    return touch_service.status() == TouchStatus::Ready;
}
#else
static uint8_t spectrum_buffer[LV_CANVAS_BUF_SIZE(306, 145, 16, LV_DRAW_BUF_STRIDE_ALIGN)];
lilyshark::simulator::LiveTelemetry simulator_live_telemetry{};
#endif

// Defined with the channel-key store below, and declared here because Chat is
// built above it. These are the whole bridge between the key list and the
// conversations it implies, and both builds need them: the simulator's Chat
// has to behave exactly like the deck's, or rehearsing on it proves nothing.
void chat_sync_key_threads() noexcept;
/// Looks up the stored key a chat thread's fingerprint names. False when the
/// key is gone, which is the point of resolving by fingerprint rather than by
/// slot: a removed key must never be silently replaced by whichever key slid
/// into its index.
bool channel_key_for_fingerprint(const char *fingerprint, const std::uint8_t *&key,
                                 const char *&name) noexcept;

constexpr lv_coord_t kSatelliteWidth = 320;
constexpr lv_coord_t kSatelliteHeight = 204;
static bool map_using_imagery = false;
static bool map_imagery_edge = false;
#if !defined(LILYSHARK_DEVICE)
static std::array<std::uint16_t, kSatelliteWidth * kSatelliteHeight> satellite_store{};
static std::array<std::uint16_t, kSatelliteWidth * kSatelliteHeight> satellite_scratch{};
static bool satellite_ready = false;
static char satellite_cache_key[48]{};
std::uint16_t *satellite_pixel_ptr() noexcept { return satellite_store.data(); }
std::uint16_t *satellite_scratch_ptr() noexcept { return satellite_scratch.data(); }
#elif defined(ESP_PLATFORM)
static std::uint16_t *satellite_store = nullptr;
static std::uint16_t *satellite_scratch = nullptr;
static bool satellite_ready = false;
static char satellite_cache_key[48]{};
std::uint16_t *satellite_pixel_ptr() noexcept
{
    if (satellite_store == nullptr) {
        satellite_store = static_cast<std::uint16_t *>(heap_caps_malloc(
            static_cast<std::size_t>(kSatelliteWidth * kSatelliteHeight) * sizeof(std::uint16_t),
            MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT));
        if (satellite_store == nullptr) {
            satellite_store = static_cast<std::uint16_t *>(heap_caps_malloc(
                static_cast<std::size_t>(kSatelliteWidth * kSatelliteHeight) *
                    sizeof(std::uint16_t),
                MALLOC_CAP_8BIT));
        }
    }
    return satellite_store;
}
std::uint16_t *satellite_scratch_ptr() noexcept
{
    if (satellite_scratch == nullptr) {
        satellite_scratch = static_cast<std::uint16_t *>(heap_caps_malloc(
            static_cast<std::size_t>(kSatelliteWidth * kSatelliteHeight) * sizeof(std::uint16_t),
            MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT));
    }
    return satellite_scratch;
}
#endif

constexpr lv_coord_t kPlotMaxW = 312;
constexpr lv_coord_t kPlotMaxH = 52;
// Split on ESP_PLATFORM, not on LILYSHARK_DEVICE. PSRAM exists only on the
// real chip; every host build -- the simulator and the device-shell tests
// alike -- gets static buffers.
//
// The device-shell test compiles LILYSHARK_DEVICE without ESP_PLATFORM, so it
// used to fall through to the null case and take draw_plot_columns, which
// draws one LVGL object per column. A 280-pixel sparkline became 244 objects
// where the device makes about five, Home reached 346 children against a
// 96 KB LVGL heap, and the realloc of the child array returned null while
// LVGL wrote through it anyway. The test crashed on a path the firmware never
// takes, which is worse than not testing it: the failure looked like a device
// bug and was an artifact of the fixture.
#if defined(ESP_PLATFORM)
static std::uint16_t *plot_store_a = nullptr;
static std::uint16_t *plot_store_b = nullptr;
std::uint16_t *plot_pixels(int slot) noexcept
{
    std::uint16_t *&slot_ptr = slot == 0 ? plot_store_a : plot_store_b;
    if (slot_ptr == nullptr) {
        slot_ptr = static_cast<std::uint16_t *>(heap_caps_malloc(
            static_cast<std::size_t>(kPlotMaxW * kPlotMaxH) * sizeof(std::uint16_t),
            MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT));
    }
    return slot_ptr;
}
#else
static std::array<std::uint16_t, kPlotMaxW * kPlotMaxH> plot_store_a{};
static std::array<std::uint16_t, kPlotMaxW * kPlotMaxH> plot_store_b{};
std::uint16_t *plot_pixels(int slot) noexcept
{
    return slot == 0 ? plot_store_a.data() : plot_store_b.data();
}
#endif

// The static preview path is compiled for both targets even though device views
// return after drawing live data. Keep its state available to both builds while
// only the simulator mutates it.
std::size_t simulator_traffic_selection = 5;
std::uint64_t simulator_traffic_selected_sequence = 0U;
std::size_t simulator_packet_detail_selection = 5;
std::size_t simulator_node_selection = 2;
std::uint32_t simulator_node_selected_id = 0U;
bool simulator_node_selection_valid = false;
std::uint32_t simulator_node_detail_id = 0U;
bool simulator_node_detail_selection_valid = false;
std::size_t simulator_active_profile_index = 0;
std::size_t packet_detail_byte_offset = 0;
std::size_t packet_detail_tab = 0;
std::size_t events_scroll_offset = 0;
std::size_t protocols_selection = 0;
std::size_t timeline_filter_selection = 0;
TrafficFilter traffic_filter{};
std::size_t traffic_filter_selection = 0U;
bool event_detail_open = false;
std::size_t identity_selection = 0U;
bool identity_detail_open = false;
/// Accepting a node's new key takes two presses, because the first press is
/// where a person finds out what they are agreeing to.
bool identity_accept_armed = false;
bool simulator_spectrum_scanning = false;
bool simulator_survey_running = false;
#if !defined(LILYSHARK_DEVICE)
std::uint32_t simulator_spectrum_started_ms = 0U;
std::uint16_t simulator_spectrum_partial_points = 0U;
bool simulator_spectrum_cancelled = false;
simulator::TrafficSample simulator_packet_detail_sample{};
bool simulator_packet_detail_sample_valid = false;
#endif

} // namespace
