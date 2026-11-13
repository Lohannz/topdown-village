#include "engine/platform/Screenshot.h"

#include "engine/core/Log.h"

#include <SDL3/SDL_surface.h>
#include <SDL3_image/SDL_image.h>

#include <cstdint>
#include <vector>

namespace ue {

bool captureFrame(int width, int height, const std::string& path) {
    if (width <= 0 || height <= 0) {
        log::error("screenshot: dimensoes invalidas");
        return false;
    }

    std::vector<std::uint8_t> pixels(static_cast<std::size_t>(width) * height * 4);
    glPixelStorei(GL_PACK_ALIGNMENT, 1);
    glReadPixels(0, 0, width, height, GL_RGBA, GL_UNSIGNED_BYTE, pixels.data());

    // O OpenGL entrega de baixo para cima; o PNG espera de cima para baixo.
    std::vector<std::uint8_t> flipped(pixels.size());
    const auto stride = static_cast<std::size_t>(width) * 4;
    for (int y = 0; y < height; ++y) {
        const std::size_t source = static_cast<std::size_t>(height - 1 - y) * stride;
        std::copy(pixels.begin() + static_cast<std::ptrdiff_t>(source),
                  pixels.begin() + static_cast<std::ptrdiff_t>(source + stride),
                  flipped.begin() + static_cast<std::ptrdiff_t>(static_cast<std::size_t>(y) * stride));
    }

    SDL_Surface* surface = SDL_CreateSurfaceFrom(width, height, SDL_PIXELFORMAT_ABGR8888,
                                                 flipped.data(), static_cast<int>(stride));
    if (surface == nullptr) {
        log::error("screenshot: falha ao criar surface: %s", SDL_GetError());
        return false;
    }

    const bool saved = IMG_SavePNG(surface, path.c_str());
    SDL_DestroySurface(surface);

    if (!saved) {
        log::error("screenshot: falha ao salvar '%s': %s", path.c_str(), SDL_GetError());
        return false;
    }

    log::info("screenshot: %s (%dx%d)", path.c_str(), width, height);
    return true;
}

} // namespace ue
