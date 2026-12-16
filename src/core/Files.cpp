#include "core/Files.h"
#include <filesystem>
#include <fstream>
#include <sstream>
#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#endif

namespace fs = std::filesystem;

namespace eng {

static fs::path AssetRoot() {
    static const fs::path root = [] {
        std::error_code ec;
#ifdef ENGINE_ASSET_DIR
        { fs::path p = ENGINE_ASSET_DIR; if (fs::exists(p, ec)) return p; }
#endif
#ifdef _WIN32
        char buf[MAX_PATH];
        DWORD n = GetModuleFileNameA(nullptr, buf, MAX_PATH);
        if (n > 0 && n < MAX_PATH) { fs::path p = fs::path(buf).parent_path() / "assets"; if (fs::exists(p, ec)) return p; }
#endif
        return fs::current_path(ec) / "assets";
    }();
    return root;
}

std::string AssetPath(const std::string& relative) {
    return (AssetRoot() / relative).generic_string(); // an absolute `relative` replaces the root
}

bool ReadTextFile(const std::string& path, std::string& out) {
    std::ifstream f(path, std::ios::binary);
    if (!f) return false;
    std::ostringstream ss;
    ss << f.rdbuf();
    out = ss.str();
    return true;
}

int64_t FileTimestamp(const std::string& path) {
    std::error_code ec;
    auto t = fs::last_write_time(path, ec);
    if (ec) return 0;
    return (int64_t)t.time_since_epoch().count();
}

} // namespace eng
