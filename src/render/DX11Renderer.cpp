#ifdef ENGINE_DX11
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#include <d3d11.h>
#include <d3dcompiler.h>
#include <wrl/client.h>
#include <vector>
#include <cstring>
#include <cstdint>
#include <cstdio>
#include <string>
#include <map>
#include "render/Renderer.h"
#include "render/ShaderParser.h"
#include "core/Files.h"

using Microsoft::WRL::ComPtr;

namespace eng {

namespace {

struct Vertex { float px, py, pz, nx, ny, nz, r, g, b, a; };
struct PerDraw { Mat4 viewProj; Mat4 world; float tint[4]; float params[4]; };

struct ShaderProgram {
    std::string path;
    ShaderDefines defines;
    ComPtr<ID3D11VertexShader> vs;
    ComPtr<ID3D11PixelShader> ps;
    ComPtr<ID3D11InputLayout> layout;
    std::vector<std::pair<std::string, int64_t>> files; // dependency + timestamp at build time
};

constexpr size_t kMaxQuads = 10000;

} // namespace

class DX11Renderer : public Renderer {
public:
    DX11Renderer(HWND hwnd, int w, int h) : hwnd_(hwnd), width_(w), height_(h) {}

    bool Init() {
        DXGI_SWAP_CHAIN_DESC sd{};
        sd.BufferCount = 2;
        sd.BufferDesc.Width = width_; sd.BufferDesc.Height = height_;
        sd.BufferDesc.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
        sd.BufferUsage = DXGI_USAGE_RENDER_TARGET_OUTPUT;
        sd.OutputWindow = hwnd_;
        sd.SampleDesc.Count = 1;
        sd.Windowed = TRUE;
        sd.SwapEffect = DXGI_SWAP_EFFECT_FLIP_DISCARD;

        UINT flags = 0;
#ifdef _DEBUG
        flags |= D3D11_CREATE_DEVICE_DEBUG;
#endif
        D3D_FEATURE_LEVEL fl;
        HRESULT hr = D3D11CreateDeviceAndSwapChain(nullptr, D3D_DRIVER_TYPE_HARDWARE, nullptr, flags,
            nullptr, 0, D3D11_SDK_VERSION, &sd, &swap_, &device_, &fl, &ctx_);
        if (FAILED(hr)) { Log("Failed to create D3D11 device"); return false; }

        if (!CreateTargets()) return false;
        if (!CreatePipeline()) return false;
        defaultShader_ = LoadShader("shaders/default.shader", {});
        if (!defaultShader_) {
            std::string msg = "Could not load assets/shaders/default.shader:\n\n" + lastShaderError_;
            MessageBoxA(hwnd_, msg.c_str(), "Engine", MB_OK | MB_ICONERROR);
            return false;
        }
        current_ = defaultShader_;
        if (!CreateGeometry()) return false;
        return true;
    }

    void BeginFrame(Color clear) override {
        if ((++frame_ % 30) == 0) ReloadChangedShaders();
        float c[4] = {clear.r, clear.g, clear.b, clear.a};
        ctx_->OMSetRenderTargets(1, rtv_.GetAddressOf(), dsv_.Get());
        ctx_->ClearRenderTargetView(rtv_.Get(), c);
        ctx_->ClearDepthStencilView(dsv_.Get(), D3D11_CLEAR_DEPTH, 1.0f, 0);

        D3D11_VIEWPORT vp{0, 0, (float)width_, (float)height_, 0, 1};
        ctx_->RSSetViewports(1, &vp);
        ctx_->RSSetState(raster_.Get());
        ctx_->OMSetDepthStencilState(depthState_.Get(), 0);
        float bf[4] = {0, 0, 0, 0};
        ctx_->OMSetBlendState(blend_.Get(), bf, 0xFFFFFFFF);
        current_ = defaultShader_;
        BindShader();
        ctx_->VSSetConstantBuffers(0, 1, cb_.GetAddressOf());
        ctx_->PSSetConstantBuffers(0, 1, cb_.GetAddressOf());
        quadVerts_.clear();
    }

    void EndFrame() override {
        FlushQuads();
        swap_->Present(1, 0); // vsync on
    }

    void Resize(int w, int h) override {
        if (!swap_ || w <= 0 || h <= 0) return;
        width_ = w; height_ = h;
        ctx_->OMSetRenderTargets(0, nullptr, nullptr);
        rtv_.Reset(); dsv_.Reset(); depthTex_.Reset();
        swap_->ResizeBuffers(0, w, h, DXGI_FORMAT_UNKNOWN, 0);
        CreateTargets();
    }

    void SetCamera(const Mat4& view, const Mat4& projection) override {
        FlushQuads();
        viewProj_ = view * projection;
    }

    void DrawQuad(Vec3 pos, Vec2 size, float rot, Color col) override {
        if (quadVerts_.size() / 4 >= kMaxQuads) FlushQuads();
        float hx = size.x * 0.5f, hy = size.y * 0.5f;
        float c = std::cos(rot), s = std::sin(rot);
        Vec2 corners[4] = {{-hx, -hy}, {hx, -hy}, {hx, hy}, {-hx, hy}};
        for (auto& k : corners) {
            float rx = k.x * c - k.y * s, ry = k.x * s + k.y * c;
            quadVerts_.push_back({pos.x + rx, pos.y + ry, pos.z, 0, 0, -1, col.r, col.g, col.b, col.a});
        }
    }

    void DrawCube(const Mat4& world, Color color) override {
        FlushQuads();
        Upload(viewProj_, world, color, true);
        UINT stride = sizeof(Vertex), offset = 0;
        ctx_->IASetVertexBuffers(0, 1, cubeVB_.GetAddressOf(), &stride, &offset);
        ctx_->IASetIndexBuffer(cubeIB_.Get(), DXGI_FORMAT_R16_UINT, 0);
        ctx_->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
        ctx_->DrawIndexed(36, 0, 0);
    }

    int Width() const override { return width_; }
    int Height() const override { return height_; }

    ShaderId LoadShader(const std::string& path, const ShaderDefines& defines) override {
        ShaderProgram prog;
        prog.path = path;
        prog.defines = defines;
        if (!BuildShader(prog)) return 0;
        shaders_.push_back(std::move(prog));
        return (ShaderId)shaders_.size();
    }

    void SetShader(ShaderId id) override {
        FlushQuads();
        current_ = (id >= 1 && id <= shaders_.size()) ? id : defaultShader_;
        BindShader();
    }

private:
    static void Log(const char* msg) { OutputDebugStringA(msg); OutputDebugStringA("\n"); }

    void ReportShaderError(const std::string& err) {
        lastShaderError_ = err;
        OutputDebugStringA(("[shader] " + err + "\n").c_str());
        fprintf(stderr, "[shader] %s\n", err.c_str());
    }

    // Parses the .shader file and compiles both stages. On failure `prog` is left untouched except `files`.
    bool BuildShader(ShaderProgram& prog) {
        ParsedShader parsed = ParseShader(AssetPath(prog.path), ReadTextFile, prog.defines);
        prog.files.clear();
        for (const auto& f : parsed.files) prog.files.emplace_back(f, FileTimestamp(f));
        if (!parsed.ok) { ReportShaderError(parsed.error); return false; }

        UINT flags = D3DCOMPILE_ENABLE_STRICTNESS;
#ifdef _DEBUG
        flags |= D3DCOMPILE_DEBUG | D3DCOMPILE_SKIP_OPTIMIZATION;
#endif
        ComPtr<ID3DBlob> vsBlob, psBlob, errBlob;
        HRESULT hr = D3DCompile(parsed.vertexSource.data(), parsed.vertexSource.size(), parsed.sourceName.c_str(),
                                nullptr, nullptr, parsed.vertexEntry.c_str(), "vs_5_0", flags, 0, &vsBlob, &errBlob);
        if (FAILED(hr)) {
            ReportShaderError(errBlob ? std::string((const char*)errBlob->GetBufferPointer()) : parsed.sourceName + ": vertex stage failed to compile");
            return false;
        }
        errBlob.Reset();
        hr = D3DCompile(parsed.pixelSource.data(), parsed.pixelSource.size(), parsed.sourceName.c_str(),
                        nullptr, nullptr, parsed.pixelEntry.c_str(), "ps_5_0", flags, 0, &psBlob, &errBlob);
        if (FAILED(hr)) {
            ReportShaderError(errBlob ? std::string((const char*)errBlob->GetBufferPointer()) : parsed.sourceName + ": pixel stage failed to compile");
            return false;
        }

        ComPtr<ID3D11VertexShader> vs;
        ComPtr<ID3D11PixelShader> ps;
        ComPtr<ID3D11InputLayout> layout;
        if (FAILED(device_->CreateVertexShader(vsBlob->GetBufferPointer(), vsBlob->GetBufferSize(), nullptr, &vs)) ||
            FAILED(device_->CreatePixelShader(psBlob->GetBufferPointer(), psBlob->GetBufferSize(), nullptr, &ps))) {
            ReportShaderError(parsed.sourceName + ": failed to create shader objects");
            return false;
        }
        // The engine's vertex format is fixed for now; shaders must accept POSITION, NORMAL, COLOR.
        D3D11_INPUT_ELEMENT_DESC il[] = {
            {"POSITION", 0, DXGI_FORMAT_R32G32B32_FLOAT,    0, 0,  D3D11_INPUT_PER_VERTEX_DATA, 0},
            {"NORMAL",   0, DXGI_FORMAT_R32G32B32_FLOAT,    0, 12, D3D11_INPUT_PER_VERTEX_DATA, 0},
            {"COLOR",    0, DXGI_FORMAT_R32G32B32A32_FLOAT, 0, 24, D3D11_INPUT_PER_VERTEX_DATA, 0},
        };
        if (FAILED(device_->CreateInputLayout(il, 3, vsBlob->GetBufferPointer(), vsBlob->GetBufferSize(), &layout))) {
            ReportShaderError(parsed.sourceName + ": vertex shader input doesn't match the engine vertex format (POSITION, NORMAL, COLOR)");
            return false;
        }
        prog.vs = vs; prog.ps = ps; prog.layout = layout;
        return true;
    }

    void ReloadChangedShaders() {
        for (auto& p : shaders_) {
            bool changed = false;
            for (const auto& [f, t] : p.files) if (FileTimestamp(f) != t) { changed = true; break; }
            if (!changed) continue;

            ShaderProgram fresh;
            fresh.path = p.path;
            fresh.defines = p.defines;
            if (BuildShader(fresh)) {
                p = std::move(fresh);
                OutputDebugStringA(("[shader] reloaded " + p.path + "\n").c_str());
            } else {
                for (auto& [f, t] : p.files) t = FileTimestamp(f); // keep the old shader; retry only after the next edit
            }
        }
    }

    void BindShader() {
        if (current_ < 1 || current_ > shaders_.size()) return;
        const ShaderProgram& p = shaders_[current_ - 1];
        ctx_->IASetInputLayout(p.layout.Get());
        ctx_->VSSetShader(p.vs.Get(), nullptr, 0);
        ctx_->PSSetShader(p.ps.Get(), nullptr, 0);
    }

    bool CreateTargets() {
        ComPtr<ID3D11Texture2D> back;
        if (FAILED(swap_->GetBuffer(0, IID_PPV_ARGS(&back)))) return false;
        if (FAILED(device_->CreateRenderTargetView(back.Get(), nullptr, &rtv_))) return false;

        D3D11_TEXTURE2D_DESC dd{};
        dd.Width = width_; dd.Height = height_; dd.MipLevels = 1; dd.ArraySize = 1;
        dd.Format = DXGI_FORMAT_D32_FLOAT; dd.SampleDesc.Count = 1;
        dd.BindFlags = D3D11_BIND_DEPTH_STENCIL;
        if (FAILED(device_->CreateTexture2D(&dd, nullptr, &depthTex_))) return false;
        return SUCCEEDED(device_->CreateDepthStencilView(depthTex_.Get(), nullptr, &dsv_));
    }

    bool CreatePipeline() {

        D3D11_BUFFER_DESC cb{};
        cb.ByteWidth = sizeof(PerDraw); cb.Usage = D3D11_USAGE_DYNAMIC;
        cb.BindFlags = D3D11_BIND_CONSTANT_BUFFER; cb.CPUAccessFlags = D3D11_CPU_ACCESS_WRITE;
        device_->CreateBuffer(&cb, nullptr, &cb_);

        D3D11_RASTERIZER_DESC rd{};
        rd.FillMode = D3D11_FILL_SOLID; rd.CullMode = D3D11_CULL_NONE; rd.DepthClipEnable = TRUE;
        device_->CreateRasterizerState(&rd, &raster_);

        D3D11_DEPTH_STENCIL_DESC ds{};
        ds.DepthEnable = TRUE; ds.DepthWriteMask = D3D11_DEPTH_WRITE_MASK_ALL; ds.DepthFunc = D3D11_COMPARISON_LESS_EQUAL;
        device_->CreateDepthStencilState(&ds, &depthState_);

        D3D11_BLEND_DESC bd{};
        auto& rt = bd.RenderTarget[0];
        rt.BlendEnable = TRUE;
        rt.SrcBlend = D3D11_BLEND_SRC_ALPHA; rt.DestBlend = D3D11_BLEND_INV_SRC_ALPHA; rt.BlendOp = D3D11_BLEND_OP_ADD;
        rt.SrcBlendAlpha = D3D11_BLEND_ONE; rt.DestBlendAlpha = D3D11_BLEND_INV_SRC_ALPHA; rt.BlendOpAlpha = D3D11_BLEND_OP_ADD;
        rt.RenderTargetWriteMask = D3D11_COLOR_WRITE_ENABLE_ALL;
        device_->CreateBlendState(&bd, &blend_);
        return cb_ != nullptr;
    }

    bool CreateGeometry() {
        // Dynamic quad batch
        D3D11_BUFFER_DESC vb{};
        vb.ByteWidth = (UINT)(kMaxQuads * 4 * sizeof(Vertex)); vb.Usage = D3D11_USAGE_DYNAMIC;
        vb.BindFlags = D3D11_BIND_VERTEX_BUFFER; vb.CPUAccessFlags = D3D11_CPU_ACCESS_WRITE;
        if (FAILED(device_->CreateBuffer(&vb, nullptr, &quadVB_))) return false;

        std::vector<uint16_t> qi;
        qi.reserve(kMaxQuads * 6);
        for (size_t i = 0; i < kMaxQuads; i++) {
            uint16_t b = (uint16_t)(i * 4);
            qi.insert(qi.end(), {b, uint16_t(b + 1), uint16_t(b + 2), b, uint16_t(b + 2), uint16_t(b + 3)});
        }
        D3D11_BUFFER_DESC ib{};
        ib.ByteWidth = (UINT)(qi.size() * sizeof(uint16_t)); ib.Usage = D3D11_USAGE_IMMUTABLE; ib.BindFlags = D3D11_BIND_INDEX_BUFFER;
        D3D11_SUBRESOURCE_DATA id{}; id.pSysMem = qi.data();
        if (FAILED(device_->CreateBuffer(&ib, &id, &quadIB_))) return false;

        // Unit cube (24 verts, 36 indices) with per-face normals
        struct Face { float n[3]; float u[3]; float v[3]; };
        Face faces[6] = {
            {{0,0,-1},{1,0,0},{0,1,0}}, {{0,0,1},{-1,0,0},{0,1,0}},
            {{1,0,0},{0,0,-1},{0,1,0}}, {{-1,0,0},{0,0,1},{0,1,0}},
            {{0,1,0},{1,0,0},{0,0,-1}}, {{0,-1,0},{1,0,0},{0,0,1}},
        };
        std::vector<Vertex> cv; std::vector<uint16_t> ci;
        for (auto& f : faces) {
            uint16_t base = (uint16_t)cv.size();
            float sx[4] = {-1, 1, 1, -1}, sy[4] = {-1, -1, 1, 1};
            for (int i = 0; i < 4; i++) {
                float p[3];
                for (int k = 0; k < 3; k++) p[k] = 0.5f * (f.n[k] + sx[i] * f.u[k] + sy[i] * f.v[k]);
                cv.push_back({p[0], p[1], p[2], f.n[0], f.n[1], f.n[2], 1, 1, 1, 1});
            }
            ci.insert(ci.end(), {base, uint16_t(base + 1), uint16_t(base + 2), base, uint16_t(base + 2), uint16_t(base + 3)});
        }
        D3D11_BUFFER_DESC cvb{};
        cvb.ByteWidth = (UINT)(cv.size() * sizeof(Vertex)); cvb.Usage = D3D11_USAGE_IMMUTABLE; cvb.BindFlags = D3D11_BIND_VERTEX_BUFFER;
        D3D11_SUBRESOURCE_DATA cvd{}; cvd.pSysMem = cv.data();
        if (FAILED(device_->CreateBuffer(&cvb, &cvd, &cubeVB_))) return false;
        D3D11_BUFFER_DESC cib{};
        cib.ByteWidth = (UINT)(ci.size() * sizeof(uint16_t)); cib.Usage = D3D11_USAGE_IMMUTABLE; cib.BindFlags = D3D11_BIND_INDEX_BUFFER;
        D3D11_SUBRESOURCE_DATA cid{}; cid.pSysMem = ci.data();
        return SUCCEEDED(device_->CreateBuffer(&cib, &cid, &cubeIB_));
    }

    void Upload(const Mat4& vp, const Mat4& world, Color tint, bool lit) {
        D3D11_MAPPED_SUBRESOURCE m;
        if (FAILED(ctx_->Map(cb_.Get(), 0, D3D11_MAP_WRITE_DISCARD, 0, &m))) return;
        PerDraw d{vp, world, {tint.r, tint.g, tint.b, tint.a}, {lit ? 1.0f : 0.0f, 0, 0, 0}};
        memcpy(m.pData, &d, sizeof(d));
        ctx_->Unmap(cb_.Get(), 0);
    }

    void FlushQuads() {
        if (quadVerts_.empty()) return;
        D3D11_MAPPED_SUBRESOURCE m;
        if (SUCCEEDED(ctx_->Map(quadVB_.Get(), 0, D3D11_MAP_WRITE_DISCARD, 0, &m))) {
            memcpy(m.pData, quadVerts_.data(), quadVerts_.size() * sizeof(Vertex));
            ctx_->Unmap(quadVB_.Get(), 0);
        }
        Upload(viewProj_, Mat4::Identity(), {1, 1, 1, 1}, false);
        UINT stride = sizeof(Vertex), offset = 0;
        ctx_->IASetVertexBuffers(0, 1, quadVB_.GetAddressOf(), &stride, &offset);
        ctx_->IASetIndexBuffer(quadIB_.Get(), DXGI_FORMAT_R16_UINT, 0);
        ctx_->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
        ctx_->DrawIndexed((UINT)(quadVerts_.size() / 4 * 6), 0, 0);
        quadVerts_.clear();
    }

    HWND hwnd_;
    int width_, height_;
    Mat4 viewProj_;
    std::vector<Vertex> quadVerts_;
    ComPtr<ID3D11Device> device_;
    ComPtr<ID3D11DeviceContext> ctx_;
    ComPtr<IDXGISwapChain> swap_;
    ComPtr<ID3D11RenderTargetView> rtv_;
    ComPtr<ID3D11Texture2D> depthTex_;
    ComPtr<ID3D11DepthStencilView> dsv_;
    std::vector<ShaderProgram> shaders_;
    ShaderId current_ = 0, defaultShader_ = 0;
    unsigned frame_ = 0;
    std::string lastShaderError_;
    ComPtr<ID3D11Buffer> cb_, quadVB_, quadIB_, cubeVB_, cubeIB_;
    ComPtr<ID3D11RasterizerState> raster_;
    ComPtr<ID3D11DepthStencilState> depthState_;
    ComPtr<ID3D11BlendState> blend_;
};

std::unique_ptr<Renderer> Renderer::Create(void* nativeWindowHandle, int width, int height) {
    auto r = std::make_unique<DX11Renderer>((HWND)nativeWindowHandle, width, height);
    if (!r->Init()) return nullptr;
    return r;
}

} // namespace eng
#endif
