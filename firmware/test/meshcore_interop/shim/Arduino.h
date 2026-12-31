// The little of Arduino that MeshCore's protocol code touches.
#pragma once
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
using std::isnan;
#define PROGMEM
#define F(text) text
#define pgm_read_byte(address) (*reinterpret_cast<const uint8_t *>(address))
#define pgm_read_dword(address) (*reinterpret_cast<const uint32_t *>(address))
#define pgm_read_qword(address) (*reinterpret_cast<const uint64_t *>(address))
unsigned long millis();
unsigned long micros();
inline char *ltoa(long value, char *out, int) { std::sprintf(out, "%ld", value); return out; }
#include "Stream.h"
