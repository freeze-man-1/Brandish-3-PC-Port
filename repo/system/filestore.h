// The files for the C++ that has taken the place of the original's code, without a DOS and without disks. There are the game's files,
// extracted once from the player's copy (they never change), and the player's own: games in progress and settings.
#pragma once
#include "services.h"
#include <functional>
#include <memory>
#include <string>
#include <vector>

namespace pc98 { class Files; }

namespace resident {
class FileStore {
public:
    using Result = Host::Result;

    virtual ~FileStore() = default;
    // The game keeps talking of numbered parts of itself: 0 is the player's own files, `part` the one it wants now.
    virtual void second(int part) = 0;

    // files, with the error numbers the game knows from DOS. path: "A:\NAME.EXT"; without a letter it is A:
    virtual Result open(const std::string &path, bool write) = 0;
    virtual Result create(const std::string &path) = 0;
    virtual Result read(u16 file, u8 *to, u16 size) = 0;
    virtual Result write(u16 file, const u8 *from, u16 size) = 0;
    virtual Result seek(u16 file, u32 position) = 0;
    virtual Result close(u16 file) = 0;
    virtual Result remove(const std::string &path) = 0;
    virtual Result find(const std::string &pattern, u8 *record) = 0;           // the first one; its name goes to record + 1Eh
    virtual bool start(const std::string &name, u32 most, std::vector<u8> &to) = 0;       // the archive the game begins with
    virtual const std::vector<u8> *whole(const std::string &name) const = 0;   // one of the game's files, which stay where they are

    virtual void drives(u8 *data) = 0;                  // the menu's table of them, into the data segment: always the same two
    std::function<void(const char *why)> stop;          // the game is over: the player has left it, or something is missing
};
inline FileStore *direct = nullptr;

// changed: one of the player's own files is another one now
FileStore *fileStore(pc98::Files &own, const pc98::Files &game, std::function<void()> changed);
}
