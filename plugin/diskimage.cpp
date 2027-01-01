#include "diskimage.h"
#include <algorithm>
#include <cstring>

namespace engine {
namespace {
using u8 = std::uint8_t;
using u16 = std::uint16_t;
using u32 = std::uint32_t;
constexpr u32 SectorSize = 1024, MostFile = 2 << 20;
u16 word(const u8 *p) { return u16(p[0] | p[1] << 8); }
u32 dword(const u8 *p) { return word(p) | u32(word(p + 2)) << 16; }

class Image {
public:
    explicit Image(const std::vector<u8> &d) : d_(d) {
        if (d.size() < 0x2B0 + 16) return;
        // the file system's sectors: 1 to 8 of 1024 bytes on each side of each cylinder
        where_.assign(154 * 8, 0);
        for (u32 t = 0; t < 154; t++) {
            u32 at = dword(&d[0x20 + 4 * t]);
            if (at < 0x2B0 || at + 16 > d.size()) continue;
            const int n = word(&d[at + 4]);
            for (int i = 0; i < n && i < 64 && at + 16 <= d.size(); i++) {
                const u8 *const h = &d[at];
                const u32 size = word(h + 14), data = at + 16;
                if (data + size > d.size()) break;
                if (h[0] == t / 2 && h[1] == t % 2 && h[2] >= 1 && h[2] <= 8 && h[3] == 3 && size >= SectorSize) if (u32 &w = where_[t * 8 + h[2] - 1]; !w) w = data;
                at = data + size;
            }
        }
        const u8 *const b = sector(0);
        if (!b) return;
        perCluster_ = b[13]; reserved_ = word(b + 14); slots_ = word(b + 17); perFat_ = word(b + 22);
        u32 fats = b[16], all = word(b + 19) ? word(b + 19) : 1232;
        if (word(b + 11) != SectorSize || !perCluster_ || !fats || !slots_ || !perFat_ || !reserved_) {        // nothing about it in the first sector: DOS goes by the kind of disk then
            const u8 *const f = sector(1);
            if (!f || f[0] != 0xFE || f[1] != 0xFF || f[2] != 0xFF) return;
            perCluster_ = 1; reserved_ = 1; fats = 2; slots_ = 192; perFat_ = 2; all = 1232;
        }
        rootAt_ = reserved_ + fats * perFat_;
        dataAt_ = rootAt_ + (slots_ * 32 + SectorSize - 1) / SectorSize;
        if (all <= dataAt_) return;
        clusters_ = std::min((all - dataAt_) / perCluster_, perFat_ * SectorSize * 2 / 3 - 2);
    }
    pc98::Files files(int &number) const {
        pc98::Files all;
        number = -1;
        for (u32 i = 0; clusters_ && i < slots_; i++) {
            const u8 *const s = sector(rootAt_ + i * 32 / SectorSize);
            if (!s) continue;
            const u8 *const e = s + i * 32 % SectorSize;
            if (!e[0]) break;
            if (e[0] == 0xE5 || e[11] & 0x18) continue;
            if (!std::memcmp(e, "DISK-", 5) && e[5] >= '0' && e[5] <= '8' && !std::memcmp(e + 6, "  BR3", 5)) { number = e[5] - '0'; continue; }
            std::vector<u8> b;
            if (dword(e + 28) <= MostFile && read(word(e + 26), dword(e + 28), b)) all.put(e, word(e + 24), word(e + 22), std::move(b));
        }
        return all;
    }

private:
    const std::vector<u8> &d_;
    std::vector<u32> where_;
    u32 perCluster_ = 0, reserved_ = 0, slots_ = 0, perFat_ = 0, rootAt_ = 0, dataAt_ = 0, clusters_ = 0;
    const u8 *sector(u32 n) const { return n < where_.size() && where_[n] ? &d_[where_[n]] : nullptr; }
    u32 next(u32 c) const {
        const u32 at = c * 3 / 2;
        const u8 *const a = sector(reserved_ + at / SectorSize), *const b = sector(reserved_ + (at + 1) / SectorSize);
        if (!a || !b) return 0xFFF;
        const u32 v = a[at % SectorSize] | u32(b[(at + 1) % SectorSize]) << 8;
        return c & 1 ? v >> 4 : v & 0xFFF;
    }
    bool read(u32 c, u32 size, std::vector<u8> &to) const {
        for (; to.size() < size; c = next(c)) {
            if (c < 2 || c >= clusters_ + 2) return false;
            for (u32 k = 0; k < perCluster_ && to.size() < size; k++) {
                const u8 *const s = sector(dataAt_ + (c - 2) * perCluster_ + k);
                if (!s) return false;
                to.insert(to.end(), s, s + std::min<std::size_t>(SectorSize, size - to.size()));
            }
        }
        return true;
    }
};
}
pc98::Files filesOnDisk(const std::vector<u8> &image, int &number) { return Image(image).files(number); }
}
