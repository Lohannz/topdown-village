#pragma once

#include "game/Interactable.h"

#include <string>

namespace ue {
class Npc;
class World;
}

namespace game {

class NpcTarget : public Interactable {
public:
    /// Aponta para um npc. Chame antes de `begin()`.
    void aim(ue::Npc& npc, ue::World& world);

    /// Só dá para interagir se o alvo ainda vale: npc no mapa, jogador
    /// por perto e ainda sobrou fala para hoje.
    [[nodiscard]] bool canInteract() const override;
    [[nodiscard]] float holdDuration() const override { return 0.0f; }
    [[nodiscard]] const char* verb() const override { return "falar"; }

    /// Motivo da recusa em texto, ou `nullptr` quando pode falar.
    /// Existe para o `Game` poder avisar o jogador: o
    /// `InteractableSystem::begin` recusa em silêncio.
    [[nodiscard]] const char* blockReason() const;

    /// Ainda há fala não usada hoje? O limite diário é o tamanho de
    /// `Npc::lines()`: cada fala é dita uma vez por dia.
    [[nodiscard]] bool hasLineToday() const;

    /// Ação: imprime a fala atual e avança o contador do dia.
    void onInteractComplete() override;

    /// Quem falou e o que foi dito na última interação. Vazio antes da
    /// primeira fala; o `aim()` limpa. O `Game` usa isso para abrir a
    /// caixa de diálogo sem conhecer o NPC.
    [[nodiscard]] const std::string& speaker() const { return m_speaker; }
    [[nodiscard]] const std::string& lastLine() const { return m_said; }


private:
    ue::Npc* m_npc = nullptr;
    ue::World* m_world = nullptr;
    /// Quantas falas já foram usadas hoje (não é índice circular: para
    /// no fim da lista e só volta a zero no dia seguinte).
    int m_line = 0;
    /// Dia em que `m_line` foi zerado pela última vez.
    int m_day = 0;
    std::string m_speaker;
    std::string m_said;
};

} // namespace game
