#pragma once

#include "engine/gfx/Renderer.h"
#include "engine/core/Clock.h"
#include "engine/platform/Input.h"
#include "engine/platform/Window.h"
#include "engine/scene/World.h"
#include "engine/ui/DebugConsole.h"
#include "game/InteractableSystem.h"
#include "game/TileTarget.h"
#include "game/NpcTarget.h"
#include "game/DialogueBox.h"
#include "game/Village.h"

#include <string>
#include <vector>

namespace game {

struct Options {
    /// Se > 0, roda apenas N frames e fecha. Usado para testes.
    int maxFrames = 0;
    /// Se não vazio, grava um PNG do último frame renderizado.
    std::string screenshotPath;
    /// Desliga o vsync (útil junto de maxFrames).
    bool vsync = true;
    /// Teto de frames por segundo (0 = sem teto; o vsync decide).
    int fps = 0;
    /// Roda as verificações de colisão e sai, sem abrir a janela para o usuário.
    bool selfTest = false;
    /// Hora inicial de debug (0..24). Negativo usa o valor da cena.
    float startHour = -1.0f;
    /// Multiplicador do relógio em relação ao ritmo da cena (1 = normal).
    float timeScale = 1.0f;
    /// Abre o console de debug ao iniciar (usado em teste/screenshot).
    bool showConsole = false;
    /// Comandos executados no console logo após a inicialização.
    std::vector<std::string> startupCommands;
};

/// Dono do ciclo de vida: janela, renderizador, input, mundo e cena.
///
/// A ordem dos membros abaixo é intencional. Eles são destruídos na ordem
/// inversa de declaração (`Village`, `World`, `Input`, `Renderer`,
/// `Window`), então o mundo e seus materiais morrem antes do renderizador
/// que forneceu shader e textura.
class Game {
public:
    bool init(const Options& options);
    bool run(const Options& options);

private:
    void step(float dt);
    void render();
    bool runSelfTest();
    void registerConsoleCommands();

    ue::Window m_window;
    ue::Renderer m_renderer;
    ue::DebugConsole m_console;
    ue::Input m_input;
    ue::World m_world;
    Village m_village;
    ue::Clock m_clock;

    float m_fpsTimer = 0.0f;
    float m_fps = 0.0f;
    int m_fpsFrames = 0;
    /// Teto de frames por segundo em vigor (0 = sem teto). O comando
    /// `fps` muda em tempo real.
    int m_fpsCap = 0;
    int m_width = 1280;
    int m_height = 720;
    bool m_paused = false;
    float m_backspaceTimer = 0.0f;
    /// Ajuste de temperatura da luz: -1 frio, 0 neutro, +1 quente.
    float m_warmth = 0.0f;
    /// Mira de depuração no tile sob o cursor (comando `cursor`).
    bool m_showCursor = false;
    /// Segurar clique para interagir (alvo + tempo). O estado mora no
    /// sistema; o Game só traduz mouse em begin/end.
    InteractableSystem m_interaction;
    /// Alvo reutilizável: aponta para o tile que está sendo segurado.
    TileTarget m_tileTarget;
    NpcTarget m_npcTarget;
    /// Caixa de diálogo: só desenha; quem manda abrir é o clique no NPC.
    DialogueBox m_dialogue;
    /// Porta já disparada? Desarma ao entrar numa, rearma ao sair.
    bool m_doorArmed = true;
};

} // namespace game
