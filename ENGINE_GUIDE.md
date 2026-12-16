# Engine Guide (paste this into a chat when asking Claude to make a game)

C++20, Windows, DirectX 11 backend (Vulkan backend planned behind the same `Renderer` interface).
2D and 3D share one loop, one ECS, one renderer interface.

## Making a game
Subclass `eng::Game`, override `OnStart/OnUpdate/OnRender/OnShutdown`, call `RunGame(game, config)` from `WinMain`.
Available inside a game: `world` (ECS), `input`, `renderer`, `quit`.

## ECS (src/ecs/World.h)
- Components are plain structs. `Entity e = world.Create();`
- `world.Add<T>(e, value)`, `Get<T>(e)`, `Has<T>(e)`, `Remove<T>(e)`, `Destroy(e)`
- `world.Each<A, B>([](Entity e, A& a, B& b) { ... });`

## Input (src/core/Input.h)
`input->Down(Key::W)`, `Pressed`, `Released`, `MouseX/MouseY`, `MouseDown(0=left,1=right)`

## Renderer (src/render/Renderer.h)
```
renderer->BeginFrame(clearColor);
renderer->SetCamera2D(viewWidth, viewHeight, center);        // orthographic, Y up
renderer->DrawQuad(pos, size, rotationRadians, color);       // batched
renderer->SetCamera3D(eye, target, fovY);                    // perspective
renderer->DrawCube(worldMatrix, color);                      // lit unit cube
renderer->EndFrame();

ShaderId toon = renderer->LoadShader("shaders/toon.shader", {{"BANDS", "4"}});  // returns 0 on failure
renderer->SetShader(toon);   // applies to following draws this frame; SetShader(0) = default; resets each BeginFrame
```
Math: `Vec2, Vec3, Color, Mat4` (row-major, left-handed, row-vector convention) in src/math/Math.h.

## Shaders (assets/shaders/*.shader, HLSL)
Shaders are files, not source strings. Format (parsed by src/render/ShaderParser.cpp):
```
#include "common.hlsli"            // before any #shader = shared by both stages; paths relative to this file
#shader vertex                    // entry defaults to VSMain
PSIn VSMain(VSIn i) { return StandardVertex(i); }
#shader pixel MyPS                // optional entry name override
float4 MyPS(PSIn i) : SV_TARGET { return i.col; }
```
- `#define/#ifdef/#pragma` lines pass through; `LoadShader(path, {{"NAME","value"}})` injects defines.
- Compiler errors report the original file and line, including inside includes.
- Edited .shader/.hlsli files hot-reload while the game runs (checked every ~30 frames). A broken edit keeps the last good shader; the error goes to the debugger output (Visual Studio "Output" window).
- Current contract: fixed vertex format (POSITION, NORMAL, COLOR) and fixed constant buffer b0 (see assets/shaders/common.hlsli: viewProj, world, tint, params.x = lit).
- Dev builds read assets from the source tree (CMake option ENGINE_DEV_ASSETS=ON), so edit assets/shaders directly. Release builds copy assets next to the exe.

## Current limits (to be built next)
Textures/sprites, text, meshes (OBJ/glTF), audio, collision/physics, scene saving, Vulkan backend.
Ask Claude to add these to the engine before using them in a game.

## Build
Windows: `cmake -B build && cmake --build build --config Release` (needs Visual Studio or MinGW + Windows SDK, 64-bit).
Run `build/Release/hello.exe`. Keys: WASD/arrows move, 1 = 2D scene, 2 = 3D scene, 3 = toon shader (3D), Esc quits.
Tests (any OS): `g++ -std=c++20 -Isrc tests/tests.cpp src/render/ShaderParser.cpp -o tests && ./tests`
