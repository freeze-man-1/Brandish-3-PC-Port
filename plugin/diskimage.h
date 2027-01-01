// A floppy image (.d88) and the files on it (FAT12), for the import only: nothing else in the program knows disks, nothing writes to one.
// D88: 2B0h bytes head (20h.. 164 track offsets), then per sector C H R N, count, density, deleted, status, 5 spare, size, data.
#pragma once
#include "../repo/machine/files.h"
namespace engine {
// The files in an image. number: 0-7, 8 is the master disk, -1 none of this game. Empty: not a disk that can be read.
pc98::Files filesOnDisk(const std::vector<std::uint8_t> &image, int &number);
}
