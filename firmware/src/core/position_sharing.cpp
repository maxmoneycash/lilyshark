#include "lilyshark/core/position_sharing.h"

#include "lilyshark/protocols/meshtastic_position.h"

namespace lilyshark {
namespace {

bool fill(SharedPositionSource source, double latitude_degrees, double longitude_degrees,
          SharedPosition &out) noexcept
{
    std::int32_t latitude_i = 0;
    std::int32_t longitude_i = 0;
    if (!meshtasticPositionFromDegrees(latitude_degrees, longitude_degrees, latitude_i,
                                       longitude_i)) {
        return false;
    }
    out.source = source;
    out.latitude_degrees = latitude_degrees;
    out.longitude_degrees = longitude_degrees;
    out.precision_bits = kMeshtasticSharedPositionPrecision;
    out.wire_latitude_i = meshtasticTruncateCoordinate(latitude_i, out.precision_bits);
    out.wire_longitude_i = meshtasticTruncateCoordinate(longitude_i, out.precision_bits);
    return true;
}

} // namespace

SharedPosition selectSharedPosition(const PositionSharingInputs &inputs) noexcept
{
    SharedPosition shared{};
    if (!inputs.share_enabled) return shared;
    // The deck's own receiver is the better evidence about where the DECK
    // is; a phone left on a desk while the deck walks away would otherwise
    // place the desk. The phone is the fallback, never the override -- and a
    // GPS fix that fails the plausibility check falls through to it rather
    // than being sent.
    if (inputs.gps_fix &&
        fill(SharedPositionSource::DeckGps, inputs.gps_latitude_degrees,
             inputs.gps_longitude_degrees, shared)) {
        return shared;
    }
    if (inputs.phone_fix &&
        fill(SharedPositionSource::Phone, inputs.phone_latitude_degrees,
             inputs.phone_longitude_degrees, shared)) {
        return shared;
    }
    return SharedPosition{};
}

bool positionBeaconDue(const PositionBeaconState &state, const SharedPosition &position,
                       std::uint32_t now_ms) noexcept
{
    if (position.source == SharedPositionSource::None || position.precision_bits == 0U) {
        return false;
    }
    if (!state.sent) return true;
    const bool same_cell = position.wire_latitude_i == state.last_wire_latitude_i &&
                           position.wire_longitude_i == state.last_wire_longitude_i;
    const std::uint32_t interval = same_cell ? kPositionStationaryBeaconMs
                                             : kPositionBeaconIntervalMs;
    return static_cast<std::uint32_t>(now_ms - state.last_sent_ms) >= interval;
}

void notePositionBeaconSent(PositionBeaconState &state, const SharedPosition &position,
                            std::uint32_t now_ms) noexcept
{
    if (position.source == SharedPositionSource::None) return;
    state.sent = true;
    state.last_sent_ms = now_ms;
    state.last_wire_latitude_i = position.wire_latitude_i;
    state.last_wire_longitude_i = position.wire_longitude_i;
}

std::int32_t meshtasticFixedToMeshCoreMicros(std::int32_t value_e7) noexcept
{
    // In 64 bits so the +/-5 cannot overflow at the ends of the range.
    const std::int64_t value = value_e7;
    return static_cast<std::int32_t>(value >= 0 ? (value + 5) / 10 : (value - 5) / 10);
}

} // namespace lilyshark
