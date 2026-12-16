// Sample game: a 2D scene with a moving square, plus a spinning 3D cube. Press 1 for 2D, 2 for 3D, 3 to toggle toon shading (shaders/toon.shader).
#include <windows.h>
#include "core/App.h"

using namespace eng;

struct Transform { Vec3 pos; float rot = 0; };
struct Velocity  { Vec2 v; };
struct Sprite    { Vec2 size{1, 1}; Color color; };

class HelloGame : public Game {
public:
    void OnStart() override {
        toon = renderer->LoadShader("shaders/toon.shader", {{"BANDS", "4"}});
        player = world.Create();
        world.Add<Transform>(player, {{0, 0, 0}, 0});
        world.Add<Sprite>(player, {{1.5f, 1.5f}, {0.2f, 0.8f, 1.0f, 1}});

        for (int i = 0; i < 5; i++) {
            Entity e = world.Create();
            world.Add<Transform>(e, {{-6.0f + i * 3.0f, 3.0f, 0}, 0});
            world.Add<Sprite>(e, {{1, 1}, {1.0f, 0.4f + i * 0.12f, 0.3f, 1}});
            world.Add<Velocity>(e, {{0, -1.0f - i * 0.4f}});
        }
    }

    void OnUpdate(float dt) override {
        time += dt;
        if (input->Pressed(Key::Escape)) quit = true;
        if (input->Pressed(Key::Num1)) mode3D = false;
        if (input->Pressed(Key::Num2)) mode3D = true;
        if (input->Pressed(Key::Num3)) useToon = !useToon;

        auto& t = world.Get<Transform>(player);
        float speed = 6.0f * dt;
        if (input->Down(Key::A) || input->Down(Key::Left))  t.pos.x -= speed;
        if (input->Down(Key::D) || input->Down(Key::Right)) t.pos.x += speed;
        if (input->Down(Key::W) || input->Down(Key::Up))    t.pos.y += speed;
        if (input->Down(Key::S) || input->Down(Key::Down))  t.pos.y -= speed;
        t.rot += dt;

        world.Each<Transform, Velocity>([&](Entity, Transform& tr, Velocity& v) {
            tr.pos.y += v.v.y * dt;
            if (tr.pos.y < -5) tr.pos.y = 5;
            tr.rot += dt * 2;
        });
    }

    void OnRender() override {
        renderer->BeginFrame({0.08f, 0.09f, 0.13f, 1});
        if (!mode3D) {
            renderer->SetCamera2D(16, 9);
            world.Each<Transform, Sprite>([&](Entity, Transform& t, Sprite& s) {
                renderer->DrawQuad(t.pos, s.size, t.rot, s.color);
            });
        } else {
            renderer->SetCamera3D({4, 3, -6}, {0, 0, 0});
            if (useToon) renderer->SetShader(toon);
            Mat4 w = Mat4::RotationY(time) * Mat4::RotationX(time * 0.5f);
            renderer->DrawCube(w, {0.9f, 0.5f, 0.2f, 1});
            renderer->DrawCube(Mat4::Scale({0.5f, 0.5f, 0.5f}) * Mat4::Translation({2, 0, 0}), {0.3f, 0.8f, 0.4f, 1});
        }
        renderer->EndFrame();
    }

    Entity player = NullEntity;
    float time = 0;
    bool mode3D = false;
    bool useToon = false;
    ShaderId toon = 0;
};

int WINAPI WinMain(HINSTANCE, HINSTANCE, LPSTR, int) {
    HelloGame game;
    AppConfig cfg;
    cfg.title = "Engine - Hello";
    return RunGame(game, cfg);
}
