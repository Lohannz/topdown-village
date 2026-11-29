#pragma once

#include "engine/ui/TextRenderer.h"

#include <cstddef>
#include <string>
#include <vector>

namespace ue {
class Renderer;
}

namespace game {

/// Quebra `text` em linhas de no máximo `maxColumns` caracteres.
///
/// Quebra por espaço; `\n` força uma linha nova. Palavra maior que a
/// linha inteira é cortada em pedaços para não vazar do painel.
[[nodiscard]] std::vector<std::string> wrapText(const std::string& text, std::size_t maxColumns);

/// Caixa de diálogo na parte de baixo da tela.
///
/// Não sabe quem é o NPC nem quando falar: o `Game` chama `open()` com o
/// nome e a fala já prontos e desenha enquanto `isOpen()`.
///
/// A fonte é a mesma do console (atlas ASCII). Acentos não existem no
/// atlas e viram `?`, então as falas devem ser escritas sem acento.
class DialogueBox {
public:
    bool init(ue::Renderer& renderer);
    void shutdown();

    void open(std::string speaker, std::string body);
    void close();

    [[nodiscard]] bool isOpen() const { return m_open; }
    [[nodiscard]] bool isReady() const { return m_ready; }

    /// Desenha com coordenadas de tela. Chame depois de `beginUi`.
    void draw(ue::Renderer& renderer, int width, int height);

private:
    ue::TextRenderer m_text;
    std::string m_speaker;
    std::string m_body;
    bool m_open = false;
    bool m_ready = false;
};

} // namespace game
