#include "engine/gfx/Renderer.h"

#include "engine/core/Assets.h"
#include "engine/core/Log.h"

#include <algorithm>

namespace ue {
namespace {

Color multiply(const Color& a, const Color& b) {
    const auto scale = [](std::uint8_t x, std::uint8_t y) -> std::uint8_t {
        return static_cast<std::uint8_t>((static_cast<int>(x) * static_cast<int>(y)) / 255);
    };
    return {scale(a.r, b.r), scale(a.g, b.g), scale(a.b, b.b), scale(a.a, b.a)};
}

} // namespace

bool Renderer::init(int maxQuads) {
    if (!m_shader.loadFromFiles(assets::path("shaders/sprite.vert"), assets::path("shaders/sprite.frag"))) {
        log::error("renderer: falha ao carregar os shaders de sprite");
        return false;
    }

    if (!m_white.createSolid(Color::white())) {
        log::error("renderer: falha ao criar a textura branca");
        return false;
    }

    if (!m_mesh.createBatch(maxQuads)) {
        log::error("renderer: falha ao criar o lote de quads");
        return false;
    }

    m_batch.reserve(static_cast<std::size_t>(maxQuads) * 4);
    m_default = Material(&m_shader, &m_white);
    m_current = m_default;

    glDisable(GL_DEPTH_TEST);
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);

    log::info("renderer: lote de %d quads pronto (%d bufs)", maxQuads, 1);
    return true;
}

void Renderer::shutdown() {
    m_mesh.destroy();
    m_shader.destroy();
    m_white.destroy();
}

void Renderer::begin(const Camera& camera, float time, const Color& ambient) {
    m_time = time;
    m_ambient = ambient;
    m_projection = camera.viewProjection();
    m_tilt = camera.tilt();
    m_batch.clear();
    m_current = m_default;
    m_drawCalls = 0;
    m_sprites = 0;
    m_open = true;
}

void Renderer::clear(const Color& color) {
    glClearColor(static_cast<float>(color.r) / 255.0f,
                 static_cast<float>(color.g) / 255.0f,
                 static_cast<float>(color.b) / 255.0f,
                 static_cast<float>(color.a) / 255.0f);
    glClear(GL_COLOR_BUFFER_BIT);
}

void Renderer::beginUi(int width, int height) {
    // Fecha o lote do mundo antes de trocar projeção e luz.
    flush();

    m_projection = Mat4::ortho(0.0f, static_cast<float>(width),
                               static_cast<float>(height), 0.0f);
    m_ambient = Color::white();
    m_current = m_default;
    m_tilt = 1.0f;
}

void Renderer::drawSprite(const Material& material, const Rect& destination, const Rect& uv,
                          const Color& tint) {
    drawSpriteFlags(material, destination, uv, 0, tint);
}

void Renderer::drawSpriteFlags(const Material& material, const Rect& destination, const Rect& uv,
                               int flags, const Color& tint) {
    if (!m_open) {
        return;
    }

    // Lote cheio: descarrega e continua.
    if (m_batch.size() + 4 > m_batch.capacity()) {
        flush();
    }

    if (!m_current.compatibleWith(material)) {
        flush();
        m_current = material;
    }

    pushQuadFlags(destination, uv, flags, multiply(material.tint(), tint));
}

void Renderer::drawSpriteUpright(const Material& material, const Rect& destination, const Rect& uv,
                                 const Color& tint) {
    drawSpriteUprightFlags(material, destination, uv, 0, tint);
}

void Renderer::drawSpriteUprightFlags(const Material& material, const Rect& destination,
                                      const Rect& uv, int flags, const Color& tint) {
    if (m_tilt >= 1.0f) {
        drawSpriteFlags(material, destination, uv, flags, tint);
        return;
    }

    // A projeção multiplica o Y por `tilt`. Para o sprite terminar com a
    // altura original na tela, ele precisa de `h / tilt` no mundo. A
    // base fica onde estava: o pé do personagem não se move.
    const float height = destination.h / m_tilt;
    const float y = destination.y + destination.h - height;
    drawSpriteFlags(material, {destination.x, y, destination.w, height}, uv, flags, tint);
}

void Renderer::drawRect(const Rect& destination, const Color& color) {
    drawSprite(m_default, destination, {0.0f, 0.0f, 1.0f, 1.0f}, color);
}

void Renderer::pushQuad(const Rect& dst, const Rect& uv, const Color& color) {
    pushQuadFlags(dst, uv, 0, color);
}

void Renderer::pushQuadFlags(const Rect& dst, const Rect& uv, int flags, const Color& color) {
    const Vec2 tl{dst.x, dst.y};
    const Vec2 tr{dst.right(), dst.y};
    const Vec2 br{dst.right(), dst.bottom()};
    const Vec2 bl{dst.x, dst.bottom()};

    // Cantos em coordenadas locais da célula (0..1), na ordem do quad.
    Vec2 corners[4] = {{0.0f, 0.0f}, {1.0f, 0.0f}, {1.0f, 1.0f}, {0.0f, 1.0f}};
    for (Vec2& corner : corners) {
        if ((flags & 4) != 0) {
            corner = {corner.y, corner.x}; // diagonal: troca u/v
        }
        if ((flags & 1) != 0) {
            corner.x = 1.0f - corner.x;
        }
        if ((flags & 2) != 0) {
            corner.y = 1.0f - corner.y;
        }
    }

    const Vec2 positions[4] = {tl, tr, br, bl};
    for (int i = 0; i < 4; ++i) {
        m_batch.push_back({positions[i],
                           {uv.x + corners[i].x * uv.w, uv.y + corners[i].y * uv.h},
                           color});
    }
    ++m_sprites;
}

void Renderer::flush() {
    if (m_batch.empty()) {
        return;
    }

    m_current.shader()->bind();
    m_current.shader()->setMat4("uProjection", m_projection);
    m_current.shader()->setInt("uTexture", 0);
    m_current.shader()->setFloat("uTime", m_time);
    m_current.shader()->setColor("uAmbient", m_ambient);
    if (m_current.texture() != nullptr) {
        m_current.texture()->bind();
    }

    m_mesh.upload(m_batch.data(), static_cast<int>(m_batch.size()));
    m_mesh.draw(static_cast<int>(m_batch.size()));
    m_mesh.unbind();

    ++m_drawCalls;
    m_batch.clear();
}

void Renderer::end() {
    flush();
    m_open = false;
}

} // namespace ue
