#pragma once

#include "engine/core/Color.h"
#include "engine/gfx/GL.h"
#include "engine/gfx/Image.h"

#include <string>

namespace ue {

/// Textura 2D na GPU. Pixel art usa filtro NEAREST por padrão,
/// porque qualquer interpolação visível destrói a estética.
class Texture {
public:
    Texture() = default;
    ~Texture();

    Texture(const Texture&) = delete;
    Texture& operator=(const Texture&) = delete;
    Texture(Texture&& other) noexcept;
    Texture& operator=(Texture&& other) noexcept;

    bool load(const std::string& path);
    bool fromImage(const Image& image);
    bool createSolid(const Color& color);
    void destroy();

    void bind() const;

    [[nodiscard]] unsigned int id() const { return m_texture; }
    [[nodiscard]] int width() const { return m_width; }
    [[nodiscard]] int height() const { return m_height; }
    [[nodiscard]] bool valid() const { return m_texture != 0; }

private:
    unsigned int m_texture = 0;
    int m_width = 0;
    int m_height = 0;
};

} // namespace ue
