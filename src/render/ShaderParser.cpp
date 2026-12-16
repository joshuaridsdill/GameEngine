#include "render/ShaderParser.h"
#include <algorithm>
#include <cctype>
#include <filesystem>
#include <set>
#include <sstream>

namespace eng {
namespace {

enum Section { kCommon = 0, kVertex = 1, kPixel = 2 };

struct Ctx {
    explicit Ctx(const ReadFileFn& r) : read(r) {}
    const ReadFileFn& read;
    std::string text[3];
    std::string entry[3];
    bool seen[3] = {false, false, false};
    std::set<std::string> included[3];
    std::vector<std::string> files;
    std::string error;
};

std::string Norm(const std::string& p) {
    return std::filesystem::path(p).lexically_normal().generic_string();
}

std::string Trim(const std::string& s) {
    size_t a = 0, b = s.size();
    while (a < b && std::isspace((unsigned char)s[a])) a++;
    while (b > a && std::isspace((unsigned char)s[b - 1])) b--;
    return s.substr(a, b - a);
}

bool Fail(Ctx& c, const std::string& file, int line, const std::string& msg) {
    c.error = file + "(" + std::to_string(line) + "): " + msg;
    return false;
}

void EmitLine(std::string& out, int line, const std::string& file) {
    out += "#line " + std::to_string(line) + " \"" + file + "\"\n";
}

void SplitDirective(const std::string& t, std::string& word, std::string& rest) {
    size_t i = 1;
    while (i < t.size() && (t[i] == ' ' || t[i] == '\t')) i++;
    size_t s = i;
    while (i < t.size() && (std::isalnum((unsigned char)t[i]) || t[i] == '_')) i++;
    word = t.substr(s, i - s);
    rest = Trim(t.substr(i));
}

bool Process(Ctx& c, const std::string& file, const std::string& text, std::vector<std::string>& stack,
             Section& section, bool isMain) {
    if (std::find(c.files.begin(), c.files.end(), file) == c.files.end()) c.files.push_back(file);
    stack.push_back(file);
    EmitLine(c.text[section], 1, file);

    std::istringstream in(text);
    std::string line;
    int lineNo = 0;
    while (std::getline(in, line)) {
        ++lineNo;
        if (!line.empty() && line.back() == '\r') line.pop_back();
        std::string t = Trim(line);

        if (!t.empty() && t[0] == '#') {
            std::string word, rest;
            SplitDirective(t, word, rest);

            if (word == "shader") {
                if (!isMain) return Fail(c, file, lineNo, "#shader is only allowed in the main shader file");
                std::istringstream ts(rest);
                std::string stage, entry;
                ts >> stage >> entry;
                Section s;
                if (stage == "common") s = kCommon;
                else if (stage == "vertex") s = kVertex;
                else if (stage == "pixel" || stage == "fragment") s = kPixel;
                else return Fail(c, file, lineNo, "unknown shader stage '" + stage + "' (use vertex, pixel or common)");
                if (s != kCommon) {
                    if (c.seen[s]) return Fail(c, file, lineNo, "duplicate '#shader " + stage + "' section");
                    c.seen[s] = true;
                    if (!entry.empty()) c.entry[s] = entry;
                }
                section = s;
                EmitLine(c.text[section], lineNo + 1, file);
                continue;
            }

            if (word == "include") {
                if (rest.empty() || rest[0] != '"') return Fail(c, file, lineNo, "expected #include \"path\"");
                size_t end = rest.find('"', 1);
                if (end == std::string::npos) return Fail(c, file, lineNo, "unterminated #include path");
                std::string rel = rest.substr(1, end - 1);
                std::string full = Norm((std::filesystem::path(file).parent_path() / rel).generic_string());

                if (std::find(stack.begin(), stack.end(), full) != stack.end())
                    return Fail(c, file, lineNo, "circular include of '" + full + "'");
                if (c.included[kCommon].count(full) || c.included[section].count(full)) continue; // already in this stage
                c.included[section].insert(full);

                std::string inc;
                if (!c.read(full, inc)) return Fail(c, file, lineNo, "cannot open include '" + full + "'");
                Section sec = section;
                if (!Process(c, full, inc, stack, sec, false)) return false;
                EmitLine(c.text[section], lineNo + 1, file);
                continue;
            }
            // anything else (#define, #ifdef, #pragma, ...) falls through to the compiler
        }
        c.text[section] += line;
        c.text[section] += '\n';
    }
    stack.pop_back();
    return true;
}

} // namespace

ParsedShader ParseShader(const std::string& path, const ReadFileFn& readFile,
                         const std::map<std::string, std::string>& defines) {
    ParsedShader r;
    r.sourceName = Norm(path);
    Ctx c(readFile);

    std::string text;
    if (!readFile(r.sourceName, text)) {
        r.error = r.sourceName + ": cannot open shader file";
        r.files.push_back(r.sourceName);
        return r;
    }

    std::vector<std::string> stack;
    Section section = kCommon;
    bool ok = Process(c, r.sourceName, text, stack, section, true);
    r.files = c.files;
    if (!ok) { r.error = c.error; return r; }

    if (!c.seen[kVertex]) { r.error = r.sourceName + ": missing '#shader vertex' section"; return r; }
    if (!c.seen[kPixel])  { r.error = r.sourceName + ": missing '#shader pixel' section"; return r; }

    std::string defs;
    for (const auto& [k, v] : defines) defs += "#define " + k + (v.empty() ? "" : " " + v) + "\n";

    r.vertexSource = defs + c.text[kCommon] + c.text[kVertex];
    r.pixelSource  = defs + c.text[kCommon] + c.text[kPixel];
    if (!c.entry[kVertex].empty()) r.vertexEntry = c.entry[kVertex];
    if (!c.entry[kPixel].empty())  r.pixelEntry  = c.entry[kPixel];
    r.ok = true;
    return r;
}

} // namespace eng
