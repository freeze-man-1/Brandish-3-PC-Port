// A piece of the original is known by a sum of its first bytes, so none of them stand in this source. (FNV-1a, 32 bits)
#pragma once
#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <iterator>

namespace pc98 {
constexpr std::uint32_t sumOf(const std::uint8_t *p, std::size_t n) {
    std::uint32_t h = 2166136261u;
    for (; n; n--) h = (h ^ *p++) * 16777619u;
    return h;
}
// The program made from the CD version has other sums here and there: what they are on the floppy disks.
struct Pair { std::uint32_t here, onDisks; };
inline constexpr Pair Pairs[] = {
#include "cdpairs.inc"
};
constexpr std::uint32_t asOnDisks(std::uint32_t sum) {
    const Pair *const p = std::lower_bound(std::begin(Pairs), std::end(Pairs), sum, [](const Pair &a, std::uint32_t s) { return a.here < s; });
    return p != std::end(Pairs) && p->here == sum ? p->onDisks : sum;
}
constexpr std::uint32_t begins(const std::uint8_t *p, std::size_t n = 8) { return asOnDisks(sumOf(p, n)); }
// Where n bytes with that sum are, from `at` on; `end` if nowhere.
template <class Byte> Byte *findBegins(Byte *at, Byte *end, std::uint32_t sum, std::size_t n) {
    for (; std::size_t(end - at) >= n; at++) if (sumOf(at, n) == sum) return at;
    return end;
}
}
