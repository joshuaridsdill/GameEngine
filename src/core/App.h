#pragma once
#include <memory>
#include <string>
#include "core/Input.h"
#include "ecs/World.h"
#include "render/Renderer.h"

namespace eng {

struct AppConfig {
    std::string title = "Game";
    int width = 1280;
    int height = 720;
};

// Subclass this to make a game. Engine owns the window, loop, renderer, input and the ECS world.
class Game {
public:
    virtual ~Game() = default;
    virtual void OnStart() {}
    virtual void OnUpdate(float /*dt*/) {}   // fixed-step-friendly variable dt, in seconds
    virtual void OnRender() {}           // issue draw calls via renderer
    virtual void OnShutdown() {}

    World world;
    Input* input = nullptr;
    Renderer* renderer = nullptr;
    bool quit = false;
};

// Runs the game. Returns the process exit code.
int RunGame(Game& game, const AppConfig& config);

} // namespace eng
