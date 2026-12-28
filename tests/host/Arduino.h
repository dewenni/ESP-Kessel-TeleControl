#pragma once

// Host-only substitutes for the ESP clock and hardware ID.
#include <cstdint>
#include <cstring>
#include <string>

using boolean = bool;
using String = std::string;
inline uint32_t tick = 0;
inline uint32_t millis() { return tick; }
inline struct {
  uint64_t getEfuseMac() const { return 0x112233445566; }
} ESP;
