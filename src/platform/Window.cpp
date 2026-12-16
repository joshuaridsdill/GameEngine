#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#include <windowsx.h>
#include "platform/Window.h"

namespace eng {

static const wchar_t* kClassName = L"EngineWindowClass";

Window::Window(const std::string& title, int width, int height, Input* input) : input_(input) {
    HINSTANCE inst = GetModuleHandleW(nullptr);
    WNDCLASSEXW wc{};
    wc.cbSize = sizeof(wc);
    wc.style = CS_HREDRAW | CS_VREDRAW;
    wc.lpfnWndProc = reinterpret_cast<WNDPROC>(&Window::WndProc);
    wc.hInstance = inst;
    wc.hCursor = LoadCursor(nullptr, IDC_ARROW);
    wc.lpszClassName = kClassName;
    RegisterClassExW(&wc);

    RECT rect{0, 0, width, height};
    AdjustWindowRect(&rect, WS_OVERLAPPEDWINDOW, FALSE);

    int len = MultiByteToWideChar(CP_UTF8, 0, title.c_str(), -1, nullptr, 0);
    std::wstring wtitle(len, L'\0');
    MultiByteToWideChar(CP_UTF8, 0, title.c_str(), -1, wtitle.data(), len);

    hwnd_ = CreateWindowExW(0, kClassName, wtitle.c_str(), WS_OVERLAPPEDWINDOW,
                            CW_USEDEFAULT, CW_USEDEFAULT, rect.right - rect.left, rect.bottom - rect.top,
                            nullptr, nullptr, inst, this);
    if (hwnd_) ShowWindow((HWND)hwnd_, SW_SHOW);
}

Window::~Window() { if (hwnd_) DestroyWindow((HWND)hwnd_); }

bool Window::PumpMessages() {
    MSG msg;
    while (PeekMessageW(&msg, nullptr, 0, 0, PM_REMOVE)) {
        if (msg.message == WM_QUIT) open_ = false;
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
    }
    return open_;
}

long long __stdcall Window::WndProc(void* hwnd, unsigned msg, unsigned long long wp, long long lp) {
    HWND h = (HWND)hwnd;
    if (msg == WM_NCCREATE) {
        auto* cs = reinterpret_cast<CREATESTRUCTW*>(lp);
        SetWindowLongPtrW(h, GWLP_USERDATA, (LONG_PTR)cs->lpCreateParams);
    }
    auto* self = reinterpret_cast<Window*>(GetWindowLongPtrW(h, GWLP_USERDATA));
    if (self) {
        // hwnd_ isn't assigned until CreateWindowEx returns, so set it here for early messages.
        if (!self->hwnd_) self->hwnd_ = hwnd;
        return self->HandleMessage(msg, wp, lp);
    }
    return DefWindowProcW(h, msg, wp, lp);
}

long long Window::HandleMessage(unsigned msg, unsigned long long wp, long long lp) {
    HWND h = (HWND)hwnd_;
    switch (msg) {
        case WM_CLOSE:   PostQuitMessage(0); return 0;
        case WM_DESTROY: return 0;
        case WM_SIZE:    if (onResize_ && wp != SIZE_MINIMIZED) onResize_(LOWORD(lp), HIWORD(lp)); return 0;
        case WM_KEYDOWN: case WM_SYSKEYDOWN: input_->SetKey((int)wp, true);  return 0;
        case WM_KEYUP:   case WM_SYSKEYUP:   input_->SetKey((int)wp, false); return 0;
        case WM_MOUSEMOVE: input_->SetMouse((float)GET_X_LPARAM(lp), (float)GET_Y_LPARAM(lp)); return 0;
        case WM_LBUTTONDOWN: input_->SetMouseButton(0, true);  return 0;
        case WM_LBUTTONUP:   input_->SetMouseButton(0, false); return 0;
        case WM_RBUTTONDOWN: input_->SetMouseButton(1, true);  return 0;
        case WM_RBUTTONUP:   input_->SetMouseButton(1, false); return 0;
    }
    return DefWindowProcW(h, msg, (WPARAM)wp, (LPARAM)lp);
}

} // namespace eng
#endif
