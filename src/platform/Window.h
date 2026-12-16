#pragma once
#ifdef _WIN32
#include <functional>
#include <string>
#include "core/Input.h"

namespace eng {

class Window {
public:
    Window(const std::string& title, int width, int height, Input* input);
    ~Window();
    bool IsValid() const { return hwnd_ != nullptr; }
    void* NativeHandle() const { return hwnd_; }
    bool PumpMessages(); // returns false when the window was closed
    void SetResizeCallback(std::function<void(int, int)> cb) { onResize_ = std::move(cb); }

private:
    static long long __stdcall WndProc(void* hwnd, unsigned msg, unsigned long long wp, long long lp);
    long long HandleMessage(unsigned msg, unsigned long long wp, long long lp);
    void* hwnd_ = nullptr;
    Input* input_;
    bool open_ = true;
    std::function<void(int, int)> onResize_;
};

} // namespace eng
#endif
