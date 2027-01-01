// Windows only: file names inside the engine are UTF-8, but fopen there expects the old code page of the country. The linker
// (--wrap=fopen) sends every fopen here, those inside the C++ library's file streams too.
#include <cstdio>
#include <string>
#include <windows.h>

static std::wstring wide(const char *s) {
    std::wstring w(size_t(MultiByteToWideChar(CP_UTF8, 0, s, -1, nullptr, 0)), L'\0');
    MultiByteToWideChar(CP_UTF8, 0, s, -1, w.data(), int(w.size()));
    return w;
}
extern "C" FILE *__wrap_fopen(const char *name, const char *mode) { return _wfopen(wide(name).c_str(), wide(mode).c_str()); }
extern "C" FILE *__wrap_fopen64(const char *name, const char *mode) { return __wrap_fopen(name, mode); }
