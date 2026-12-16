#pragma once
#include <array>

namespace eng {

enum class Key : int {
    Left = 0x25, Up, Right, Down,           // VK codes
    Space = 0x20, Escape = 0x1B, Enter = 0x0D, Shift = 0x10, Ctrl = 0x11,
    A = 'A', B, C, D, E, F, G, H, I, J, K, L, M, N, O, P, Q, R, S, T, U, V, W, X, Y, Z,
    Num0 = '0', Num1, Num2, Num3, Num4, Num5, Num6, Num7, Num8, Num9,
};

class Input {
public:
    bool Down(Key k) const { return cur_[(int)k]; }
    bool Pressed(Key k) const { return cur_[(int)k] && !prev_[(int)k]; }
    bool Released(Key k) const { return !cur_[(int)k] && prev_[(int)k]; }
    float MouseX() const { return mx_; }
    float MouseY() const { return my_; }
    bool MouseDown(int button) const { return mouse_[button]; }

    // Called by the platform layer
    void SetKey(int vk, bool down) { if (vk >= 0 && vk < 256) cur_[vk] = down; }
    void SetMouse(float x, float y) { mx_ = x; my_ = y; }
    void SetMouseButton(int b, bool down) { if (b >= 0 && b < 3) mouse_[b] = down; }
    void EndFrame() { prev_ = cur_; }

private:
    std::array<bool, 256> cur_{}, prev_{};
    std::array<bool, 3> mouse_{};
    float mx_ = 0, my_ = 0;
};

} // namespace eng
