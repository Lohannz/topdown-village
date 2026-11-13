#include "engine/gfx/Texture.h"

#include "engine/core/Log.h"

#include <utility>

namespace ue {

Texture::~Texture() { destroy(); }

Texture::Texture(Texture&& other) noexcept
    : m_texture(other.m_texture), m_width(other.m_width), m_height(other.m_height) {
    other.m_texture = 0;
    other.m_width = 0;
    other.m_height = 0;
}

Texture& Texture::operator=(Texture&& other) noexcept {
    if (this != &other) {
        destroy();
        m_texture = other.m_texture;
        m_width = other.m_width;
        m_height = other.m_height;
        other.m_texture = 0;
        other.m_width = 0;
        other.m_height = 0;
    }
    return *this;
}

bool Texture::load(const std::string& path) {
    Image image;
    if (!loadImage(path, image)) {
        return false;
    }
    return fromImage(image);
}

bool Texture::fromImage(const Image& image) {
    if (!image.valid()) {
        log::error("textura: imagem vazia");
        return false;
    }

    destroy();
    glGenTextures(1, &m_texture);
    glBindTexture(GL_TEXTURE_2D, m_texture);

    // Pixel art: sem mipmap, sem filtro, sem wrap repetido.
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);

    glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, image.width, image.height, 0,
                 GL_RGBA, GL_UNSIGNED_BYTE, image.pixels.data());

    m_width = image.width;
    m_height = image.height;
    return true;
}

bool Texture::createSolid(const Color& color) {
    Image image;
    image.width = 1;
    image.height = 1;
    image.pixels = {color.r, color.g, color.b, color.a};
    return fromImage(image);
}

void Texture::destroy() {
    if (m_texture != 0) {
        glDeleteTextures(1, &m_texture);
        m_texture = 0;
    }
    m_width = 0;
    m_height = 0;
}

void Texture::bind() const {
    // Unidade 0: o renderizador 2D usa uma textura por material e
    // nunca precisa de multitextura.
    glBindTexture(GL_TEXTURE_2D, m_texture);
}

} // namespace ue
