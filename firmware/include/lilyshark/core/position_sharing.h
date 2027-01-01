#pragma once

// What position, if any, this deck is allowed to put on the air, and when.
//
// The rule is one sentence: nothing, unless the operator turned SHARE
// POSITION on, and then only a plausible fix, coarsened the way stock
// Meshtastic coarsens a position on a public channel, no more often than
// stock sends one. Every transmit path that could carry a location -- the
// Meshtastic position beacon, an explicit "send position" command, the
// MeshCore advert's location field -- asks this module, so the rule cannot be
// kept in one place and forgotten in another.
//
// Pure functions over plain values: no clock, no radio, no settings store.
// The firmware hands in what it knows; the host tests hand in fixtures.

#include <cstdint>

namespace lilyshark {

/// Stock Meshtastic's default position interval (default_broadcast_interval_secs,
/// one hour for a non-router role in firmware 2.7 and 2.8). The deck never
/// sends a position more often than this on its own.
inline constexpr std::uint32_t kPositionBeaconIntervalMs = 60U * 60U * 1000U;

/// Stock 2.8's floor for a node whose position has not left its precision
/// cell since the last send (default_position_stationary_broadcast_secs).
/// A deck sitting on a desk re-announces the same cell four times a day.
inline constexpr std::uint32_t kPositionStationaryBeaconMs = 6U * 60U * 60U * 1000U;

enum class SharedPositionSource : std::uint8_t {
    /// Nothing to send: sharing is off, or there is no plausible fix.
    None = 0,
    /// The deck's own GPS receiver.
    DeckGps,
    /// A paired phone's position, used only while the deck has no fix. Held to
    /// exactly the same opt-in and precision as the deck's own.
    Phone,
};

/// What the firmware knows at the moment it might transmit.
struct PositionSharingInputs {
    /// The persisted SHARE POSITION setting. Off by default.
    bool share_enabled = false;
    /// A fresh fix from the deck's receiver (GpsState::Fix and position_valid).
    bool gps_fix = false;
    double gps_latitude_degrees = 0.0;
    double gps_longitude_degrees = 0.0;
    /// A phone position received over Bluetooth and not yet stale.
    bool phone_fix = false;
    double phone_latitude_degrees = 0.0;
    double phone_longitude_degrees = 0.0;
};

/// The one position that may go out, or source None.
struct SharedPosition {
    SharedPositionSource source = SharedPositionSource::None;
    /// The fix as measured. The encoder coarsens it; these are what it gets.
    double latitude_degrees = 0.0;
    double longitude_degrees = 0.0;
    /// Meshtastic position_precision for this send. Zero whenever source is
    /// None, and zero makes the encoder refuse to build a position at all.
    std::uint32_t precision_bits = 0;
    /// The cell centre that will actually be on the air, in 1e-7 degree.
    /// Identical to what encodeMeshtasticFrame writes for the same inputs.
    std::int32_t wire_latitude_i = 0;
    std::int32_t wire_longitude_i = 0;
};

/// The position this deck may share right now. Source None when sharing is
/// off, when neither the GPS nor a phone offers a plausible fix (NaN, out of
/// range, or exactly 0,0 are all refused), and never anything finer than
/// kMeshtasticSharedPositionPrecision.
[[nodiscard]] SharedPosition selectSharedPosition(const PositionSharingInputs &inputs) noexcept;

/// Pacing state for the automatic position beacon. Survives the setting being
/// turned off and on again, so toggling it cannot become a transmit button.
struct PositionBeaconState {
    bool sent = false;
    std::uint32_t last_sent_ms = 0;
    std::int32_t last_wire_latitude_i = 0;
    std::int32_t last_wire_longitude_i = 0;
};

/// True when the automatic beacon should send `position` at `now_ms`: there
/// is something to send, and either nothing has been sent since boot or the
/// stock interval has passed -- one hour when the cell has changed, six when
/// it has not.
[[nodiscard]] bool positionBeaconDue(const PositionBeaconState &state,
                                     const SharedPosition &position,
                                     std::uint32_t now_ms) noexcept;

/// Record a send (or a paced attempt) of `position` at `now_ms`. A position
/// with source None is ignored, so a refused send never resets the clock.
void notePositionBeaconSent(PositionBeaconState &state, const SharedPosition &position,
                            std::uint32_t now_ms) noexcept;

/// MeshCore adverts carry 1e-6 degree; Meshtastic carries 1e-7. Rounds half
/// away from zero, so the cell centre moves by at most half a micro-degree.
[[nodiscard]] std::int32_t meshtasticFixedToMeshCoreMicros(std::int32_t value_e7) noexcept;

} // namespace lilyshark
