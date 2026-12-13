#pragma once

#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <optional>

namespace minix {

constexpr std::int64_t kPriceScale = 10000;  // 1 price unit = 0.0001
constexpr double kDefaultTickSize = 0.01;

inline std::int64_t to_units(double price) { return std::llround(price * kPriceScale); }
inline double from_units(std::int64_t units) { return static_cast<double>(units) / kPriceScale; }

// Rounds a positive price to the nearest multiple of the tick, halves rounding up.
inline std::int64_t round_to_tick(std::int64_t units, std::int64_t tick) {
    return (units + tick / 2) / tick * tick;
}

// Parses MINIX_TICK_SIZE. Unset means the default; anything that is not a positive
// multiple of 0.0001 is invalid (nullopt), and the engine refuses to start.
inline std::optional<std::int64_t> parse_tick(const char* text) {
    if (text == nullptr || *text == '\0') {
        return to_units(kDefaultTickSize);
    }
    char* end = nullptr;
    const double value = std::strtod(text, &end);
    if (*end != '\0' || !(value > 0)) {
        return std::nullopt;
    }
    const std::int64_t units = to_units(value);
    if (units <= 0 || std::fabs(from_units(units) - value) > 1e-9) {
        return std::nullopt;
    }
    return units;
}

}  // namespace minix
