#include "game/DialogueBox.h"

#include "engine/gfx/Renderer.h"

#include <algorithm>
#include <cmath>
#include <utility>

namespace game {
namespace {

constexpr float kScale = 2.0f;
constexpr float kHintScale = 1.5f;
constexpr float kMargin = 24.0f;
constexpr float kPadding = 16.0f;
constexpr float kNameGap = 8.0f;
constexpr float kBorder = 2.0f;

constexpr ue::Color kPanel{10, 12, 20, 230};
constexpr ue::Color kBorderTop{120, 150, 200, 255};
constexpr ue::Color kBorderBottom{50, 65, 90, 255};
constexpr ue::Color kName{255, 214, 110, 255};
constexpr ue::Color kBody{235, 240, 248, 255};
constexpr ue::Color kHint{130, 145, 170, 255};

} // namespace

std::vector<std::string> wrapText(const std::string& text, std::size_t maxColumns) {
    std::vector<std::string> lines;
    if (maxColumns == 0) {
        return lines;
    }

    std::string line;
    const auto flush = [&lines, &line]() {
        lines.push_back(line);
        line.clear();
    };

    std::size_t pos = 0;
    while (pos < text.size()) {
        const char c = text[pos];
        if (c == '\n') {
            flush();
            ++pos;
            continue;
        }
        if (c == ' ') {
            ++pos;
            continue;
        }

        // Consome uma palavra (até espaço, quebra de linha ou fim).
        std::size_t end = pos;
        while (end < text.size() && text[end] != ' ' && text[end] != '\n') {
            ++end;
        }

        // Palavra maior que a linha: parte em pedaços do tamanho da linha.
        std::size_t piece = pos;
        while (end - piece > maxColumns) {
            if (!line.empty()) {
                flush();
            }
            lines.push_back(text.substr(piece, maxColumns));
            piece += maxColumns;
        }

        const std::size_t remaining = end - piece;
        if (remaining > 0) {
            const std::size_t needed = line.empty() ? remaining : line.size() + 1 + remaining;
            if (needed > maxColumns) {
                flush();
            }
            if (!line.empty()) {
                line.push_back(' ');
            }
            line += text.substr(piece, remaining);
        }

        pos = end;
    }

    if (!line.empty()) {
        lines.push_back(line);
    }
    return lines;
}

bool DialogueBox::init(ue::Renderer& renderer) {
    if (!m_text.init(renderer)) {
        return false;
    }
    m_ready = true;
    return true;
}

void DialogueBox::shutdown() {
    m_text.shutdown();
    m_ready = false;
    m_open = false;
}

void DialogueBox::open(std::string speaker, std::string body) {
    m_speaker = std::move(speaker);
    m_body = std::move(body);
    m_open = true;
}

void DialogueBox::close() {
    m_open = false;
}

void DialogueBox::draw(ue::Renderer& renderer, int width, int height) {
    if (!m_open || !m_ready) {
        return;
    }

    const float cellW = static_cast<float>(m_text.cellWidth(kScale));
    const float lineH = static_cast<float>(m_text.lineHeight(kScale));

    const float panelW = std::max(0.0f, static_cast<float>(width) - kMargin * 2.0f);
    const float textW = std::max(cellW, panelW - kPadding * 2.0f);
    const auto columns = static_cast<std::size_t>(std::floor(textW / cellW));

    const std::vector<std::string> body = wrapText(m_body, columns);
    const float bodyH = static_cast<float>(std::max<std::size_t>(1, body.size())) * lineH;
    const float panelH = kPadding * 2.0f + lineH + kNameGap + bodyH;
    const float panelY = static_cast<float>(height) - panelH - kMargin;

    // Fundo e bordas: a linha de cima separa do mundo, a de baixo dá
    // peso. Tudo em `beginUi`, então não recebe a luz do dia.
    renderer.drawRect({kMargin, panelY, panelW, panelH}, kPanel);
    renderer.drawRect({kMargin, panelY, panelW, kBorder}, kBorderTop);
    renderer.drawRect({kMargin, panelY + panelH - kBorder, panelW, kBorder}, kBorderBottom);

    const float textX = kMargin + kPadding;
    const float nameY = panelY + kPadding;
    m_text.drawText(renderer, m_speaker, {textX, nameY}, kScale, kName);

    const std::string hint = "CLIQUE OU ESC";
    const float hintW = static_cast<float>(m_text.measureWidth(hint, kHintScale));
    m_text.drawText(renderer, hint, {kMargin + panelW - kPadding - hintW, nameY + 4.0f},
                    kHintScale, kHint);

    float y = nameY + lineH + kNameGap;
    for (const std::string& line : body) {
        m_text.drawText(renderer, line, {textX, y}, kScale, kBody);
        y += lineH;
    }
}

} // namespace game
