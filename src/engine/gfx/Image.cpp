#include "engine/gfx/Image.h"

#include "engine/core/Log.h"

#include <SDL3/SDL_surface.h>
#include <SDL3_image/SDL_image.h>

#include <cstring>

namespace ue {

bool loadImage(const std::string& path, Image& out) {
    SDL_Surface* raw = IMG_Load(path.c_str());
    if (raw == nullptr) {
        log::error("imagem: falha ao carregar '%s': %s", path.c_str(), SDL_GetError());
        return false;
    }

    SDL_Surface* rgba = SDL_ConvertSurface(raw, SDL_PIXELFORMAT_ABGR8888);
    SDL_DestroySurface(raw);
    if (rgba == nullptr) {
        log::error("imagem: falha ao converter '%s' para RGBA: %s", path.c_str(), SDL_GetError());
        return false;
    }

    out.width = rgba->w;
    out.height = rgba->h;
    out.pixels.resize(static_cast<std::size_t>(rgba->w) * rgba->h * 4);

    const auto* src = static_cast<const std::uint8_t*>(rgba->pixels);
    for (int y = 0; y < rgba->h; ++y) {
        std::memcpy(out.pixels.data() + static_cast<std::size_t>(y) * rgba->w * 4,
                    src + static_cast<std::size_t>(y) * rgba->pitch,
                    static_cast<std::size_t>(rgba->w) * 4);
    }

    SDL_DestroySurface(rgba);
    return true;
}

} // namespace ue
