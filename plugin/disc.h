// A disc image as bytes one after the other, whatever the file is: a plain image (.bin, .img, .iso), or a compressed one (.chd).
#pragma once
#include <cstdint>
#include <memory>
#include <string>
#include <vector>

namespace engine {
class Disc {
public:
    virtual ~Disc() = default;
    virtual bool read(std::uint64_t at, void *to, std::size_t size) = 0;        // all of it, or false
};
constexpr unsigned SoundSector = 2352;                          // a sector of sound; in a .chd every sector takes that much room here
struct Track { int number = 0; std::string file; bool sound = false; std::uint64_t from = 0, to = 0; };       // bytes in the file

std::unique_ptr<Disc> openDisc(const std::string &file);        // null: it cannot be read
bool isChd(const std::string &file);                            // by its first bytes, not by its name
std::vector<Track> chdTracks(const std::string &file);          // none: no CD, or damaged
}
