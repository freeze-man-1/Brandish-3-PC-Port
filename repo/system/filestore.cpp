#include "filestore.h"
#include "../machine/clock.h"
#include "../machine/files.h"
#include <algorithm>
#include <cstring>

namespace resident {
namespace {
using pc98::Files;
enum Error : u16 { NoFile = 2, NoPath = 3, TooMany = 4, Denied = 5, BadFile = 6, NoMore = 18 };
constexpr u16 First = 0x100;                            // numbers of open files

class Store final : public FileStore {
public:
    Store(Files &own, const Files &game, std::function<void()> changed) : own_(own), game_(game), changed_(std::move(changed)) {}

    void second(int part) override { second_ = part; }

    Result open(const std::string &path, bool write) override {
        u8 name[11];
        bool own;
        if (!place(path, own, name)) return {NoPath, true};
        Files::Entry e;
        if (own && own_.find(name, e)) return give(true, e, write);
        if (!game_.find(name, e)) return {NoFile, true};
        return write ? Result{Denied, true} : give(false, e, false);
    }
    Result create(const std::string &path) override {
        u8 name[11];
        bool own;
        if (!place(path, own, name)) return {NoPath, true};
        if (!own) return {Denied, true};
        const auto now = pc98::now();
        const Files::Entry e = own_.create(name, now.date, now.time);
        changed_();
        return give(true, e, true);
    }
    Result read(u16 file, u8 *to, u16 size) override {
        Open *const f = opened(file);
        if (!f) return {BadFile, true};
        const u32 n = (f->own ? own_ : game_).read(f->entry, f->at, to, size);
        f->at += n;
        return {u16(n), false};
    }
    Result write(u16 file, const u8 *from, u16 size) override {
        Open *const f = opened(file);
        if (!f) return {BadFile, true};
        if (!f->write) return {Denied, true};
        f->changed = true;
        if (!size) { own_.resize(f->entry, f->at); return {0, false}; }        // ends the file here
        const u32 n = own_.write(f->entry, f->at, from, size);
        f->at += n;
        return {u16(n), false};
    }
    Result seek(u16 file, u32 position) override {
        Open *const f = opened(file);
        if (!f) return {BadFile, true};
        f->at = position;
        return {u16(position), false};
    }
    Result close(u16 file) override {
        Open *const f = opened(file);
        if (!f) return {BadFile, true};
        if (f->changed) {
            const auto now = pc98::now();
            own_.stamp(f->entry, now.date, now.time);
            changed_();
        }
        *f = {};
        return {0, false};
    }
    Result remove(const std::string &path) override {
        u8 name[11];
        bool own;
        if (!place(path, own, name)) return {NoPath, true};
        Files::Entry e;
        if (!own) return {u16(game_.find(name, e) ? Denied : NoFile), true};
        if (!own_.find(name, e)) return {NoFile, true};
        own_.remove(e);
        changed_();
        return {0, false};
    }
    Result find(const std::string &pattern, u8 *record) override {
        u8 name[11];
        bool own;
        if (!place(pattern, own, name)) return {NoPath, true};
        if (!std::memcmp(name, "DISK-", 5)) {             // the game asks by this name what is there
            const bool there = name[5] == '0' + (own ? 0 : second_);
            return {u16(there ? 0 : NoMore), !there};
        }
        Files::Entry e;
        // a pattern is for finding all of the player's own, to remove them: the game's would be found for ever
        const bool pattern_ = std::memchr(name, '?', sizeof name);
        if (!(own && own_.find(name, e)) && ((own && pattern_) || !game_.find(name, e))) return {NoMore, true};
        if (!record) return {0, false};
        std::memset(record, 0, 0x15);
        record[0x15] = 0x20;
        for (const auto &[at, v] : {std::pair{0x16, e.time}, {0x18, e.date}, {0x1A, u16(e.size)}, {0x1C, u16(e.size >> 16)}}) { record[at] = u8(v); record[at + 1] = u8(v >> 8); }
        u8 *to = record + 0x1E;
        for (int i = 0; i < 8 && e.name[i] != ' '; i++) *to++ = e.name[i];
        if (e.name[8] != ' ') { *to++ = '.'; for (int i = 8; i < 11 && e.name[i] != ' '; i++) *to++ = e.name[i]; }
        *to = 0;
        return {0, false};
    }
    bool start(const std::string &name, u32 most, std::vector<u8> &to) override {
        if (!game_.read(name, to) || to.empty()) return false;
        if (to.size() > most) to.resize(most);
        Files::ownCode(to.data(), u32(to.size()));
        return true;
    }
    const std::vector<u8> *whole(const std::string &name) const override { return game_.bytes(name); }

    void drives(u8 *data) override {
        constexpr u16 StartKind = 0x31FD, StartPath = 0x32BE;
        constexpr int Most = 26;
        std::memset(data + at::DriveUnits, 0, Most);
        data[at::DriveUnits] = 0x90;
        data[at::DriveUnits + 1] = 0x91;
        data[at::UnitCount] = 2;
        data[at::StartDrive] = 0;
        data[StartKind] = 0x90;
        data[at::OneDrive] = 0;
        std::memcpy(data + StartPath, "A:\\", 4);
    }

private:
    struct Open { bool used = false, own = false, write = false, changed = false; u32 at = 0; Files::Entry entry; };
    Files &own_;
    const Files &game_;
    std::function<void()> changed_;
    int second_ = 1;
    Open files_[20];

    // Names still begin with a letter: A: has the player's own files before the game's, B: only the game's.
    bool place(const std::string &path, bool &own, u8 name[11]) const {
        std::size_t at = 0;
        int drive = 0;
        if (path.size() > 1 && path[1] == ':') { drive = (path[0] & 0xDF) - 'A'; at = 2; }
        if (at < path.size() && path[at] == '\\') at++;
        own = drive == 0 || (drive == 1 && !second_);
        return (drive == 0 || drive == 1) && Files::toName(path.c_str() + at, name);
    }
    Result give(bool own, const Files::Entry &e, bool write) {
        for (Open &f : files_) if (!f.used) { f = {true, own, write, false, 0, e}; return {u16(First + (&f - files_)), false}; }
        return {TooMany, true};
    }
    Open *opened(u16 file) {
        if (file < First || file >= First + std::size(files_)) return nullptr;
        Open &f = files_[file - First];
        return f.used ? &f : nullptr;
    }
};
}

FileStore *fileStore(Files &own, const Files &game, std::function<void()> changed) {
    static std::unique_ptr<Store> one;
    one = std::make_unique<Store>(own, game, std::move(changed));
    return one.get();
}
}
