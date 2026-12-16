#pragma once
#include <cstdint>
#include <string>

namespace eng {

// Resolves a path relative to the assets folder ("shaders/default.shader" -> full path).
// Search order: ENGINE_ASSET_DIR (dev builds), <exe dir>/assets, <working dir>/assets. Absolute paths pass through.
std::string AssetPath(const std::string& relative);

bool ReadTextFile(const std::string& path, std::string& out);

// Last-write time as an opaque integer, 0 if the file doesn't exist. Used for hot reload.
int64_t FileTimestamp(const std::string& path);

} // namespace eng
