#pragma once

#include "game/Interactable.h"

namespace ue {
class Tilemap;
}

namespace game {

/// Adaptador: representa um tile do mapa como alvo de interação.
///
/// A árvore da vila é um tile (id 8), não um `ue::Object`. O
/// `InteractableSystem` só entende `Interactable`, então esta classe
/// traduz "segurar em cima deste tile" para os ganchos start/hold/end.
///
/// Não é dona do mapa: guarda só uma referência. Quem garante que o
/// `Tilemap` vive mais é o `Game` (o mapa é membro do `World`).
class TileTarget : public Interactable {
public:
    /// Aponta para um tile existente. Chame antes de `begin()`.
    void aim(ue::Tilemap& map, int tileX, int tileY, int layer, int tileId, float duration);

    /// Só dá para interagir enquanto o tile ainda for o mesmo.
    [[nodiscard]] bool canInteract() const override;
    [[nodiscard]] float holdDuration() const override { return m_duration; }
    [[nodiscard]] const char* verb() const override { return "cortar"; }

    /// Ação: apaga o tile (a camada de baixo aparece no lugar).
    void onInteractComplete() override;

    [[nodiscard]] int tileX() const { return m_tileX; }
    [[nodiscard]] int tileY() const { return m_tileY; }

private:
    ue::Tilemap* m_map = nullptr;
    int m_tileX = -1;
    int m_tileY = -1;
    int m_layer = 0;
    int m_tileId = -1;
    float m_duration = 1.5f;
};

} // namespace game
