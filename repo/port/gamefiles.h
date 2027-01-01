// What is in the game's files: archives (KLIB) and the two packings in them.
#pragma once
#include <cstdint>
#include <string>
#include <vector>
#include "../machine/files.h"
using Bytes = std::vector<uint8_t>;

struct Member { std::string name; Bytes data; };
std::vector<Member> archive(const pc98::Files &, const std::string &name);    // "BR3MAIN": every member as it is stored
std::vector<Bytes> unpack(const Bytes &);     // the streams one after another; what is not packed comes as it is

std::string utf8(const uint8_t *shiftJis, std::size_t size);
std::string hex(const uint8_t *, std::size_t);

// The table of items as the game's program has it.
struct ItemRow { uint8_t bytes[16]; uint32_t price() const { return bytes[8] | bytes[9] << 8 | uint32_t(bytes[10]) << 16; } };
struct ItemTable {
    static constexpr int Count = 0x7C;
    static constexpr unsigned At = 0x8C2A;    // in the data segment
    std::vector<ItemRow> rows;
    std::vector<Bytes> names;                 // Japanese, as in the game
    bool load(const pc98::Files &);
};
