#include "unpack.h"

namespace resident {
namespace {
Address normal(Address a) { return {u16(a.segment + (a.offset >> 4)), u16(a.offset & 15)}; }

class Unpacker {
public:
    Unpacker(const Memory &m, Address source, Address target) : m_(m), in_(source), out_(target) {}

    Unpacked run() {
        const bool flags = m_.byte(in_.segment, u16(in_.offset + 2)) == 0;
        do {
            if (flags) flagChunk(); else codeChunk();
            in_ = normal(in_);                          // every chunk starts with fresh segments: up to 64 K each
            out_ = normal(out_);
        } while (next());
        return {in_, out_};
    }

private:
    const Memory &m_;
    Address in_, out_;
    u16 flags_ = 0;
    int left_ = 0;

    u8 next() { return m_.byte(in_.segment, in_.offset++); }
    u16 nextWord() { const u8 low = next(); return u16(low | next() << 8); }
    void put(u8 v) { m_.byte(out_.segment, out_.offset++) = v; }
    void literal(unsigned n) { while (n--) put(next()); }
    void fill(unsigned n) { const u8 v = next(); while (n--) put(v); }
    // Copies what was written before; returns the place behind it.
    u16 copy(u16 from, unsigned n) { while (n--) put(m_.byte(out_.segment, from++)); return from; }

    // Codes: 000nnnnn literal, 001nnnnn n literal, 0100nnnn fill, 0101nnnn n fill, 1lldddddd d copy; 011nnnnn right behind a
    // copy takes n more bytes from where it ended.
    void codeChunk() {
        const u16 start = in_.offset, end = u16(start + nextWord());
        while (in_.offset != end) {
            const u8 code = next();
            if (code & 0x80) {
                u16 from = u16(out_.offset - ((code & 0x1F) << 8 | next()));
                from = copy(from, 4 + (code >> 5 & 3));
                while (in_.offset != end && (m_.byte(in_.segment, in_.offset) & 0xE0) == 0x60) from = copy(from, next() & 0x1F);
            } else if (code & 0x40) {
                fill(4 + (code & 0x10 ? (code & 0x0F) << 8 | next() : code & 0x0F));
            } else {
                literal(code & 0x20 ? (code & 0x1F) << 8 | next() : code);
            }
        }
    }

    unsigned bit() {
        if (!left_) { flags_ = nextWord(); left_ = 16; }
        const unsigned b = flags_ & 1;
        flags_ >>= 1;
        left_--;
        return b;
    }
    unsigned bits(int n) { unsigned v = 0; while (n--) v = v << 1 | bit(); return v; }

    // Flags: 0 literal; 10 copy, distance 1 byte; 11 and 5 bits copy, distance 13 bits, of which 0 ends the chunk and 1 is a fill.
    void flagChunk() {
        in_.offset += 2;                                // the size is not needed
        flags_ = nextWord() >> 8;
        left_ = 8;
        for (;;) {
            if (!bit()) { put(next()); continue; }
            unsigned distance;
            if (!bit()) distance = next();
            else {
                distance = bits(5) << 8;
                distance |= next();
                if (distance == 0) return;
                if (distance == 1) {
                    const bool wide = bit();
                    unsigned n = bits(4);
                    if (wide) n = n << 8 | next();
                    fill(n + 14);
                    continue;
                }
            }
            const unsigned n = length();
            copy(u16(out_.offset - distance), n);
        }
    }
    unsigned length() {                                 // 1, 01, 001, 0001: 2 to 5; 00001 and 3 bits: 6 to 13; 00000 and a byte: 14 up
        for (unsigned n = 2; n < 6; n++) if (bit()) return n;
        return bit() ? 6 + bits(3) : 14u + next();
    }
};
}

Unpacked unpackStream(const Memory &m, Address source, Address target) { return Unpacker(m, source, target).run(); }
}
