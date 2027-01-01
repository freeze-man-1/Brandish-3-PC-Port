// The time of day as the game and its files have it.
#pragma once
#include <cstdint>
#include <ctime>

namespace pc98 {
struct Now { std::uint16_t date, time; std::tm t; };               // as in a directory of DOS, which begins with 1980
inline Now now() {
    const std::time_t t = std::time(nullptr); std::tm v = *std::localtime(&t); if (v.tm_year < 80) v.tm_year = 80;
    return {std::uint16_t((v.tm_year - 80) << 9 | (v.tm_mon + 1) << 5 | v.tm_mday), std::uint16_t(v.tm_hour << 11 | v.tm_min << 5 | v.tm_sec / 2), v};
}
inline std::uint8_t bcd(int v) { return std::uint8_t(v / 10 % 10 << 4 | v % 10); }
inline void clockRead(std::uint8_t to[6]) {                          // year, month (high half) and weekday, day, hour, minute, second
    const std::tm t = now().t; const std::uint8_t v[6] = {bcd(t.tm_year % 100), std::uint8_t((t.tm_mon + 1) << 4 | t.tm_wday), bcd(t.tm_mday), bcd(t.tm_hour), bcd(t.tm_min), bcd(t.tm_sec)};
    for (int i = 0; i < 6; i++) to[i] = v[i];
}
}
