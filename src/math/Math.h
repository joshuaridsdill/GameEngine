#pragma once
#include <cmath>

namespace eng {

struct Vec2 {
    float x = 0, y = 0;
    Vec2 operator+(Vec2 o) const { return {x + o.x, y + o.y}; }
    Vec2 operator-(Vec2 o) const { return {x - o.x, y - o.y}; }
    Vec2 operator*(float s) const { return {x * s, y * s}; }
    float Length() const { return std::sqrt(x * x + y * y); }
};

struct Vec3 {
    float x = 0, y = 0, z = 0;
    Vec3 operator+(Vec3 o) const { return {x + o.x, y + o.y, z + o.z}; }
    Vec3 operator-(Vec3 o) const { return {x - o.x, y - o.y, z - o.z}; }
    Vec3 operator*(float s) const { return {x * s, y * s, z * s}; }
    float Dot(Vec3 o) const { return x * o.x + y * o.y + z * o.z; }
    Vec3 Cross(Vec3 o) const { return {y * o.z - z * o.y, z * o.x - x * o.z, x * o.y - y * o.x}; }
    float Length() const { return std::sqrt(Dot(*this)); }
    Vec3 Normalized() const { float l = Length(); return l > 0 ? *this * (1.0f / l) : Vec3{}; }
};

struct Color { float r = 1, g = 1, b = 1, a = 1; };

// Row-major 4x4, row-vector convention (v * M), matches DirectX.
struct Mat4 {
    float m[4][4] = {{1,0,0,0},{0,1,0,0},{0,0,1,0},{0,0,0,1}};

    static Mat4 Identity() { return {}; }

    Mat4 operator*(const Mat4& o) const {
        Mat4 r;
        for (int i = 0; i < 4; i++)
            for (int j = 0; j < 4; j++) {
                r.m[i][j] = 0;
                for (int k = 0; k < 4; k++) r.m[i][j] += m[i][k] * o.m[k][j];
            }
        return r;
    }

    static Mat4 Translation(Vec3 t) { Mat4 r; r.m[3][0] = t.x; r.m[3][1] = t.y; r.m[3][2] = t.z; return r; }
    static Mat4 Scale(Vec3 s) { Mat4 r; r.m[0][0] = s.x; r.m[1][1] = s.y; r.m[2][2] = s.z; return r; }
    static Mat4 RotationZ(float a) {
        Mat4 r; float c = std::cos(a), s = std::sin(a);
        r.m[0][0] = c; r.m[0][1] = s; r.m[1][0] = -s; r.m[1][1] = c; return r;
    }
    static Mat4 RotationY(float a) {
        Mat4 r; float c = std::cos(a), s = std::sin(a);
        r.m[0][0] = c; r.m[0][2] = -s; r.m[2][0] = s; r.m[2][2] = c; return r;
    }
    static Mat4 RotationX(float a) {
        Mat4 r; float c = std::cos(a), s = std::sin(a);
        r.m[1][1] = c; r.m[1][2] = s; r.m[2][1] = -s; r.m[2][2] = c; return r;
    }
    // Left-handed, depth 0..1 (DirectX / Vulkan-style clip space).
    static Mat4 Ortho(float l, float r_, float b, float t, float zn, float zf) {
        Mat4 r;
        r.m[0][0] = 2.0f / (r_ - l); r.m[1][1] = 2.0f / (t - b); r.m[2][2] = 1.0f / (zf - zn);
        r.m[3][0] = (l + r_) / (l - r_); r.m[3][1] = (t + b) / (b - t); r.m[3][2] = zn / (zn - zf);
        return r;
    }
    static Mat4 Perspective(float fovY, float aspect, float zn, float zf) {
        Mat4 r{}; for (auto& row : r.m) for (float& v : row) v = 0;
        float yS = 1.0f / std::tan(fovY * 0.5f);
        r.m[0][0] = yS / aspect; r.m[1][1] = yS;
        r.m[2][2] = zf / (zf - zn); r.m[2][3] = 1.0f; r.m[3][2] = -zn * zf / (zf - zn);
        return r;
    }
    static Mat4 LookAt(Vec3 eye, Vec3 target, Vec3 up) {
        Vec3 z = (target - eye).Normalized();
        Vec3 x = up.Cross(z).Normalized();
        Vec3 y = z.Cross(x);
        Mat4 r;
        r.m[0][0] = x.x; r.m[0][1] = y.x; r.m[0][2] = z.x;
        r.m[1][0] = x.y; r.m[1][1] = y.y; r.m[1][2] = z.y;
        r.m[2][0] = x.z; r.m[2][1] = y.z; r.m[2][2] = z.z;
        r.m[3][0] = -x.Dot(eye); r.m[3][1] = -y.Dot(eye); r.m[3][2] = -z.Dot(eye);
        return r;
    }
};

} // namespace eng
