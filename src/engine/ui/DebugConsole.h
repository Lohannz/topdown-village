#pragma once

#include "engine/ui/TextRenderer.h"

#include <functional>
#include <string>
#include <vector>

namespace ue {

class Renderer;

/// Console de debug desenhado por cima do mundo.
///
/// Guarda o histórico, a linha sendo digitada e um registro de comandos.
/// O jogo decide o que cada comando faz; o console só cuida de parsing,
/// edição e desenho. Não conhece SDL: recebe texto já convertido em
/// eventos e teclas de edição explícitas.
class DebugConsole {
public:
    using CommandFn = std::function<std::string(const std::vector<std::string>&)>;

    bool init(Renderer& renderer);
    void shutdown();

    [[nodiscard]] bool isReady() const { return m_ready; }

    void registerCommand(std::string name, std::string help, CommandFn fn);

    void open();
    void close();
    void toggle();
    [[nodiscard]] bool isOpen() const { return m_open; }

    /// Acrescenta texto digitado. Só aceita ASCII imprimível.
    void typeText(const std::string& text);
    void backspace();
    void submit();

    void log(std::string text);
    void clear();

    void draw(Renderer& renderer, int width, int height, float time);

private:
    struct Entry {
        std::string name;
        std::string help;
        CommandFn fn;
    };

    [[nodiscard]] const Entry* find(const std::string& name) const;
    void execute(const std::string& line);

    TextRenderer m_text;
    std::vector<Entry> m_commands;
    std::vector<std::string> m_lines;
    std::string m_input;
    bool m_open = false;
    bool m_ready = false;
    bool m_welcomed = false;
};

} // namespace ue
