#include "engine/ui/DebugConsole.h"

#include "engine/gfx/Renderer.h"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstddef>
#include <exception>
#include <sstream>
#include <utility>

namespace ue {
namespace {

constexpr std::size_t kMaxHistory = 200;
constexpr std::size_t kMaxInput = 200;
constexpr float kScale = 2.0f;

std::string lower(std::string value) {
    std::transform(value.begin(), value.end(), value.begin(),
                   [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    return value;
}

std::vector<std::string> split(const std::string& line) {
    std::istringstream stream(line);
    std::vector<std::string> tokens;
    std::string token;
    while (stream >> token) {
        tokens.push_back(token);
    }
    return tokens;
}

std::string joinHelp(const std::vector<std::string>& names) {
    std::string out;
    for (const std::string& name : names) {
        if (!out.empty()) {
            out += ' ';
        }
        out += name;
    }
    return out;
}

} // namespace

bool DebugConsole::init(Renderer& renderer) {
    if (!m_text.init(renderer)) {
        return false;
    }

    m_ready = true;
    log("console pronta: digite help");
    return true;
}

void DebugConsole::shutdown() {
    m_text.shutdown();
    m_ready = false;
}

void DebugConsole::registerCommand(std::string name, std::string help, CommandFn fn) {
    m_commands.push_back({std::move(name), std::move(help), std::move(fn)});
}

void DebugConsole::open() {
    m_open = true;
    if (!m_welcomed) {
        m_welcomed = true;
        log("F1 ou ` fecha. Enter executa. Backspace apaga.");
    }
}

void DebugConsole::close() {
    m_open = false;
}

void DebugConsole::toggle() {
    if (m_open) {
        close();
    } else {
        open();
    }
}

void DebugConsole::typeText(const std::string& text) {
    for (unsigned char c : text) {
        // A fonte é ASCII. Acentos e control chars são ignorados.
        if (c < 32 || c > 126) {
            continue;
        }
        if (m_input.size() < kMaxInput) {
            m_input.push_back(static_cast<char>(c));
        }
    }
}

void DebugConsole::backspace() {
    if (!m_input.empty()) {
        m_input.pop_back();
    }
}

void DebugConsole::submit() {
    const std::string line = m_input;
    m_input.clear();

    if (line.empty()) {
        return;
    }

    log("> " + line);
    execute(line);
}

void DebugConsole::log(std::string text) {
    std::size_t start = 0;
    while (start <= text.size()) {
        const std::size_t end = text.find('\n', start);
        const std::size_t length = (end == std::string::npos) ? std::string::npos : end - start;
        m_lines.push_back(text.substr(start, length));
        if (end == std::string::npos) {
            break;
        }
        start = end + 1;
    }

    if (m_lines.size() > kMaxHistory) {
        m_lines.erase(m_lines.begin(),
                      m_lines.begin() + static_cast<std::ptrdiff_t>(m_lines.size() - kMaxHistory));
    }
}

void DebugConsole::clear() {
    m_lines.clear();
}

const DebugConsole::Entry* DebugConsole::find(const std::string& name) const {
    for (const Entry& entry : m_commands) {
        if (entry.name == name) {
            return &entry;
        }
    }
    return nullptr;
}

void DebugConsole::execute(const std::string& line) {
    const std::vector<std::string> args = split(line);
    if (args.empty()) {
        return;
    }

    const std::string name = lower(args[0]);

    if (name == "help") {
        std::vector<std::string> names;
        names.reserve(m_commands.size());
        for (const Entry& entry : m_commands) {
            names.push_back(entry.name);
        }
        std::sort(names.begin(), names.end());

        log("comandos: " + joinHelp(names));
        for (const Entry& entry : m_commands) {
            log("  " + entry.name + " - " + entry.help);
        }
        log("  clear - limpa o historico");
        log("  help - lista os comandos");
        return;
    }

    if (name == "clear") {
        clear();
        return;
    }

    const Entry* entry = find(name);
    if (entry == nullptr) {
        log("comando desconhecido: " + name);
        return;
    }

    try {
        const std::string result = entry->fn(args);
        if (!result.empty()) {
            log(result);
        }
    } catch (const std::exception& error) {
        log(std::string("erro: ") + error.what());
    }
}

void DebugConsole::draw(Renderer& renderer, int width, int height, float time) {
    if (!m_open || !m_ready) {
        return;
    }

    const float w = static_cast<float>(width);
    const float h = static_cast<float>(height);
    const float cellW = static_cast<float>(m_text.cellWidth(kScale));
    const float lineH = static_cast<float>(m_text.lineHeight(kScale));
    const float margin = 12.0f;

    const float panelH = std::min(h, std::max(lineH * 6.0f, h * 0.55f));

    renderer.drawRect({0.0f, 0.0f, w, panelH}, {8, 10, 16, 225});
    renderer.drawRect({0.0f, panelH - 2.0f, w, 2.0f}, {80, 110, 150, 255});

    m_text.drawText(renderer, "CONSOLE  F1/` FECHA  ENTER EXECUTA  BACKSPACE APAGA",
                    {margin, 6.0f}, kScale, {130, 150, 180, 255});

    const float inputY = panelH - lineH - 10.0f;
    const float firstY = 6.0f + lineH + 6.0f;

    const int maxLines = std::max(1, static_cast<int>((inputY - firstY) / lineH));
    const int first = std::max(0, static_cast<int>(m_lines.size()) - maxLines);

    float y = firstY;
    for (int i = first; i < static_cast<int>(m_lines.size()); ++i) {
        m_text.drawText(renderer, m_lines[static_cast<std::size_t>(i)], {margin, y},
                        kScale, {210, 220, 235, 255});
        y += lineH;
    }

    const int maxColumns = std::max(1, static_cast<int>((w - margin * 2.0f) / cellW));
    std::string shown = "> " + m_input;
    if (static_cast<int>(shown.size()) > maxColumns) {
        shown = shown.substr(shown.size() - static_cast<std::size_t>(maxColumns));
    }

    m_text.drawText(renderer, shown, {margin, inputY}, kScale, {255, 255, 255, 255});

    // Cursor piscando, alinhado ao fim da linha.
    if (std::fmod(time, 1.0f) < 0.6f) {
        const float cursorX = std::min(margin + static_cast<float>(shown.size()) * cellW,
                                       w - margin - cellW * 0.5f);
        renderer.drawRect({cursorX + 2.0f, inputY + 3.0f, cellW - 4.0f, lineH - 6.0f},
                          {220, 230, 255, 255});
    }
}

} // namespace ue
