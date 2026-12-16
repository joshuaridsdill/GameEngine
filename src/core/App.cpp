#include "core/App.h"
#ifdef _WIN32
#include "platform/Window.h"
#include <chrono>

namespace eng {

int RunGame(Game& game, const AppConfig& config) {
    Input input;
    Window window(config.title, config.width, config.height, &input);
    if (!window.IsValid()) return 1;

    auto renderer = Renderer::Create(window.NativeHandle(), config.width, config.height);
    if (!renderer) return 2;

    window.SetResizeCallback([&](int w, int h) { if (w > 0 && h > 0) renderer->Resize(w, h); });

    game.input = &input;
    game.renderer = renderer.get();
    game.OnStart();

    using Clock = std::chrono::steady_clock;
    auto last = Clock::now();
    while (!game.quit && window.PumpMessages()) {
        auto now = Clock::now();
        float dt = std::chrono::duration<float>(now - last).count();
        last = now;
        if (dt > 0.1f) dt = 0.1f; // avoid huge steps after a stall

        game.OnUpdate(dt);
        game.OnRender();
        input.EndFrame();
    }

    game.OnShutdown();
    return 0;
}

} // namespace eng
#endif
