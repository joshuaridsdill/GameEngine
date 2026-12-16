cmake_minimum_required(VERSION 3.20)
project(Engine LANGUAGES CXX)
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

option(ENGINE_BACKEND_DX11 "Build the DirectX 11 backend" ON)
option(ENGINE_DEV_ASSETS "Load assets from the source tree so edited shaders hot-reload" ON)
option(ENGINE_BACKEND_VULKAN "Build the Vulkan backend (added later)" OFF)

file(GLOB_RECURSE ENGINE_SRC CONFIGURE_DEPENDS src/core/*.cpp src/ecs/*.cpp src/render/*.cpp)
if(WIN32)
  file(GLOB PLATFORM_SRC CONFIGURE_DEPENDS src/platform/*.cpp)
endif()

add_library(engine STATIC ${ENGINE_SRC} ${PLATFORM_SRC})
target_include_directories(engine PUBLIC src)
if(ENGINE_DEV_ASSETS)
  target_compile_definitions(engine PUBLIC ENGINE_ASSET_DIR="${CMAKE_SOURCE_DIR}/assets")
endif()

if(WIN32 AND ENGINE_BACKEND_DX11)
  target_compile_definitions(engine PUBLIC ENGINE_DX11)
  target_link_libraries(engine PUBLIC d3d11 dxgi d3dcompiler)
endif()

if(WIN32)
  add_executable(hello WIN32 games/hello/main.cpp)
  target_link_libraries(hello PRIVATE engine)
  add_custom_command(TARGET hello POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy_directory ${CMAKE_SOURCE_DIR}/assets $<TARGET_FILE_DIR:hello>/assets)
endif()

# Platform-independent unit tests (ECS, math) - build anywhere
add_executable(engine_tests tests/tests.cpp src/render/ShaderParser.cpp)
target_include_directories(engine_tests PRIVATE src)
