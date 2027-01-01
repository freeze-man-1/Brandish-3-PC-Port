# Reading CHD disc images

[libchdr](https://github.com/rtissera/libchdr) (BSD-3-Clause, `LICENSE.txt`, version in `VERSION.txt`) with what it needs, cut down to
decoding: dr_flac (public domain, in `include/dr_libs`), miniz (MIT, `miniz/LICENSE`), the decoder of zstd (BSD, `zstd/LICENSE`) and the
LZMA decoder of the LZMA SDK (public domain, `lzma/LICENSE.txt`). Changed: only where the sources look for each other's headers.
`plugin/build.sh` compiles them. `plugin/disc.cpp` is the only place that uses it.
