#pragma once
#include <cstdint>
#include <map>
#include <memory>
#include <string>
#include "math/Math.h"

namespace eng {

using ShaderId = uint32_t;                       // 0 = invalid / default
using ShaderDefines = std::map<std::string, std::string>;

// Backend-agnostic rendering interface. DX11 now, Vulkan later: game code never touches the API directly.
class Renderer {
public:
    virtual ~Renderer() = default;

    virtual void BeginFrame(Color clear) = 0;
    virtual void EndFrame() = 0;
    virtual void Resize(int width, int height) = 0;

    // Camera: view * projection is applied to everything drawn afterwards.
    virtual void SetCamera(const Mat4& view, const Mat4& projection) = 0;

    // 2D: colored quad centered at pos, rotated around Z (radians). Batched internally.
    virtual void DrawQuad(Vec3 pos, Vec2 size, float rotation, Color color) = 0;

    // 3D: unit cube (placeholder until the mesh system lands), transformed by `world`.
    virtual void DrawCube(const Mat4& world, Color color) = 0;

    // Shaders live in assets/shaders/*.shader (see ENGINE_GUIDE.md). Returns 0 on failure (error goes to the debug output).
    // Edited shader files are hot-reloaded automatically; a broken edit keeps the last working version.
    virtual ShaderId LoadShader(const std::string& path, const ShaderDefines& defines = {}) = 0;
    // Applies to subsequent draws this frame. 0 = default shader. Reset to the default at BeginFrame.
    virtual void SetShader(ShaderId id) = 0;

    virtual int Width() const = 0;
    virtual int Height() const = 0;

    // Convenience camera helpers
    void SetCamera2D(float viewWidth, float viewHeight, Vec2 center = {0, 0}) {
        SetCamera(Mat4::Translation({-center.x, -center.y, 0}),
                  Mat4::Ortho(-viewWidth / 2, viewWidth / 2, -viewHeight / 2, viewHeight / 2, -100, 100));
    }
    void SetCamera3D(Vec3 eye, Vec3 target, float fovY = 1.0f) {
        SetCamera(Mat4::LookAt(eye, target, {0, 1, 0}),
                  Mat4::Perspective(fovY, (float)Width() / (float)Height(), 0.1f, 1000.0f));
    }

    static std::unique_ptr<Renderer> Create(void* nativeWindowHandle, int width, int height);
};

} // namespace eng
