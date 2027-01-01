// The game's files: plain files with names of 8 and 3 letters, all in memory. The game's own ones come from a folder once, at the start;
// those that it changes (its saves, its settings) are kept by whoever has them (plugin/saves.cpp).
#pragma once
#include <cstdint>
#include <string>
#include <vector>

namespace pc98 {

class Files {
public:
    struct Entry { int slot = -1; std::uint8_t name[11]{}; std::uint16_t time = 0, date = 0; std::uint32_t size = 0; };

    bool read(const std::string &folder);                                     // every file in it that has such a name. false: none
    bool empty() const;
    static bool toName(const char *path, std::uint8_t name[11]);              // "BR3PLY?.*" -> 11 characters, * filled with ?
    bool find(const std::uint8_t name[11], Entry &e, int from = 0) const;     // with wildcards, from this slot on
    Entry create(const std::uint8_t name[11], std::uint16_t date, std::uint16_t time);            // empties a file that exists
    void put(const std::uint8_t name[11], std::uint16_t date, std::uint16_t time, std::vector<std::uint8_t> bytes);
    void remove(const Entry &e);
    void stamp(const Entry &e, std::uint16_t date, std::uint16_t time);
    std::uint32_t read(const Entry &e, std::uint32_t at, std::uint8_t *to, std::uint32_t n) const;
    std::uint32_t write(const Entry &e, std::uint32_t at, const std::uint8_t *from, std::uint32_t n);      // extends the file; less than n: it would be too large
    void resize(const Entry &e, std::uint32_t size);
    std::vector<std::string> names() const;                                   // "BR3MAIN.KLB", in the order of the alphabet
    const std::vector<std::uint8_t> *bytes(const std::string &name) const;    // a whole file, null: not there. Until something changes
    bool read(const std::string &name, std::vector<std::uint8_t> &out) const;

    // Some copies of the disks carried a foreign addition, which went into these files. That is not the game: it is left out of what is started.
    static bool foreignStart(const std::vector<std::uint8_t> &exe, std::uint32_t head);
    static void ownCode(std::uint8_t *program, std::uint32_t n);

private:
    struct File { bool there = false; std::uint8_t name[11]{}; std::uint16_t time = 0, date = 0; std::vector<std::uint8_t> bytes; };
    std::vector<File> files_;                                                 // a removed one leaves its slot free
    File *of(const Entry &e) { return e.slot >= 0 && e.slot < int(files_.size()) && files_[std::size_t(e.slot)].there ? &files_[std::size_t(e.slot)] : nullptr; }
    const File *of(const Entry &e) const { return const_cast<Files *>(this)->of(e); }
};
}  // namespace pc98
