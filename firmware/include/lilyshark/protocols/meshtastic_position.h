#pragma once

// Position precision, the way stock Meshtastic does it.
//
// Meshtastic never makes a position less precise by rounding degrees. It keeps
// the top N bits of the 32-bit latitude_i / longitude_i (units of 1e-7
// degree), zeroes the rest, then adds half a cell so the point sits in the
// MIDDLE of the cell rather than on its south-west corner, and it writes N
// into Position.precision_bits (field 23) so a receiver can draw the cell.
// From meshtastic/firmware src/mesh/PositionPrecision.cpp, identical in
// v2.7.26 and v2.8.1:
//
//     uint32_t truncated = coordinateBits & (UINT32_MAX << (32 - precision));
//     truncated += (1UL << (31 - precision));
//     ...
//     position.precision_bits = effectivePrecision;   // min(precision, 32)
//
// Precision 0 means "share nothing", and stock refuses to build the packet.
// Precision 32 is exact. Stock 2.7 put 13 on the primary channel by default;
// 2.8 made sharing opt-in (precision 0 on a fresh channel) and caps any
// channel whose key is public at 15. This deck matches the stricter of each:
// it sends nothing until the operator turns sharing on, and then sends 13.
//
// Header-only and constexpr so the known values can be pinned with
// static_assert, and so the encoder needs no extra translation unit.

#include <cstdint>

namespace lilyshark {

/// Precision that means "exact": the coordinate is sent unchanged.
inline constexpr std::uint32_t kMeshtasticFullPositionPrecision = 32U;

/// The most precision stock firmware 2.8 lets a position carry on a channel
/// whose key is publicly known (MAX_POSITION_PRECISION_PUBLIC_KEY).
inline constexpr std::uint32_t kMeshtasticPublicKeyMaxPositionPrecision = 15U;

/// What this deck sends, on every channel: the precision stock 2.7 used on
/// the primary channel by default. A cell is 2^19 x 1e-7 degree = 0.0524
/// degree, about 5.8 km north to south (narrower east to west away from the
/// equator), so the sent point can be up to about 2.9 km from the deck.
inline constexpr std::uint32_t kMeshtasticSharedPositionPrecision = 13U;

static_assert(kMeshtasticSharedPositionPrecision > 0U &&
                  kMeshtasticSharedPositionPrecision <= kMeshtasticPublicKeyMaxPositionPrecision,
              "the deck must never send more precision than stock allows on a public key");

/// Meshtastic's truncateCoordinate, bit for bit. Precision 0 or >= 32 returns
/// the coordinate unchanged, as stock does; callers that mean "share nothing"
/// must check for 0 themselves, as stock's allocPositionPacket does.
constexpr std::int32_t meshtasticTruncateCoordinate(std::int32_t coordinate,
                                                    std::uint32_t precision) noexcept
{
    if (precision == 0U || precision >= 32U) return coordinate;
    const std::uint32_t bits = static_cast<std::uint32_t>(coordinate);
    std::uint32_t truncated = bits & (0xffffffffU << (32U - precision));
    // The middle of the cell, not its low edge. 31 - precision is at most 30,
    // so the shift stays inside 32 bits.
    truncated += (1U << (31U - precision));
    return static_cast<std::int32_t>(truncated);
}

/// The precision_bits value stock writes: the requested precision, capped at
/// 32. Zero stays zero, and a zero means no position is sent at all.
constexpr std::uint32_t meshtasticEffectivePrecision(std::uint32_t precision) noexcept
{
    return precision > kMeshtasticFullPositionPrecision ? kMeshtasticFullPositionPrecision
                                                        : precision;
}

/// Degrees to Meshtastic's 1e-7 integer, refusing anything that is not a
/// number inside +/- `limit`. Truncates toward zero, as stock's GPS
/// conversion does. NaN is caught by the self-comparison, because a cast of
/// NaN to an integer is undefined behaviour.
constexpr bool meshtasticDegreesToFixed(double degrees, double limit,
                                        std::int32_t &out) noexcept
{
    if (degrees != degrees) return false;
    if (degrees < -limit || degrees > limit) return false;
    out = static_cast<std::int32_t>(degrees * 1e7);
    return true;
}

/// A pair stock firmware would send: inside the globe, and not the exact 0,0
/// an unset or confused receiver reports ("Skip position send: lat/lon zero"
/// in PositionModule::allocPositionPacket).
constexpr bool meshtasticPositionPlausible(std::int32_t latitude_i,
                                           std::int32_t longitude_i) noexcept
{
    if (latitude_i == 0 && longitude_i == 0) return false;
    return latitude_i >= -900000000 && latitude_i <= 900000000 &&
           longitude_i >= -1800000000 && longitude_i <= 1800000000;
}

/// Degrees in, plausibility checked, one call. False for NaN, out-of-range
/// and 0,0 alike; `latitude_i` and `longitude_i` are untouched on failure.
constexpr bool meshtasticPositionFromDegrees(double latitude_degrees, double longitude_degrees,
                                             std::int32_t &latitude_i,
                                             std::int32_t &longitude_i) noexcept
{
    std::int32_t lat = 0;
    std::int32_t lon = 0;
    if (!meshtasticDegreesToFixed(latitude_degrees, 90.0, lat) ||
        !meshtasticDegreesToFixed(longitude_degrees, 180.0, lon) ||
        !meshtasticPositionPlausible(lat, lon)) {
        return false;
    }
    latitude_i = lat;
    longitude_i = lon;
    return true;
}

// Stock's own test vectors (meshtastic/firmware
// test/test_position_precision/test_main.cpp): 0x12345678 and 0x22345678 at
// 16 bits become 0x12348000 and 0x22348000, and 32 bits leaves them alone.
static_assert(meshtasticTruncateCoordinate(0x12345678, 16U) == 0x12348000,
              "stock vector: latitude at 16 bits");
static_assert(meshtasticTruncateCoordinate(0x22345678, 16U) == 0x22348000,
              "stock vector: longitude at 16 bits");
static_assert(meshtasticTruncateCoordinate(0x12345678, 32U) == 0x12345678,
              "stock vector: 32 bits is exact");

} // namespace lilyshark
