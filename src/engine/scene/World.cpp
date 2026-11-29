#include "engine/scene/World.h"

#include "engine/core/Log.h"
#include "engine/platform/Input.h"
#include "engine/scene/Object.h"

#include <algorithm>
#include <cmath>
#include <utility>

namespace ue {

bool World::load(const std::string& mapPath, const std::string& tilesetPath, const std::string& rulesPath,
                 Renderer& renderer) {
    if (!m_tilemap.load(mapPath, tilesetPath, rulesPath, renderer)) {
        return false;
    }

    // Os obstáculos estáticos pertencem ao mapa anterior: uma casa nova
    // não herda a pegada da antiga.
    m_staticColliders.clear();

    m_camera.setWorldBounds(m_tilemap.worldBounds());
    return true;
}

void World::add(std::unique_ptr<Object> object) {
    if (object == nullptr) {
        return;
    }
    m_objects.push_back(std::move(object));
}

void World::clearObjects() {
    m_objects.erase(std::remove_if(m_objects.begin(), m_objects.end(),
                                   [this](const std::unique_ptr<Object>& object) {
                                       return object.get() != m_player;
                                   }),
                    m_objects.end());

    // A ordem de desenho é reconstruída no próximo update, mas limpar
    // evita desenhar um ponteiro que já foi destruído neste frame.
    m_drawOrder.clear();
}

void World::update(float dt) {
    // O relógio avança antes dos objetos: todos veem o mesmo horário
    // neste passo fixo.
    m_time.advance(dt);

    for (auto& object : m_objects) {
        object->update(dt, *this);
    }

    // Reconstruir a ordem de desenho é barato com poucos objetos e
    // elimina qualquer chance de ordem estagnada.
    m_drawOrder.clear();
    m_drawOrder.reserve(m_objects.size());
    for (auto& object : m_objects) {
        if (object->visible) {
            m_drawOrder.push_back(object.get());
        }
    }

    std::stable_sort(m_drawOrder.begin(), m_drawOrder.end(),
                     [](const Object* a, const Object* b) { return a->depth() < b->depth(); });
}

void World::draw(Renderer& renderer) {
    m_tilemap.draw(renderer, m_camera.visibleRect());

    for (Object* object : m_drawOrder) {
        object->draw(renderer);
    }
}

bool World::canOccupy(const Rect& box) const {
    const int tile = m_tilemap.tileSize();
    if (tile <= 0) {
        return false;
    }

    const int minX = static_cast<int>(std::floor(box.x / tile));
    const int minY = static_cast<int>(std::floor(box.y / tile));
    const int maxX = static_cast<int>(std::floor((box.right() - 0.001f) / tile));
    const int maxY = static_cast<int>(std::floor((box.bottom() - 0.001f) / tile));

    for (int y = minY; y <= maxY; ++y) {
        for (int x = minX; x <= maxX; ++x) {
            if (m_tilemap.solidAt(x, y)) {
                return false;
            }
        }
    }

    // Obstáculos que não são tile: a pegada de uma casa, o tronco de uma
    // árvore. Ficam fora do tilemap porque o desenho é maior que a
    // colisão e não alinha com a grade.
    for (const Rect& solid : m_staticColliders) {
        if (solid.intersects(box)) {
            return false;
        }
    }
    return true;
}

Vec2 World::moveWithCollision(const Rect& box, const Vec2& delta) const {
    Vec2 position = box.position();
    Vec2 applied{0.0f, 0.0f};

    // Percorrer em passos de 1 pixel impede atravessar paredes em
    // velocidades altas e dá o deslizamento na parede de graça.
    const auto slide = [&](float amount, bool horizontal) {
        if (amount == 0.0f) {
            return;
        }
        const float direction = amount > 0.0f ? 1.0f : -1.0f;
        float remaining = std::fabs(amount);

        while (remaining > 0.0001f) {
            const float step = std::min(1.0f, remaining);
            Rect candidate{position, box.size()};
            if (horizontal) {
                candidate.x += step * direction;
            } else {
                candidate.y += step * direction;
            }

            if (!canOccupy(candidate)) {
                break;
            }

            if (horizontal) {
                position.x += step * direction;
                applied.x += step * direction;
            } else {
                position.y += step * direction;
                applied.y += step * direction;
            }
            remaining -= step;
        }
    };

    slide(delta.x, true);
    slide(delta.y, false);
    return applied;
}

} // namespace ue
