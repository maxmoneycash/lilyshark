#pragma once

// TinyGPS++, as far as TDeckHardwareStatus uses it, answered from
// device_shell_fake::state() instead of from NMEA bytes.
//
// Without this header the device shell compiled the GPS path out entirely
// (LILYSHARK_HAS_TINYGPSPLUS 0), so no test could give the real setup() and
// loop() a fix -- and the one case that puts a position on the air, SHARE
// POSITION on with a fix, could not be exercised end to end. The fake keeps
// the parser's contract and nothing more: a receiver that is attached passes
// one more checksum per second of fake time, so the deck sees it talking and
// never walks the baud rates; a fix is fresh for as long as the test says it
// is there.

#include "device_shell_fake.h"

#include <cstdint>

class TinyGPSLocation {
  public:
    bool isValid() const noexcept
    {
        const auto &state = device_shell_fake::state();
        return state.gps_receiver_attached && state.gps_fix;
    }
    std::uint32_t age() const noexcept { return 0U; }
    double lat() const noexcept { return device_shell_fake::state().gps_latitude_degrees; }
    double lng() const noexcept { return device_shell_fake::state().gps_longitude_degrees; }
};

class TinyGPSAltitude {
  public:
    bool isValid() const noexcept { return false; }
    double meters() const noexcept { return 0.0; }
};

class TinyGPSInteger {
  public:
    bool isValid() const noexcept { return TinyGPSLocation{}.isValid(); }
    std::uint32_t value() const noexcept { return isValid() ? 7U : 0U; }
};

class TinyGPSHDOP {
  public:
    bool isValid() const noexcept { return false; }
    double hdop() const noexcept { return 0.0; }
};

class TinyGPSPlus {
  public:
    bool encode(char) noexcept { return false; }

    std::uint32_t passedChecksum() const noexcept
    {
        const auto &state = device_shell_fake::state();
        if(!state.gps_receiver_attached) return 0U;
        return static_cast<std::uint32_t>(state.now_us / 1000000ULL) + 1U;
    }

    TinyGPSLocation location{};
    TinyGPSAltitude altitude{};
    TinyGPSInteger satellites{};
    TinyGPSHDOP hdop{};
};
