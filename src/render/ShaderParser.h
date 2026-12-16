#pragma once
#include <functional>
#include <map>
#include <string>
#include <vector>

namespace eng {

// Result of parsing a .shader file into per-stage HLSL source (backend-agnostic text processing).
struct ParsedShader {
    bool ok = false;
    std::string error;                 // "file(line): message" when !ok
    std::string sourceName;            // normalized path of the main file
    std::string vertexSource;
    std::string pixelSource;
    std::string vertexEntry = "VSMain";
    std::string pixelEntry = "PSMain";
    std::vector<std::string> files;    // main file + every include (used for hot reload)
};

using ReadFileFn = std::function<bool(const std::string& path, std::string& out)>;

// .shader file format:
//   - Everything before the first "#shader" is shared by both stages.
//   - "#shader vertex [EntryName]" / "#shader pixel [EntryName]" start a stage (defaults: VSMain / PSMain).
//   - "#shader common" switches back to the shared section.
//   - '#include "file.hlsli"' is resolved relative to the including file (each file is inserted once per stage).
//   - All other '#' lines (#define, #ifdef, #pragma ...) are passed through to the HLSL compiler.
//   - #line directives are emitted so compiler errors point at the original file and line.
// `defines` are prepended as #define lines to every stage.
ParsedShader ParseShader(const std::string& path, const ReadFileFn& readFile,
                         const std::map<std::string, std::string>& defines = {});

} // namespace eng
