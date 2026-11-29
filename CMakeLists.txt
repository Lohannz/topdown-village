cmake_minimum_required(VERSION 3.24)
project(vila-2d VERSION 0.1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
    set(CMAKE_BUILD_TYPE Debug CACHE STRING "Tipo de build" FORCE)
endif()

find_package(SDL3 CONFIG REQUIRED)
find_package(SDL3_image CONFIG REQUIRED)

set(ULTIMA_SOURCES
    src/main.cpp

    src/engine/core/Assets.cpp
    src/engine/core/Clock.cpp
    src/engine/core/GameTime.cpp
    src/engine/core/Log.cpp

    src/engine/gfx/Animator.cpp
    src/engine/gfx/Camera.cpp
    src/engine/gfx/GL.cpp
    src/engine/gfx/Image.cpp
    src/engine/gfx/Material.cpp
    src/engine/gfx/Mesh.cpp
    src/engine/gfx/Renderer.cpp
    src/engine/gfx/Shader.cpp
    src/engine/gfx/SpriteSheet.cpp
    src/engine/gfx/Texture.cpp

    src/engine/platform/Input.cpp
    src/engine/platform/Screenshot.cpp
    src/engine/platform/Window.cpp

    src/engine/ui/BitmapFont.cpp
    src/engine/ui/DebugConsole.cpp
    src/engine/ui/TextRenderer.cpp

    src/engine/scene/Character.cpp
    src/engine/scene/Npc.cpp
    src/engine/scene/Prop.cpp
    src/engine/scene/Tilemap.cpp
    src/engine/scene/Tmx.cpp
    src/engine/scene/World.cpp
    src/engine/thirdparty/tinixml2.cpp
    
    src/game/Game.cpp
    src/game/DayNight.cpp
    src/game/DialogueBox.cpp
    src/game/InteractableSystem.cpp
    src/game/Player.cpp
    src/game/TileTarget.cpp
    src/game/Village.cpp
    src/game/NpcTarget.cpp
)

add_executable(vila-2d ${ULTIMA_SOURCES})

target_include_directories(vila-2d PRIVATE
    "${CMAKE_CURRENT_SOURCE_DIR}/src"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/engine/thirdparty"
)

target_compile_definitions(vila-2d PRIVATE
    SDL_MAIN_HANDLED
    UE_ASSET_DIR="${CMAKE_CURRENT_SOURCE_DIR}/assets"
)

target_link_libraries(vila-2d PRIVATE SDL3::SDL3 SDL3_image::SDL3_image)

# OpenGL é carregado em runtime, mas as funções de GL 1.1 (glClear, glDrawElements,
# glTexImage2D...) continuam vindo da biblioteca do sistema.
if(WIN32)
    target_link_libraries(vila-2d PRIVATE opengl32)
endif()

if(MSVC)
    target_compile_options(vila-2d PRIVATE /W4 /permissive-)
else()
    target_compile_options(vila-2d PRIVATE -Wall -Wextra -Wpedantic)
endif()

# Copia as DLLs do MinGW para o lado do executável, para rodar direto
# da pasta de build sem mexer no PATH.
if(WIN32)
    foreach(runtime_dll SDL3 SDL3_image)
        find_file(${runtime_dll}_DLL
            NAMES ${runtime_dll}.dll
            PATHS "${CMAKE_CXX_COMPILER}/../"
            NO_DEFAULT_PATH
        )
        if(${runtime_dll}_DLL)
            add_custom_command(TARGET vila-2d POST_BUILD
                COMMAND ${CMAKE_COMMAND} -E copy_if_different
                        "${${runtime_dll}_DLL}" "$<TARGET_FILE_DIR:vila-2d>"
                COMMENT "Copiando ${runtime_dll}.dll"
            )
        endif()
    endforeach()
endif()
