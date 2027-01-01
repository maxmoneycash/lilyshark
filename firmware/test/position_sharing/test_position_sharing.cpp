// Quiet by default: what position this deck may put on the air, how coarse it
// is, and how often.
//
// Three claims are pinned here, each against something other than our own
// code:
//
//   * The precision math is stock Meshtastic's, bit for bit. Stock's own test
//     vectors (test/test_position_precision in meshtastic/firmware) are
//     checked, and every precision from 1 to 31 is compared with a verbatim
//     copy of stock's truncateCoordinate over a spread of coordinates.
//   * The bytes on the air are the protobuf stock would write: decrypted under
//     the default key and compared byte for byte, precision_bits included.
//   * Nothing goes out without the opt-in, nothing implausible goes out at
//     all, and a paired phone's position is held to the same rule.
//
// Every coordinate is synthetic. None of them is anybody's location.

#include "lilyshark/core/position_sharing.h"
#include "lilyshark/crypto/aes128.h"
#include "lilyshark/protocols/meshtastic_encode.h"
#include "lilyshark/protocols/meshtastic_payload.h"
#include "lilyshark/protocols/meshtastic_position.h"

#include <cassert>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <initializer_list>
#include <limits>

using namespace lilyshark;

namespace {

/// meshtastic/firmware src/mesh/PositionPrecision.cpp truncateCoordinate,
/// copied as written there (UINT32_MAX, 1UL and all) so a transcription slip
/// in our constexpr version cannot hide behind a test written the same way.
std::int32_t stockTruncateCoordinate(std::int32_t coordinate, std::uint32_t precision)
{
    if (precision == 0 || precision >= 32)
        return coordinate;

    uint32_t coordinateBits = static_cast<uint32_t>(coordinate);
    uint32_t truncated = coordinateBits & (UINT32_MAX << (32 - precision));

    // Use the middle of the possible location, not the low edge of the bucket.
    truncated += (1UL << (31 - precision));

    return static_cast<int32_t>(truncated);
}

void testStockVectors()
{
    // test_applyPositionPrecision_clampsLatLonAndSetsPrecisionBits
    assert(meshtasticTruncateCoordinate(0x12345678, 16U) == 0x12348000);
    assert(meshtasticTruncateCoordinate(0x22345678, 16U) == 0x22348000);
    // test_applyPositionPrecision_fullPrecisionKeepsLatLon
    assert(meshtasticTruncateCoordinate(0x12345678, 32U) == 0x12345678);
    assert(meshtasticEffectivePrecision(32U) == 32U);
    // Above 32 is clamped to 32, as applyPositionPrecision does.
    assert(meshtasticEffectivePrecision(40U) == 32U);
    // Zero is "share nothing", never "exact".
    assert(meshtasticEffectivePrecision(0U) == 0U);
}

void testThirteenBitCellCentres()
{
    // Worked by hand: keep the top 13 bits (mask 0xfff80000), add half a
    // cell (1 << 18 = 0x40000).
    assert(meshtasticTruncateCoordinate(0x12345678, 13U) == 0x12340000);
    assert(meshtasticTruncateCoordinate(0x22345678, 13U) == 0x22340000);
    // 12.3456789 degrees -> 12.3469824, the centre of [12.3207680, 12.3731968).
    assert(meshtasticTruncateCoordinate(123456789, 13U) == 123469824);
    // Negative coordinates truncate toward minus infinity in two's
    // complement, then centre: -98.7654321 -> -98.7496448.
    assert(meshtasticTruncateCoordinate(-987654321, 13U) == -987496448);
    // Either side of zero lands in a different cell, each centred.
    assert(meshtasticTruncateCoordinate(1, 13U) == 262144);
    assert(meshtasticTruncateCoordinate(-1, 13U) == -262144);
    // A cell is 2^19 units = 0.0524288 degree, about 5.84 km of latitude.
    constexpr std::int32_t kCell = 1 << 19;
    for (std::int32_t base = -900000000; base <= 900000000; base += 37000001) {
        const std::int32_t centre = meshtasticTruncateCoordinate(base, 13U);
        // Inside the cell the input was in, at its middle...
        const std::int64_t low =
            static_cast<std::int64_t>(centre) - static_cast<std::int64_t>(kCell / 2);
        assert(static_cast<std::int64_t>(base) >= low);
        assert(static_cast<std::int64_t>(base) < low + kCell);
        // ...and a second pass changes nothing, so jitter inside a cell can
        // never walk the sent point around.
        assert(meshtasticTruncateCoordinate(centre, 13U) == centre);
    }
}

void testMatchesStockAtEveryPrecision()
{
    const std::int32_t samples[] = {
        0, 1, -1, 2, -2, 123456789, -123456789, 987654321, -987654321,
        0x12345678, 0x22345678, 900000000, -900000000, 1800000000, -1800000000,
        std::numeric_limits<std::int32_t>::max(), std::numeric_limits<std::int32_t>::min(),
        0x7fffffff - 0x40000, static_cast<std::int32_t>(0x80000000U + 0x40000U),
    };
    for (std::uint32_t precision = 0; precision <= 33U; ++precision) {
        for (const std::int32_t sample : samples) {
            assert(meshtasticTruncateCoordinate(sample, precision) ==
                   stockTruncateCoordinate(sample, precision));
        }
    }
}

void testPlausibility()
{
    std::int32_t lat = 7;
    std::int32_t lon = 7;
    assert(!meshtasticPositionFromDegrees(0.0, 0.0, lat, lon));
    assert(lat == 7 && lon == 7);  // untouched on failure
    // Below 1e-7 degree both ways is still the 0,0 a receiver reports when it
    // knows nothing.
    assert(!meshtasticPositionFromDegrees(0.00000001, -0.00000001, lat, lon));
    const double nan = std::numeric_limits<double>::quiet_NaN();
    const double inf = std::numeric_limits<double>::infinity();
    assert(!meshtasticPositionFromDegrees(nan, 10.0, lat, lon));
    assert(!meshtasticPositionFromDegrees(10.0, nan, lat, lon));
    assert(!meshtasticPositionFromDegrees(inf, 10.0, lat, lon));
    assert(!meshtasticPositionFromDegrees(10.0, -inf, lat, lon));
    assert(!meshtasticPositionFromDegrees(90.0001, 10.0, lat, lon));
    assert(!meshtasticPositionFromDegrees(10.0, -180.0001, lat, lon));
    // A real place on one axis and zero on the other is a real place: the
    // equator and the prime meridian both exist.
    assert(meshtasticPositionFromDegrees(0.0, 12.5, lat, lon));
    assert(lat == 0 && lon == 125000000);
    assert(meshtasticPositionFromDegrees(-33.25, 0.0, lat, lon));
    assert(lat == -332500000 && lon == 0);
    assert(meshtasticPositionFromDegrees(12.3456789, -98.7654321, lat, lon));
    assert(lat == 123456789 && lon == -987654321);
}

// --- what goes on the air -------------------------------------------------

constexpr std::uint32_t kFrom = 0x0a0b0c0dU;
constexpr std::uint32_t kPacketId = 0x00112233U;

MeshtasticEncodeRequest positionRequest(double lat, double lon, std::uint32_t precision)
{
    MeshtasticEncodeRequest request{};
    request.from_node = kFrom;
    request.packet_id = kPacketId;
    request.port = MeshtasticPort::Position;
    request.latitude_degrees = lat;
    request.longitude_degrees = lon;
    request.position_precision_bits = precision;
    return request;
}

/// The Data plaintext of a default-key frame, decrypted the way a stock
/// receiver does it.
std::size_t decryptDefaultKey(const std::uint8_t *frame, std::size_t length,
                              std::uint8_t *plain)
{
    assert(length > 16U);
    std::uint8_t nonce[crypto::kAesBlockSize]{};
    nonce[0] = static_cast<std::uint8_t>(kPacketId);
    nonce[1] = static_cast<std::uint8_t>(kPacketId >> 8U);
    nonce[2] = static_cast<std::uint8_t>(kPacketId >> 16U);
    nonce[3] = static_cast<std::uint8_t>(kPacketId >> 24U);
    nonce[8] = static_cast<std::uint8_t>(kFrom);
    nonce[9] = static_cast<std::uint8_t>(kFrom >> 8U);
    nonce[10] = static_cast<std::uint8_t>(kFrom >> 16U);
    nonce[11] = static_cast<std::uint8_t>(kFrom >> 24U);
    crypto::aesCtrXcrypt(kMeshtasticDefaultPsk, nonce, frame + 16, length - 16U, plain);
    return length - 16U;
}

void putLe32(std::uint8_t *out, std::int32_t value)
{
    const std::uint32_t bits = static_cast<std::uint32_t>(value);
    out[0] = static_cast<std::uint8_t>(bits);
    out[1] = static_cast<std::uint8_t>(bits >> 8U);
    out[2] = static_cast<std::uint8_t>(bits >> 16U);
    out[3] = static_cast<std::uint8_t>(bits >> 24U);
}

void testEncoderWritesStockProtobufAtThirteenBits()
{
    std::uint8_t frame[128]{};
    const std::size_t n = encodeMeshtasticFrame(
        positionRequest(12.3456789, -98.7654321, kMeshtasticSharedPositionPrecision), frame,
        sizeof(frame));
    assert(n == 16U + 17U);
    std::uint8_t plain[64]{};
    const std::size_t plain_length = decryptDefaultKey(frame, n, plain);

    // Data { portnum: POSITION_APP (3), payload: Position {
    //   latitude_i: sfixed32 = 123469824, longitude_i: sfixed32 = -987496448,
    //   precision_bits: 13 } }
    std::uint8_t expected[17] = {
        0x08, 0x03,              // Data.portnum = 3
        0x12, 0x0d,              // Data.payload, 13 bytes
        0x0d, 0, 0, 0, 0,        // Position.latitude_i (field 1, fixed32)
        0x15, 0, 0, 0, 0,        // Position.longitude_i (field 2, fixed32)
        0xb8, 0x01, 0x0d,        // Position.precision_bits (field 23, varint) = 13
    };
    putLe32(expected + 5, 123469824);
    putLe32(expected + 10, -987496448);
    assert(plain_length == sizeof(expected));
    assert(std::memcmp(plain, expected, sizeof(expected)) == 0);

    // And our own reader agrees, so the analyzer shows what went out.
    MeshtasticPayload payload{};
    assert(readMeshtasticPayload(frame + 16, n - 16U, kFrom, kPacketId, payload));
    assert(payload.has_position);
    assert(payload.has_precision_bits && payload.precision_bits == 13U);
    assert(payload.latitude_degrees == static_cast<double>(123469824) * 1e-7);
    assert(payload.longitude_degrees == static_cast<double>(-987496448) * 1e-7);
}

void testEncoderRefusesWhatStockRefuses()
{
    std::uint8_t frame[128]{};
    // Precision 0 -- including a request that never set it -- sends nothing.
    assert(encodeMeshtasticFrame(positionRequest(12.5, -98.5, 0U), frame, sizeof(frame)) == 0U);
    MeshtasticEncodeRequest unset = positionRequest(12.5, -98.5, 0U);
    unset.position_precision_bits = MeshtasticEncodeRequest{}.position_precision_bits;
    assert(encodeMeshtasticFrame(unset, frame, sizeof(frame)) == 0U);
    // 0,0 is never sent, at any precision.
    for (std::uint32_t precision = 1U; precision <= 32U; ++precision) {
        assert(encodeMeshtasticFrame(positionRequest(0.0, 0.0, precision), frame,
                                     sizeof(frame)) == 0U);
    }
    // Nor anything that is not a place.
    const double nan = std::numeric_limits<double>::quiet_NaN();
    assert(encodeMeshtasticFrame(positionRequest(nan, 10.0, 13U), frame, sizeof(frame)) == 0U);
    assert(encodeMeshtasticFrame(positionRequest(10.0, nan, 13U), frame, sizeof(frame)) == 0U);
    assert(encodeMeshtasticFrame(positionRequest(91.0, 10.0, 13U), frame, sizeof(frame)) == 0U);
    assert(encodeMeshtasticFrame(positionRequest(10.0, 181.0, 13U), frame, sizeof(frame)) == 0U);
}

void testEncoderFullPrecisionIsExplicit()
{
    // 32, or anything above it, is exact and says so on the wire.
    for (const std::uint32_t precision : {32U, 40U}) {
        std::uint8_t frame[128]{};
        const std::size_t n = encodeMeshtasticFrame(
            positionRequest(12.3456789, -98.7654321, precision), frame, sizeof(frame));
        assert(n > 16U);
        MeshtasticPayload payload{};
        assert(readMeshtasticPayload(frame + 16, n - 16U, kFrom, kPacketId, payload));
        assert(payload.has_precision_bits && payload.precision_bits == 32U);
        assert(payload.latitude_degrees == static_cast<double>(123456789) * 1e-7);
        assert(payload.longitude_degrees == static_cast<double>(-987654321) * 1e-7);
    }
}

// --- the opt-in, and which fix --------------------------------------------

PositionSharingInputs bothFixes()
{
    PositionSharingInputs inputs{};
    inputs.gps_fix = true;
    inputs.gps_latitude_degrees = 12.3456789;
    inputs.gps_longitude_degrees = -98.7654321;
    inputs.phone_fix = true;
    inputs.phone_latitude_degrees = -33.25;
    inputs.phone_longitude_degrees = 151.125;
    return inputs;
}

void testDefaultIsOff()
{
    // Nothing configured: nothing shared.
    assert(selectSharedPosition(PositionSharingInputs{}).source == SharedPositionSource::None);
    // A GPS fix and a phone fix do not change that while sharing is off.
    const SharedPosition off = selectSharedPosition(bothFixes());
    assert(off.source == SharedPositionSource::None);
    assert(off.precision_bits == 0U);
    // And precision 0 is exactly what makes the encoder refuse: a caller
    // that copied an off result into a request could not send it.
    MeshtasticEncodeRequest request = positionRequest(off.latitude_degrees,
                                                      off.longitude_degrees,
                                                      off.precision_bits);
    std::uint8_t frame[128]{};
    assert(encodeMeshtasticFrame(request, frame, sizeof(frame)) == 0U);
}

void testDeckGpsWinsAtThirteenBits()
{
    PositionSharingInputs inputs = bothFixes();
    inputs.share_enabled = true;
    const SharedPosition shared = selectSharedPosition(inputs);
    assert(shared.source == SharedPositionSource::DeckGps);
    assert(shared.precision_bits == 13U);
    assert(shared.wire_latitude_i == 123469824);
    assert(shared.wire_longitude_i == -987496448);
    // The wire values are exactly what the encoder will put on the air.
    std::uint8_t frame[128]{};
    const std::size_t n = encodeMeshtasticFrame(
        positionRequest(shared.latitude_degrees, shared.longitude_degrees,
                        shared.precision_bits),
        frame, sizeof(frame));
    MeshtasticPayload payload{};
    assert(n > 16U && readMeshtasticPayload(frame + 16, n - 16U, kFrom, kPacketId, payload));
    assert(payload.latitude_degrees == static_cast<double>(shared.wire_latitude_i) * 1e-7);
    assert(payload.longitude_degrees == static_cast<double>(shared.wire_longitude_i) * 1e-7);
}

void testPhoneFallbackIsGatedAndCoarsened()
{
    PositionSharingInputs inputs = bothFixes();
    inputs.gps_fix = false;
    // Off: the phone's position is not used, however fresh.
    assert(selectSharedPosition(inputs).source == SharedPositionSource::None);
    // On: used, at the same precision as the deck's own fix.
    inputs.share_enabled = true;
    const SharedPosition phone = selectSharedPosition(inputs);
    assert(phone.source == SharedPositionSource::Phone);
    assert(phone.precision_bits == kMeshtasticSharedPositionPrecision);
    std::int32_t lat = 0;
    std::int32_t lon = 0;
    assert(meshtasticPositionFromDegrees(-33.25, 151.125, lat, lon));
    assert(phone.wire_latitude_i == meshtasticTruncateCoordinate(lat, 13U));
    assert(phone.wire_longitude_i == meshtasticTruncateCoordinate(lon, 13U));
    // A stale phone fix is no fix.
    inputs.phone_fix = false;
    assert(selectSharedPosition(inputs).source == SharedPositionSource::None);
    // A phone reporting 0,0 -- what the app sends with location off -- is
    // never forwarded.
    inputs.phone_fix = true;
    inputs.phone_latitude_degrees = 0.0;
    inputs.phone_longitude_degrees = 0.0;
    assert(selectSharedPosition(inputs).source == SharedPositionSource::None);
}

void testImplausibleGpsIsNeverSent()
{
    PositionSharingInputs inputs = bothFixes();
    inputs.share_enabled = true;
    // A receiver claiming a fix at 0,0 falls through to the phone...
    inputs.gps_latitude_degrees = 0.0;
    inputs.gps_longitude_degrees = 0.0;
    assert(selectSharedPosition(inputs).source == SharedPositionSource::Phone);
    // ...and with no phone, nothing is sent.
    inputs.phone_fix = false;
    assert(selectSharedPosition(inputs).source == SharedPositionSource::None);
    inputs.gps_latitude_degrees = std::numeric_limits<double>::quiet_NaN();
    inputs.gps_longitude_degrees = 10.0;
    assert(selectSharedPosition(inputs).source == SharedPositionSource::None);
}

// --- how often ------------------------------------------------------------

SharedPosition sharedAt(double lat, double lon)
{
    PositionSharingInputs inputs{};
    inputs.share_enabled = true;
    inputs.gps_fix = true;
    inputs.gps_latitude_degrees = lat;
    inputs.gps_longitude_degrees = lon;
    const SharedPosition shared = selectSharedPosition(inputs);
    assert(shared.source == SharedPositionSource::DeckGps);
    return shared;
}

void testBeaconIsNeverMoreFrequentThanStock()
{
    static_assert(kPositionBeaconIntervalMs == 3600000U, "stock default interval, 1 h");
    static_assert(kPositionStationaryBeaconMs == 21600000U, "stock stationary floor, 6 h");

    PositionBeaconState state{};
    const std::uint32_t start = 5000U;
    // Nothing to send is never due.
    assert(!positionBeaconDue(state, SharedPosition{}, start));
    // The first fix goes out at once.
    const SharedPosition here = sharedAt(12.3456789, -98.7654321);
    assert(positionBeaconDue(state, here, start));
    notePositionBeaconSent(state, here, start);

    // Still in the same cell (a few metres of jitter): six hours.
    const SharedPosition jitter = sharedAt(12.3456999, -98.7654111);
    assert(jitter.wire_latitude_i == here.wire_latitude_i &&
           jitter.wire_longitude_i == here.wire_longitude_i);
    assert(!positionBeaconDue(state, jitter, start + kPositionBeaconIntervalMs));
    assert(!positionBeaconDue(state, jitter, start + kPositionStationaryBeaconMs - 1U));
    assert(positionBeaconDue(state, jitter, start + kPositionStationaryBeaconMs));

    // Moved into another cell: one hour, never sooner.
    const SharedPosition elsewhere = sharedAt(12.5, -98.5);
    assert(elsewhere.wire_latitude_i != here.wire_latitude_i);
    assert(!positionBeaconDue(state, elsewhere, start + 60000U));
    assert(!positionBeaconDue(state, elsewhere, start + kPositionBeaconIntervalMs - 1U));
    assert(positionBeaconDue(state, elsewhere, start + kPositionBeaconIntervalMs));

    // Turning sharing off and on again does not reset the clock, so the
    // setting cannot be used as a transmit button.
    notePositionBeaconSent(state, SharedPosition{}, start + 10U);
    assert(state.last_sent_ms == start);
    assert(!positionBeaconDue(state, here, start + 10U));

    // millis() wraps after 49.7 days; the interval survives it.
    PositionBeaconState wrapped{};
    notePositionBeaconSent(wrapped, here, 0xffffff00U);
    assert(!positionBeaconDue(wrapped, elsewhere, 0x00000100U));
    assert(positionBeaconDue(wrapped, elsewhere, 0xffffff00U + kPositionBeaconIntervalMs));
}

void testMeshCoreMicrosRounding()
{
    assert(meshtasticFixedToMeshCoreMicros(123469824) == 12346982);
    assert(meshtasticFixedToMeshCoreMicros(123469825) == 12346983);
    assert(meshtasticFixedToMeshCoreMicros(-987496448) == -98749645);
    assert(meshtasticFixedToMeshCoreMicros(-987496445) == -98749645);
    assert(meshtasticFixedToMeshCoreMicros(0) == 0);
    assert(meshtasticFixedToMeshCoreMicros(std::numeric_limits<std::int32_t>::max()) ==
           214748365);
    assert(meshtasticFixedToMeshCoreMicros(std::numeric_limits<std::int32_t>::min()) ==
           -214748365);
}

} // namespace

int main()
{
    testStockVectors();
    testThirteenBitCellCentres();
    testMatchesStockAtEveryPrecision();
    testPlausibility();
    testEncoderWritesStockProtobufAtThirteenBits();
    testEncoderRefusesWhatStockRefuses();
    testEncoderFullPrecisionIsExplicit();
    testDefaultIsOff();
    testDeckGpsWinsAtThirteenBits();
    testPhoneFallbackIsGatedAndCoarsened();
    testImplausibleGpsIsNeverSent();
    testBeaconIsNeverMoreFrequentThanStock();
    testMeshCoreMicrosRounding();
    std::puts("position sharing tests passed");
    return 0;
}
