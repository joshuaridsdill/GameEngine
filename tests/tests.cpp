#include <cstdio>
#include <cmath>
#include "ecs/World.h"
#include "math/Math.h"
#include "render/ShaderParser.h"
#include <map>
using namespace eng;

struct Position { float x = 0, y = 0; };
struct Velocity { float dx = 0, dy = 0; };

static int fails = 0;
#define CHECK(c) do { if (!(c)) { printf("FAIL line %d: %s\n", __LINE__, #c); fails++; } } while (0)


static bool Has(const std::string& hay, const std::string& needle) { return hay.find(needle) != std::string::npos; }
static int Count(const std::string& hay, const std::string& needle) {
    int n = 0; for (size_t p = hay.find(needle); p != std::string::npos; p = hay.find(needle, p + 1)) n++; return n;
}

static void ShaderTests() {
    std::map<std::string, std::string> fs;
    ReadFileFn rd = [&](const std::string& p, std::string& out) {
        auto it = fs.find(p); if (it == fs.end()) return false; out = it->second; return true;
    };

    // basic: common include + both stages, default entries
    fs["shaders/common.hlsli"] = "struct VSIn { float3 pos; };\n";
    fs["shaders/a.shader"] =
        "// comment\n"
        "#include \"common.hlsli\"\n"
        "#shader vertex\n"
        "VS_BODY\n"
        "#shader pixel\n"
        "PS_BODY\n";
    auto r = ParseShader("shaders/a.shader", rd);
    CHECK(r.ok);
    CHECK(Has(r.vertexSource, "struct VSIn") && Has(r.pixelSource, "struct VSIn"));
    CHECK(Has(r.vertexSource, "VS_BODY") && !Has(r.vertexSource, "PS_BODY"));
    CHECK(Has(r.pixelSource, "PS_BODY") && !Has(r.pixelSource, "VS_BODY"));
    CHECK(r.vertexEntry == "VSMain" && r.pixelEntry == "PSMain");
    CHECK(r.files.size() == 2);
    // line mapping: after the include on line 2, the next line of a.shader is 3
    CHECK(Has(r.vertexSource, "#line 1 \"shaders/common.hlsli\""));
    CHECK(Has(r.vertexSource, "#line 3 \"shaders/a.shader\""));
    CHECK(Has(r.vertexSource, "#line 4 \"shaders/a.shader\"")); // vertex section starts after "#shader vertex" on line 3

    // custom entries + fragment alias + CRLF
    fs["b.shader"] = "#shader vertex MyVS\r\nvoid MyVS(){}\r\n#shader fragment MyPS\r\nvoid MyPS(){}\r\n";
    r = ParseShader("b.shader", rd);
    CHECK(r.ok && r.vertexEntry == "MyVS" && r.pixelEntry == "MyPS");
    CHECK(!Has(r.vertexSource, "\r"));

    // defines
    r = ParseShader("b.shader", rd, {{"BANDS", "4"}, {"FLAG", ""}});
    CHECK(Has(r.vertexSource, "#define BANDS 4\n") && Has(r.pixelSource, "#define FLAG\n"));

    // pass-through of other preprocessor lines
    fs["c.shader"] = "#ifndef X\n#define X 1\n#endif\n#shader vertex\nv\n#shader pixel\np\n";
    r = ParseShader("c.shader", rd);
    CHECK(r.ok && Has(r.vertexSource, "#ifndef X") && Has(r.pixelSource, "#endif"));

    // dedupe: included in common and again in vertex -> once
    fs["d.shader"] = "#include \"shaders/common.hlsli\"\n#shader vertex\n#include \"shaders/common.hlsli\"\nv\n#shader pixel\np\n";
    r = ParseShader("d.shader", rd);
    CHECK(r.ok && Count(r.vertexSource, "struct VSIn") == 1);

    // errors
    fs["e1.shader"] = "#shader vertex\nv\n";
    r = ParseShader("e1.shader", rd);
    CHECK(!r.ok && Has(r.error, "pixel"));

    fs["e2.shader"] = "a\n#include \"nope.hlsli\"\n#shader vertex\n#shader pixel\n";
    r = ParseShader("e2.shader", rd);
    CHECK(!r.ok && Has(r.error, "e2.shader(2)") && Has(r.error, "nope.hlsli"));

    fs["loop1.hlsli"] = "#include \"loop2.hlsli\"\n";
    fs["loop2.hlsli"] = "#include \"loop1.hlsli\"\n";
    fs["e3.shader"] = "#include \"loop1.hlsli\"\n#shader vertex\n#shader pixel\n";
    r = ParseShader("e3.shader", rd);
    CHECK(!r.ok && Has(r.error, "circular"));

    fs["inc_stage.hlsli"] = "#shader vertex\n";
    fs["e4.shader"] = "#include \"inc_stage.hlsli\"\n#shader vertex\n#shader pixel\n";
    r = ParseShader("e4.shader", rd);
    CHECK(!r.ok && Has(r.error, "only allowed in the main"));

    fs["e5.shader"] = "#shader geometry\n";
    r = ParseShader("e5.shader", rd);
    CHECK(!r.ok && Has(r.error, "unknown shader stage"));

    fs["e6.shader"] = "#shader vertex\n#shader vertex\n";
    r = ParseShader("e6.shader", rd);
    CHECK(!r.ok && Has(r.error, "duplicate"));

    r = ParseShader("missing.shader", rd);
    CHECK(!r.ok && Has(r.error, "cannot open"));
}
int main() {
    ShaderTests();
    World w;
    Entity a = w.Create(), b = w.Create(), c = w.Create();
    w.Add<Position>(a, {1, 2}); w.Add<Velocity>(a, {1, 0});
    w.Add<Position>(b, {5, 5});
    w.Add<Position>(c, {0, 0}); w.Add<Velocity>(c, {0, 2});
    CHECK(w.Count() == 3);

    int visited = 0;
    w.Each<Position, Velocity>([&](Entity, Position& p, Velocity& v) { p.x += v.dx; p.y += v.dy; visited++; });
    CHECK(visited == 2);
    CHECK(w.Get<Position>(a).x == 2);
    CHECK(w.Get<Position>(c).y == 2);
    CHECK(w.Get<Position>(b).x == 5);

    w.Destroy(a);
    CHECK(w.Count() == 2);
    CHECK(!w.Has<Position>(a));
    visited = 0;
    w.Each<Position, Velocity>([&](Entity, Position&, Velocity&) { visited++; });
    CHECK(visited == 1);

    Mat4 m = Mat4::Translation({1, 2, 3}) * Mat4::Identity();
    CHECK(m.m[3][0] == 1 && m.m[3][2] == 3);
    Vec3 cr = Vec3{1, 0, 0}.Cross({0, 1, 0});
    CHECK(cr.z == 1);

    printf(fails ? "%d test(s) failed\n" : "All tests passed\n", fails);
    return fails;
}
