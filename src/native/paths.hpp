#pragma once
#include <cwchar>

// Resolve files beside the loaded DLL, not in the game's current directory.
// Each call site keeps independent storage for the lifetime of its module.
extern "C" IMAGE_DOS_HEADER __ImageBase;
namespace solo_files {
struct File {
    wchar_t path[MAX_PATH]{};
    explicit File(const wchar_t* leaf) noexcept {
        const auto image = reinterpret_cast<HMODULE>(&__ImageBase);
        const DWORD size = GetModuleFileNameW(image, path, MAX_PATH);
        if (!size || size >= MAX_PATH) { path[0] = 0; return; }
        auto slash = std::wcsrchr(path, L'\\');
        if (!slash || std::wcslen(leaf) >= MAX_PATH - size_t(slash + 1 - path)) {
            path[0] = 0;
            return;
        }
        if (!*leaf) { *slash = 0; return; }
        wcscpy_s(slash + 1, MAX_PATH - size_t(slash + 1 - path), leaf);
    }
};
}
#define AC7_FILE(leaf) ([]() noexcept -> const wchar_t* { \
    static const solo_files::File location(leaf); \
    return location.path; \
}())
