#include "game/Game.h"

#include "engine/core/Clock.h"
#include "engine/core/GameTime.h"
#include "engine/core/Log.h"
#include "engine/platform/Screenshot.h"
#include "engine/scene/Character.h"
#include "engine/scene/Npc.h"
#include "engine/scene/Object.h"
#include "game/DayNight.h"

#include <SDL3/SDL_timer.h>

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <stdexcept>
#include <string>
#include <vector>

namespace game {
namespace {
constexpr float kFixedStep = 1.0f / 60.0f;
constexpr int kMaxStepsPerFrame = 5;
constexpr float kCameraSmoothing = 9.0f;
/// Nomes nas regras do atlas (`assets/tiles/<atlas>.rules`). O id
/// numérico é local ao atlas e muda quando a arte é redesenhada, então o
/// jogo pergunta pelo nome em vez de fixar número no código.
constexpr const char* kTreeName = "tree";
/// Tempo segurando para derrubar uma árvore.
constexpr float kBreakSeconds = 1.5f;

/// "Um passo" = tile vizinho (as 8 casas ao redor, diagonal incluída).
/// `from` é um ponto do mundo (aqui, o centro do collider do jogador).
bool inReach(const ue::Vec2& from, int tileX, int tileY, int tileSize) {
    const float tile = static_cast<float>(tileSize);
    const int fromX = static_cast<int>(std::floor(from.x / tile));
    const int fromY = static_cast<int>(std::floor(from.y / tile));
    return std::abs(tileX - fromX) <= 1 && std::abs(tileY - fromY) <= 1;
}
} // namespace

bool Game::init(const Options& options) {
    if (!m_window.create("Vila 2D", m_width, m_height, options.vsync)) {
        return false;
    }

    if (!m_renderer.init()) {
        ue::log::error("jogo: falha ao iniciar o renderizador");
        return false;
    }

    m_width = m_window.width();
    m_height = m_window.height();
    m_world.camera().setViewport(m_width, m_height);

    if (!m_village.build(m_world, m_input, m_renderer)) {
        ue::log::error("jogo: falha ao montar a vila");
        return false;
    }

    m_world.time().setTimeScale(options.timeScale);

    // Teto de FPS do `--fps` (0 = sem teto). O comando `fps` muda em
    // tempo real; `init` só semeia o valor inicial.
    m_fpsCap = std::max(0, options.fps);

    if (options.startHour >= 0.0f) {
        m_world.time().setMinutesOfDay(static_cast<double>(options.startHour) * 60.0);
    }

    if (!m_dialogue.init(m_renderer)) {
        ue::log::error("jogo: caixa de dialogo indisponivel (fonte nao carregou)");
    }

    if (!m_console.init(m_renderer)) {
        ue::log::error("jogo: console de debug indisponivel (fonte nao carregou)");
    } else {
        registerConsoleCommands();

        if (options.showConsole || !options.startupCommands.empty()) {
            m_console.open();
            m_window.setTextInput(true);
        }

        for (const std::string& command : options.startupCommands) {
            m_console.typeText(command);
            m_console.submit();
        }
    }

    return true;
}

void Game::step(float dt) {
    m_world.update(dt);

    // Porta é evento de borda: dispara na transição "estava fora ->
    // pisou". Sem isso, uma chegada que caísse numa porta (ou um
    // `enter` que falhasse) rodaria a 60 passos por segundo.
    if (const auto* player = static_cast<ue::Character*>(m_world.player())) {
        const int tile = m_world.tilemap().tileSize();
        const int tx = static_cast<int>(player->feet().x / tile);
        const int ty = static_cast<int>((player->feet().y - 1.0f) / tile);

        // A porta é dado do mapa: no `.tmx` vem de um objeto `door`
        // (`to_map`/`to_x`/`to_y`); nos mapas antigos, da tabela
        // estática `kDoors`. Nenhum tile precisa se chamar "door".
        const Entrance* target = m_village.doorAt(m_village.mapId(), tx, ty);

        if (target != nullptr && m_doorArmed) {
            m_doorArmed = false; // rearma quando sair de cima de uma porta
            // O alvo da interação pode ser um NPC do mapa antigo, que
            // `Village::enter` destrói. Cancela antes de trocar.
            m_interaction.cancel();
            m_dialogue.close();

            // Cópia: `target` aponta para a lista de portas do mapa
            // atual, que `enter` recria no meio do caminho.
            const Entrance destination = *target;
            m_village.enter(m_world, m_renderer, destination);
        } else if (target == nullptr) {
            m_doorArmed = true;
        }
    }

    // Se o alvo do hold deixar de valer (jogador andou, NPC saiu de
    // alcance), cancela. Árvore é tile e usa o alcance do Game; os
    // outros alvos respondem por conta própria.
    if (Interactable* target = m_interaction.target()) {
        const ue::Object* player = m_world.player();
        const ue::Vec2 from = player != nullptr ? player->collider().center() : ue::Vec2{};
        if (target == &m_tileTarget) {
            if (!inReach(from, m_tileTarget.tileX(), m_tileTarget.tileY(),
                         m_world.tilemap().tileSize())) {
                ue::log::info("longe da arvore: hold cancelado");
                m_interaction.cancel();
            }
        } else if (!target->canInteract()) {
            ue::log::info("alvo saiu de alcance: interacao cancelada");
            m_interaction.cancel();
        }
    }

    m_interaction.tick(dt);   // pausa a simulação → pausa o hold
    // O relógio só sinaliza o fim do dia; a transição é decisão do jogo.
    // Aqui ela é imediata, mas o ponto natural para resumo/save é este.
    if (m_world.time().dayEnded()) {
        ue::log::info("fim do dia %d as 02:00", m_world.time().day());
        m_world.time().beginNextDay();
        ue::log::info("inicio do dia %d as 06:00", m_world.time().day());
    }
}

void Game::registerConsoleCommands() {
    const auto timeText = [this]() {
        const ue::GameTime& time = m_world.time();
        char buffer[160];
        std::snprintf(buffer, sizeof(buffer), "Dia %d  %02d:%02d  (%.1f min, escala %.2fx)",
                      time.day(), time.hour(), time.minute(), time.rawMinutes(), time.timeScale());
        return std::string(buffer);
    };

    m_console.registerCommand("time", "mostra dia, hora e escala", [timeText](const std::vector<std::string>&) {
        return timeText();
    });

    m_console.registerCommand("hour", "hour <h>: pula para a hora h (0..26)",
                             [this, timeText](const std::vector<std::string>& args) {
                                 if (args.size() < 2) {
                                     return std::string("uso: hour <h>");
                                 }
                                 const double hour = std::stod(args[1]);
                                 if (hour < 0.0 || hour > 26.0) {
                                     return std::string("hora fora de 0..26");
                                 }
                                 m_world.time().setMinutesOfDay(hour * 60.0);
                                 return timeText();
                             });

    m_console.registerCommand("timescale", "timescale <x>: acelera o relogio",
                             [this, timeText](const std::vector<std::string>& args) {
                                 if (args.size() < 2) {
                                     return std::string("uso: timescale <x>");
                                 }
                                 const double scale = std::stod(args[1]);
                                 if (scale <= 0.0) {
                                     return std::string("a escala deve ser > 0");
                                 }
                                 m_world.time().setTimeScale(scale);
                                 return timeText();
                             });

    m_console.registerCommand("nextday", "avanca para o dia seguinte",
                             [this, timeText](const std::vector<std::string>&) {
                                 m_world.time().beginNextDay();
                                 return timeText();
                             });

    // Fecha o console. No jogo é o mesmo que F1; com `--cmd` é o que
    // permite tirar a sobreposição antes de uma captura de tela.
    m_console.registerCommand("close", "fecha o console",
                             [this](const std::vector<std::string>&) {
                                 m_console.close();
                                 m_window.setTextInput(false);
                                 m_backspaceTimer = 0.0f;
                                 return std::string("console fechado");
                             });

    m_console.registerCommand("pause", "pausa/retoma a simulacao",
                             [this](const std::vector<std::string>&) {
                                 m_paused = !m_paused;
                                 return std::string(m_paused ? "simulacao pausada" : "simulacao rodando");
                             });

    m_console.registerCommand("speed", "speed <px/s>: velocidade do jogador",
                             [this](const std::vector<std::string>& args) {
                                 if (args.size() < 2) {
                                     return std::string("uso: speed <px/s>");
                                 }
                                 auto* player = static_cast<ue::Character*>(m_world.player());
                                 if (player == nullptr) {
                                     return std::string("sem jogador");
                                 }
                                 const float speed = std::stof(args[1]);
                                 player->setSpeed(speed);
                                 char buffer[64];
                                 std::snprintf(buffer, sizeof(buffer), "velocidade: %.1f px/s", speed);
                                 return std::string(buffer);
                             });

    m_console.registerCommand("pos", "mostra a posicao do jogador",
                             [this](const std::vector<std::string>&) {
                                 auto* player = static_cast<ue::Character*>(m_world.player());
                                 if (player == nullptr) {
                                     return std::string("sem jogador");
                                 }
                                 char buffer[128];
                                 std::snprintf(buffer, sizeof(buffer), "sprite %.1f,%.1f  pes %.1f,%.1f",
                                               player->position.x, player->position.y,
                                               player->feet().x, player->feet().y);
                                 return std::string(buffer);
                             });

    m_console.registerCommand("tp", "tp <tileX> <tileY>: teleporta o jogador",
                             [this](const std::vector<std::string>& args) {
                                 if (args.size() < 3) {
                                     return std::string("uso: tp <tileX> <tileY>");
                                 }
                                 auto* player = static_cast<ue::Character*>(m_world.player());
                                 if (player == nullptr) {
                                     return std::string("sem jogador");
                                 }
                                 const int tileX = std::stoi(args[1]);
                                 const int tileY = std::stoi(args[2]);
                                 if (tileX < 0 || tileY < 0 || tileX >= m_world.tilemap().width() ||
                                     tileY >= m_world.tilemap().height()) {
                                     return std::string("fora do mapa");
                                 }
                                 const float size = static_cast<float>(m_world.tilemap().tileSize());
                                 m_dialogue.close();
                                 player->setFeet({static_cast<float>(tileX) * size + size * 0.5f,
                                                  static_cast<float>(tileY) * size + size});
                                 return m_world.canOccupy(player->collider())
                                            ? std::string("teleportado")
                                            : std::string("teleportado (aviso: tile solido)");
                             });

    m_console.registerCommand("map", "map <nome>: troca de mapa",
                             [this](const std::vector<std::string>& args) {
                                 if (args.size() < 2) {
                                     return std::string("uso: map <village|house>");
                                 }
                                 // O alvo do hold aponta para um tile do
                                 // mapa antigo: cancela antes de trocar.
                                 m_interaction.cancel();
                                 m_dialogue.close();
                                 if (!m_village.enter(m_world, m_renderer, args[1])) {
                                     return "mapa desconhecido: " + args[1];
                                 }
                                 return "mapa: " + m_village.mapId();
                             });

    // Atalho de teste: abre a caixa sem depender do mouse. Respeita as
    // mesmas regras do clique (alcance e fala do dia).
    m_console.registerCommand("talk", "talk <nome>: fala com o npc (teste da caixa)",
                             [this](const std::vector<std::string>& args) {
                                 if (args.size() < 2) {
                                     return std::string("uso: talk <nome>");
                                 }
                                 for (const auto& object : m_world.objects()) {
                                     auto* npc = dynamic_cast<ue::Npc*>(object.get());
                                     if (npc == nullptr || npc->name() != args[1]) {
                                         continue;
                                     }
                                     m_npcTarget.aim(*npc, m_world);
                                     if (const char* reason = m_npcTarget.blockReason()) {
                                         return npc->name() + ": " + reason;
                                     }
                                     m_interaction.begin(&m_npcTarget);
                                     if (!m_npcTarget.lastLine().empty()) {
                                         m_dialogue.open(m_npcTarget.speaker(),
                                                         m_npcTarget.lastLine());
                                     }
                                     return "falando com " + npc->name();
                                 }
                                 return "npc nao encontrado: " + args[1];
                             });

    m_console.registerCommand("stats", "mostra draw calls, sprites e fps",
                             [this](const std::vector<std::string>&) {
                                 char buffer[128];
                                 std::snprintf(buffer, sizeof(buffer), "%d draw calls  %d sprites  %.0f fps",
                                               m_renderer.drawCalls(), m_renderer.spritesDrawn(), m_fps);
                                 return std::string(buffer);
                             });

    m_console.registerCommand("fps", "fps [n]: limita os quadros por segundo (0 = sem teto)",
                             [this](const std::vector<std::string>& args) {
                                 if (args.size() >= 2) {
                                     try {
                                         m_fpsCap = std::max(0, std::stoi(args[1]));
                                     } catch (const std::exception&) {
                                         return std::string("uso: fps [n]  (0 = sem teto)");
                                     }
                                 }
                                 if (m_fpsCap == 0) {
                                     return std::string("fps: sem teto (o vsync decide)");
                                 }
                                 return "fps: teto de " + std::to_string(m_fpsCap);
                             });

    m_console.registerCommand("ambient", "mostra a cor ambiente",
                             [this](const std::vector<std::string>&) {
                                 const ue::Color c = game::ambientAt(m_world.time(), m_warmth);
                                 char buffer[128];
                                 std::snprintf(buffer, sizeof(buffer), "ambiente %d %d %d (warmth %.2f)",
                                               static_cast<int>(c.r), static_cast<int>(c.g),
                                               static_cast<int>(c.b), m_warmth);
                                 return std::string(buffer);
                             });

    m_console.registerCommand("warmth", "warmth <x>: ajusta a luz (-1 frio .. 1 quente)",
                             [this](const std::vector<std::string>& args) {
                                 if (args.size() < 2) {
                                     char buffer[64];
                                     std::snprintf(buffer, sizeof(buffer), "warmth atual: %.2f", m_warmth);
                                     return std::string(buffer);
                                 }

                                 const float warmth = std::stof(args[1]);
                                 if (warmth < -1.0f || warmth > 1.0f) {
                                     return std::string("warmth deve estar entre -1 e 1");
                                 }
                                 m_warmth = warmth;

                                 char buffer[64];
                                 std::snprintf(buffer, sizeof(buffer), "warmth: %.2f", m_warmth);
                                 return std::string(buffer);
                             });

    m_console.registerCommand("mouse", "mostra a posicao do mouse (tela e mundo)",
                             [this](const std::vector<std::string>&) {
                                 const ue::Vec2 screen = m_input.mousePosition();
                                 const ue::Vec2 world = m_world.camera().screenToWorld(screen);
                                 char buffer[160];
                                 std::snprintf(buffer, sizeof(buffer),
                                               "mouse tela %.0f,%.0f  mundo %.1f,%.1f",
                                               screen.x, screen.y, world.x, world.y);
                                 return std::string(buffer);
                             });

    m_console.registerCommand("cursor", "liga/desliga a mira no tile sob o cursor",
                             [this](const std::vector<std::string>&) {
                                 m_showCursor = !m_showCursor;
                                 return std::string(m_showCursor ? "mira ligada" : "mira desligada");
                             });
}

void Game::render() {
    m_world.camera().setViewport(m_width, m_height);

    m_renderer.begin(m_world.camera(), static_cast<float>(m_clock.total()),
                     game::ambientAt(m_world.time(), m_warmth));
    m_renderer.clear(ue::Color{18, 16, 24, 255});
    m_world.draw(m_renderer);

    // Prova de que o mouse chega em coordenadas de tela e vira mundo:
    // destaca o tile sob o cursor. Ferramenta de depuração, não gameplay.
    if (m_showCursor) {
        const ue::Vec2 screen = m_input.mousePosition();
        const ue::Vec2 world = m_world.camera().screenToWorld(screen);

        const int tileSize = m_world.tilemap().tileSize();
        const int tileX = static_cast<int>(std::floor(world.x / static_cast<float>(tileSize)));
        const int tileY = static_cast<int>(std::floor(world.y / static_cast<float>(tileSize)));

        const ue::Vec2 topLeft = m_world.camera().worldToScreen(
            {static_cast<float>(tileX * tileSize), static_cast<float>(tileY * tileSize)});
        const float zoom = m_world.camera().zoom();
        const float width = static_cast<float>(tileSize) * zoom;
        const float height = static_cast<float>(tileSize) * zoom * m_world.camera().tilt();

        m_renderer.beginUi(m_width, m_height);
        m_renderer.drawRect({topLeft.x, topLeft.y, width, height}, ue::Color{255, 255, 0, 90});
    }

    // Barra de progresso do hold. `progress()` é 0 quando não há alvo,
    // então isso some sozinho ao soltar ou ao completar.
    const float progress = m_interaction.progress();
    if (progress > 0.0f) {
        const int tileSize = m_world.tilemap().tileSize();
        const ue::Vec2 topLeft = m_world.camera().worldToScreen(
            {static_cast<float>(m_tileTarget.tileX() * tileSize),
             static_cast<float>(m_tileTarget.tileY() * tileSize)});
        const float barWidth = static_cast<float>(tileSize) * m_world.camera().zoom();
        const float barHeight = 6.0f;
        const float barY = topLeft.y - barHeight - 4.0f;

        m_renderer.beginUi(m_width, m_height);
        m_renderer.drawRect({topLeft.x, barY, barWidth, barHeight}, ue::Color{0, 0, 0, 180});
        m_renderer.drawRect({topLeft.x, barY, barWidth * progress, barHeight},
                            ue::Color{120, 220, 120, 255});
    }

    // A caixa de diálogo fica acima do mundo e abaixo do console, que é
    // ferramenta de depuração e deve cobrir tudo.
    if (m_dialogue.isOpen()) {
        m_renderer.beginUi(m_width, m_height);
        m_dialogue.draw(m_renderer, m_width, m_height);
    }

    if (m_console.isReady() && m_console.isOpen()) {
        m_renderer.beginUi(m_width, m_height);
        m_console.draw(m_renderer, m_width, m_height, static_cast<float>(m_clock.total()));
    }

    m_renderer.end();
}

bool Game::run(const Options& options) {
    if (options.selfTest) {
        return runSelfTest();
    }

    float accumulator = 0.0f;
    int frame = 0;

    while (m_window.pumpEvents()) {
        m_input.update();
        const float delta = m_clock.tick();
        // Início do orçamento deste frame, para o teto de FPS no fim.
        const auto frameStart = std::chrono::steady_clock::now();


        // Com a caixa aberta, o clique só fecha: o mesmo clique não deve
        // iniciar outra interação.
        if (m_input.mousePressed(ue::MouseButton::Left) && !m_console.isOpen() &&
            m_dialogue.isOpen()) {
            m_dialogue.close();
        } else if (m_input.mousePressed(ue::MouseButton::Left) && !m_console.isOpen()) {
            const ue::Vec2 world = m_world.camera().screenToWorld(m_input.mousePosition());
            const ue::Vec2 mouse = m_input.mousePosition();
            const int tileSize = m_world.tilemap().tileSize();
            const int tileX = static_cast<int>(std::floor(world.x / static_cast<float>(tileSize)));
            const int tileY = static_cast<int>(std::floor(world.y / static_cast<float>(tileSize)));

            // O alcance é medido do collider do jogador, não do sprite:
            // o sprite é alto, o collider é a caixa dos pés.
            const ue::Object* player = m_world.player();
            const ue::Vec2 reachFrom = player != nullptr ? player->collider().center() : world;

            // NPC é objeto, não tile: o alvo é o sprite sob o cursor.
            // Vem antes do tile para um NPC em cima de grama não ser
            // confundido com o terreno.
            bool hitNpc = false;
            for (const auto& object : m_world.objects()) {
                if (object.get() == player) {
                    continue;
                }
                auto* npc = dynamic_cast<ue::Npc*>(object.get());
                if (npc == nullptr ||
                    !m_world.camera().uprightScreenRect(npc->bounds()).contains(mouse)) {
                    continue;
                }

                m_npcTarget.aim(*npc, m_world);
                if (const char* reason = m_npcTarget.blockReason()) {
                    // O `begin()` recusa em silêncio; o aviso é aqui.
                    ue::log::info("%s: %s", npc->name().c_str(), reason);
                } else {
                    m_interaction.begin(&m_npcTarget);
                    if (!m_npcTarget.lastLine().empty()) {
                        m_dialogue.open(m_npcTarget.speaker(), m_npcTarget.lastLine());
                    }
                }
                hitNpc = true;
                break;
            }

            // Árvore é tile, então procuramos de cima para baixo na pilha
            // de camadas. Se achar, o hold começa nela.
            if (!hitNpc) {
                // Um tile "em pé" é desenhado acima da própria célula,
                // então o clique pode cair na célula de cima. Testa a
                // célula clicada e a de baixo, preferindo a da frente.
                const float tilt = m_world.camera().tilt();
                const float extra = static_cast<float>(tileSize) * (1.0f / tilt - 1.0f);
                bool hitTree = false;

                for (int dy = 1; dy >= 0 && !hitTree; --dy) {
                    const int ty = tileY + dy;
                    const ue::Rect box{static_cast<float>(tileX * tileSize),
                                       static_cast<float>(ty * tileSize) - extra,
                                       static_cast<float>(tileSize),
                                       static_cast<float>(tileSize) + extra};
                    if (!box.contains(world)) {
                        continue;
                    }

                    for (int layer = m_world.tilemap().layerCount() - 1; layer >= 0; --layer) {
                        // O id da árvore é local ao atlas da camada, então
                        // perguntamos por camada em vez de comparar com 8.
                        const int treeId = m_world.tilemap().tileIdByName(kTreeName, layer);
                        if (treeId < 0 || m_world.tilemap().tileAt(tileX, ty, layer) != treeId) {
                            continue;
                        }
                        if (!inReach(reachFrom, tileX, ty, tileSize)) {
                            ue::log::info("arvore em %d,%d esta longe: chegue ao lado", tileX, ty);
                            hitTree = true;
                            break;
                        }
                        m_tileTarget.aim(m_world.tilemap(), tileX, ty, layer, treeId, kBreakSeconds);
                        m_interaction.begin(&m_tileTarget);
                        ue::log::info("segurando arvore em %d,%d", tileX, ty);
                        hitTree = true;
                        break;
                    }
                }
            }
        }

        if (m_input.mouseReleased(ue::MouseButton::Left)) {
            m_interaction.end();
        }
        


        // O console consome texto e teclas de edição; o jogador não anda
        // enquanto ele estiver aberto.
        const std::vector<std::string> textInput = m_window.takeTextInput();
        if (m_console.isReady()) {
            const bool toggle = m_input.pressed(ue::Key::F1) ||
                                (!m_console.isOpen() && m_input.pressed(ue::Key::Grave));

            if (toggle) {
                m_console.toggle();
                m_window.setTextInput(m_console.isOpen());
            }

            if (m_console.isOpen()) {
                if (m_input.pressed(ue::Key::Escape)) {
                    m_console.close();
                    m_window.setTextInput(false);
                    m_backspaceTimer = 0.0f;
                } else {
                    // Backspace com repetição: apagar uma linha longa não
                    // exige soltar e apertar a tecla dezenas de vezes.
                    if (m_input.pressed(ue::Key::Backspace)) {
                        m_console.backspace();
                        m_backspaceTimer = -0.30f;
                    } else if (m_input.down(ue::Key::Backspace)) {
                        m_backspaceTimer += delta;
                        while (m_backspaceTimer >= 0.04f) {
                            m_console.backspace();
                            m_backspaceTimer -= 0.04f;
                        }
                    } else {
                        m_backspaceTimer = 0.0f;
                    }

                    if (m_input.pressed(ue::Key::Enter)) {
                        m_console.submit();
                    }
                    for (const std::string& chunk : textInput) {
                        m_console.typeText(chunk);
                    }
                }
            } else if (m_input.pressed(ue::Key::Escape)) {
                if (m_dialogue.isOpen()) {
                    m_dialogue.close();
                } else {
                    m_window.requestClose();
                }
            }
        } else if (m_input.pressed(ue::Key::Escape)) {
            if (m_dialogue.isOpen()) {
                m_dialogue.close();
            } else {
                m_window.requestClose();
            }
        }

        // Espaço/Enter também fecham a caixa, como "avançar" de diálogo.
        if (!m_console.isOpen() && m_dialogue.isOpen() &&
            (m_input.pressed(ue::Key::Space) || m_input.pressed(ue::Key::Enter))) {
            m_dialogue.close();
        }

        m_world.setInputCaptured((m_console.isReady() && m_console.isOpen()) ||
                                 m_dialogue.isOpen());

        if (m_window.wasResized()) {
            m_width = m_window.width();
            m_height = m_window.height();
            m_window.clearResizedFlag();
        }

        // Passo fixo: a simulação não muda de comportamento com o framerate.
        accumulator += delta;
        if (m_paused) {
            // Evita "catch-up" quando a simulação voltar.
            accumulator = 0.0f;
        } else {
            int steps = 0;
            while (accumulator >= kFixedStep && steps < kMaxStepsPerFrame) {
                step(kFixedStep);
                accumulator -= kFixedStep;
                ++steps;
            }
        }

        if (ue::Object* player = m_world.player()) {
            const ue::Vec2 focus = player->position + player->size * 0.5f;
            m_world.camera().follow(focus, delta, kCameraSmoothing);
        }

        render();

        // Diagnóstico no título: FPS e draw calls, sem precisar de UI.
        m_fpsTimer += delta;
        ++m_fpsFrames;
        if (m_fpsTimer >= 0.5f) {
            m_fps = static_cast<float>(m_fpsFrames) / m_fpsTimer;
            char title[192];
            std::snprintf(title, sizeof(title),
                          "Vila 2D | Dia %d %02d:%02d | %.0f fps | %d draw calls | %d sprites%s",
                          m_world.time().day(), m_world.time().hour(), m_world.time().minute(),
                          m_fps, m_renderer.drawCalls(), m_renderer.spritesDrawn(),
                          m_paused ? " | pausado" : "");
            m_window.setTitle(title);
            m_fpsTimer = 0.0f;
            m_fpsFrames = 0;
        }

        if (!options.screenshotPath.empty() && options.maxFrames > 0 &&
            frame + 1 >= options.maxFrames) {
            ue::captureFrame(m_width, m_height, options.screenshotPath);
        }

        m_window.swapBuffers();

        // Teto de FPS: espera o que sobrou do orçamento do frame. O
        // `m_clock` conta essa espera no delta do próximo frame, então a
        // simulação enxerga o passo certo (e não um delta artificial).
        // `SDL_DelayPrecise` evita o estouro de ~15 ms do sleep comum.
        if (m_fpsCap > 0) {
            const auto budget =
                std::chrono::duration_cast<std::chrono::nanoseconds>(
                    std::chrono::duration<double>(1.0 / static_cast<double>(m_fpsCap)));
            const auto now = std::chrono::steady_clock::now();
            const auto remaining =
                std::chrono::duration_cast<std::chrono::nanoseconds>(frameStart + budget - now);
            if (remaining.count() > 0) {
                SDL_DelayPrecise(static_cast<Uint64>(remaining.count()));
            }
        }

        ++frame;
        if (options.maxFrames > 0 && frame >= options.maxFrames) {
            break;
        }
    }

    ue::log::info("ultimo frame: %d draw calls, %d sprites",
                  m_renderer.drawCalls(), m_renderer.spritesDrawn());

    m_dialogue.shutdown();
    m_console.shutdown();
    m_renderer.shutdown();
    return true;
}

bool Game::runSelfTest() {
    struct Check {
        const char* name;
        bool passed;
    };

    std::vector<Check> checks;
    ue::Object* player = m_world.player();

    checks.push_back({"jogador existe", player != nullptr});
    if (player == nullptr) {
        for (const Check& check : checks) {
            ue::log::error("teste '%s': %s", check.name, check.passed ? "ok" : "FALHOU");
        }
        return false;
    }

    const ue::Rect start = player->collider();
    checks.push_back({"spawn e uma area livre", m_world.canOccupy(start)});

    // Fora do mapa conta como parede.
    checks.push_back({"borda do mapa e solida",
                      m_world.tilemap().solidAt(-1, -1) && m_world.tilemap().solidAt(0, 0)});

    // Deslocamento livre deve ser aplicado integralmente.
    const ue::Vec2 freeMove = m_world.moveWithCollision(start, {32.0f, 0.0f});
    checks.push_back({"andar 32px em area livre nao perde distancia",
                      std::fabs(freeMove.x - 32.0f) < 0.01f && std::fabs(freeMove.y) < 0.01f});

    // Empurrar muito para a esquerda: a mata na borda oeste tem que barrar.
    const ue::Vec2 blockedMove = m_world.moveWithCollision(start, {-4000.0f, 0.0f});
    checks.push_back({"parede interrompe o deslocamento", blockedMove.x > -4000.0f});

    const ue::Rect afterBlocked = start.offset(blockedMove);
    checks.push_back({"caixa final continua em area livre", m_world.canOccupy(afterBlocked)});

    // Diagonal: não pode atravessar quina. Desloca para a direita e para
    // baixo ao mesmo tempo a partir de uma posição livre.
    const ue::Vec2 diagonal = m_world.moveWithCollision(start, {6.0f, 6.0f});
    checks.push_back({"movimento diagonal nao atravessa nada",
                      m_world.canOccupy(start.offset(diagonal))});

    // --- relogio de jogo -------------------------------------------------
    ue::GameTime clock;
    ue::GameTime::Config timeConfig;
    timeConfig.startMinutes = 6 * 60;
    timeConfig.endMinutes = 26 * 60;
    timeConfig.minutesPerTick = 10;
    timeConfig.secondsPerTick = 7;
    clock.configure(timeConfig);

    // 7 segundos reais em passos fixos de 1/60.
    for (int i = 0; i < 420; ++i) {
        clock.advance(1.0f / 60.0f);
    }
    checks.push_back({"7s reais avancam 10 min de jogo",
                      std::fabs(clock.rawMinutes() - 370.0) < 0.05});
    checks.push_back({"mostrador quantiza em 10 min",
                      clock.hour() == 6 && clock.minute() == 10});

    while (!clock.dayEnded()) {
        clock.advance(1.0f / 60.0f);
    }
    checks.push_back({"dia termina as 02:00",
                      clock.hour() == 2 && clock.minute() == 0});

    clock.beginNextDay();
    checks.push_back({"novo dia comeca as 06:00",
                      clock.day() == 2 && clock.hour() == 6 && clock.minute() == 0});

    clock.setTimeScale(10.0);
    for (int i = 0; i < 42; ++i) {
        clock.advance(1.0f / 60.0f);
    }
    checks.push_back({"timescale 10 acelera o relogio",
                      std::fabs(clock.rawMinutes() - 370.0) < 0.05});

    if (m_console.isReady()) {
        m_console.typeText("timescale 5");
        m_console.submit();
        checks.push_back({"console altera timescale",
                          std::fabs(m_world.time().timeScale() - 5.0) < 0.001});

        m_console.typeText("hour 18");
        m_console.submit();
        checks.push_back({"console altera hora",
                          m_world.time().hour() == 18 && m_world.time().minute() == 0});
    }

    // --- temperatura da luz ---------------------------------------------
    const ue::Color neutral = game::ambientAt(clock, 0.0f);
    const ue::Color warm = game::ambientAt(clock, 1.0f);
    const ue::Color cool = game::ambientAt(clock, -1.0f);
    checks.push_back({"warmth esquenta (r sobe, b desce)",
                      warm.r >= neutral.r && warm.b < neutral.b});
    checks.push_back({"warmth esfria (r desce, b sobe)",
                      cool.r < neutral.r && cool.b > neutral.b});

    // --- interacao por hold ----------------------------------------------
    struct DummyTarget : Interactable {
        int starts = 0;
        int completes = 0;
        int cancels = 0;

        [[nodiscard]] bool canInteract() const override { return true; }
        [[nodiscard]] float holdDuration() const override { return 1.5f; }
        void onInteractStart() override { ++starts; }
        void onInteractComplete() override { ++completes; }
        void onInteractCancel() override { ++cancels; }
    };

    InteractableSystem interaction;

    DummyTarget completed;
    interaction.begin(&completed);
    for (int i = 0; i < 90; ++i) {
        interaction.tick(1.0f / 60.0f);
    }
    checks.push_back({"segurar 1.5s completa a interacao",
                      completed.starts == 1 && completed.completes == 1 &&
                          interaction.target() == nullptr});

    DummyTarget cancelled;
    interaction.begin(&cancelled);
    for (int i = 0; i < 30; ++i) {
        interaction.tick(1.0f / 60.0f);
    }
    interaction.end();
    checks.push_back({"soltar antes de 1.5s cancela",
                      cancelled.cancels == 1 && cancelled.completes == 0 &&
                          interaction.target() == nullptr});

    // Alcance: um passo = tile vizinho em qualquer direção (8 casas).
    const int mapTile = m_world.tilemap().tileSize();
    const ue::Vec2 here{5.5f * static_cast<float>(mapTile), 5.5f * static_cast<float>(mapTile)};
    checks.push_back({"alcance aceita o proprio tile", inReach(here, 5, 5, mapTile)});
    checks.push_back({"alcance aceita vizinho reto", inReach(here, 5, 6, mapTile)});
    checks.push_back({"alcance aceita vizinho diagonal", inReach(here, 6, 6, mapTile)});
    checks.push_back({"alcance recusa dois tiles",
                      !inReach(here, 5, 7, mapTile) && !inReach(here, 7, 5, mapTile)});

    // --- camera 3/4 -----------------------------------------------------
    ue::Camera camera;
    camera.setViewport(800, 600);
    camera.setZoom(2.0f);
    camera.setTilt(0.5f);
    checks.push_back({"camera 3/4 comprime o eixo Y",
                      std::fabs(camera.size().y - 600.0f) < 0.01f});

    const ue::Vec2 screenPoint{123.0f, 456.0f};
    const ue::Vec2 roundTrip = camera.worldToScreen(camera.screenToWorld(screenPoint));
    checks.push_back({"camera 3/4 preserva o picking",
                      std::fabs(roundTrip.x - screenPoint.x) < 0.01f &&
                          std::fabs(roundTrip.y - screenPoint.y) < 0.01f});

    const ue::Rect spriteBounds{0.0f, 0.0f, 16.0f, 24.0f};
    const ue::Rect spriteScreen = camera.uprightScreenRect(spriteBounds);
    checks.push_back({"sprite em pe nao e achatado",
                      std::fabs(spriteScreen.h - 24.0f * 2.0f) < 0.01f});

    // De ponta a ponta: uma arvore real do mapa vira tile vazio. A camada
    // vem da busca porque o id da arvore é local ao atlas dela.
    int treeX = -1;
    int treeY = -1;
    int treeLayer = -1;
    int treeId = -1;
    for (int layer = 0; layer < m_world.tilemap().layerCount() && treeLayer < 0; ++layer) {
        const int candidate = m_world.tilemap().tileIdByName(kTreeName, layer);
        if (candidate < 0) {
            continue;
        }
        for (int y = 0; y < m_world.tilemap().height() && treeLayer < 0; ++y) {
            for (int x = 0; x < m_world.tilemap().width(); ++x) {
                if (m_world.tilemap().tileAt(x, y, layer) == candidate) {
                    treeX = x;
                    treeY = y;
                    treeLayer = layer;
                    treeId = candidate;
                    break;
                }
            }
        }
    }
    checks.push_back({"mapa tem arvore para testar", treeLayer >= 0});
    checks.push_back({"arvore e desenhada em pe",
                      treeLayer < 0 || m_world.tilemap().isUprightTile(treeId, treeLayer)});

    if (treeLayer >= 0) {
        TileTarget target;
        target.aim(m_world.tilemap(), treeX, treeY, treeLayer, treeId, kBreakSeconds);
        interaction.begin(&target);
        for (int i = 0; i < 90; ++i) {
            interaction.tick(1.0f / 60.0f);
        }
        checks.push_back({"arvore segurada vira tile vazio",
                          m_world.tilemap().tileAt(treeX, treeY, treeLayer) == -1});
    }

    // --- dialogo com NPC -------------------------------------------------
    ue::Npc* marta = nullptr;
    ue::Npc* padre = nullptr;
    for (const auto& object : m_world.objects()) {
        auto* npc = dynamic_cast<ue::Npc*>(object.get());
        if (npc == nullptr) {
            continue;
        }
        if (npc->name() == "Marta") {
            marta = npc;
        } else if (npc->name() == "Padre") {
            padre = npc;
        }
    }
    checks.push_back({"vila tem Marta e Padre", marta != nullptr && padre != nullptr});

    // O clique no NPC usa o retângulo de tela do sprite "em pé", não o
    // `bounds()` de mundo (que a projeção achata). A base desse retângulo
    // tem que cair exatamente nos pés; se a âncora escorregar, o clique
    // acerta o vazio ou o topo da cabeça.
    if (marta != nullptr) {
        const ue::Camera& camera = m_world.camera();
        const ue::Rect rect = camera.uprightScreenRect(marta->bounds());
        const ue::Vec2 base =
            camera.screenToWorld({rect.x + rect.w * 0.5f, rect.bottom()});
        checks.push_back({"clique no npc ancora nos pes",
                          std::fabs(base.x - marta->feet().x) < 0.01f &&
                              std::fabs(base.y - marta->feet().y) < 0.01f});
    }

    if (marta != nullptr && padre != nullptr) {
        auto* character = static_cast<ue::Character*>(player);
        const ue::Vec2 startFeet = character->feet();
        const float step = static_cast<float>(mapTile);

        // Longe: dois tiles de distancia (o spawn fica a tres da Marta).
        character->setFeet({marta->feet().x + 2.0f * step, marta->feet().y});
        NpcTarget target;
        target.aim(*marta, m_world);
        checks.push_back({"npc longe recusa a conversa",
                          !target.canInteract() && target.blockReason() != nullptr});

        // Colado: um tile de distancia, como o alcance da arvore.
        character->setFeet({marta->feet().x + step, marta->feet().y});
        target.aim(*marta, m_world);
        checks.push_back({"npc ao lado aceita a conversa", target.canInteract()});

        // Marta tem uma fala: usada uma vez, nao repete no mesmo dia.
        InteractableSystem talk;
        talk.begin(&target);
        checks.push_back({"fala do dia e consumida",
                          !target.hasLineToday() && !target.canInteract()});

        // O begin recusa em silencio quando ja conversou hoje.
        talk.begin(&target);
        checks.push_back({"fala nao se repete no mesmo dia", talk.target() == nullptr});

        // Dia novo libera de novo.
        m_world.time().beginNextDay();
        target.aim(*marta, m_world);
        checks.push_back({"dia novo libera a fala",
                          target.hasLineToday() && target.canInteract()});

        // Padre tem duas falas: duas conversas, a terceira recusa.
        character->setFeet({padre->feet().x + step, padre->feet().y});
        NpcTarget padreTarget;
        padreTarget.aim(*padre, m_world);
        int spoken = 0;
        for (int i = 0; i < 3; ++i) {
            if (!padreTarget.canInteract()) {
                break;
            }
            talk.begin(&padreTarget);
            padreTarget.aim(*padre, m_world); // o Game re-mira antes de cada clique
            ++spoken;
        }
        checks.push_back({"cada fala do dia e dita uma vez", spoken == 2});

        character->setFeet(startFeet);
    }

    // --- caixa de dialogo ------------------------------------------------
    const std::vector<std::string> wrapped = wrapText("abc def ghi jkl", 7);
    checks.push_back({"caixa quebra a fala em 7 colunas",
                      wrapped.size() == 2 && wrapped[0] == "abc def" && wrapped[1] == "ghi jkl"});
    checks.push_back({"caixa respeita quebra manual", wrapText("a\nb", 10).size() == 2});
    checks.push_back({"caixa corta palavra maior que a linha",
                      wrapText("abcdefghij", 4).size() == 3});

    m_dialogue.open("Marta", "teste");
    checks.push_back({"caixa abre", m_dialogue.isOpen()});
    m_dialogue.close();
    checks.push_back({"caixa fecha", !m_dialogue.isOpen()});

    // --- troca de mapa ---------------------------------------------------
    checks.push_back({"entrar na casa", m_village.enter(m_world, m_renderer, "house")});
    checks.push_back({"casa tem 12x8 tiles e 2 camadas",
                      m_world.tilemap().width() == 12 && m_world.tilemap().height() == 8 &&
                          m_world.tilemap().layerCount() == 2});
    checks.push_back({"casa nao carrega os NPCs da vila", m_world.objects().size() == 1});
    checks.push_back({"spawn da casa e area livre", m_world.canOccupy(player->collider())});
    checks.push_back({"mapa desconhecido e recusado",
                      !m_village.enter(m_world, m_renderer, "naoexiste")});
    checks.push_back({"mapa atual nao muda quando falha", m_village.mapId() == "house"});
    checks.push_back({"voltar para a vila", m_village.enter(m_world, m_renderer, "village")});
    checks.push_back({"vila volta com mapa, NPCs e o mesmo jogador",
                      m_world.tilemap().width() == 80 && m_world.tilemap().height() == 60 &&
                          m_world.objects().size() == 3 && m_world.player() == player});

    // --- dois atlas no mesmo mapa ----------------------------------------
    checks.push_back({"entrar no mapa de demonstracao",
                      m_village.enter(m_world, m_renderer, "atlas_demo")});
    {
        const ue::Tilemap& demo = m_world.tilemap();
        checks.push_back({"mapa de demonstracao usa dois atlas", demo.atlasCount() == 2});
        checks.push_back({"camada props aponta para outro atlas",
                          demo.layerAtlas(0) != demo.layerAtlas(1)});

        // A árvore é 0 no atlas de objetos e 8 no de chão. O nome resolve
        // por camada justamente para os dois conviverem sem ambiguidade.
        const int treeInProps = demo.tileIdByName(kTreeName, 1);
        const int treeInGround = demo.tileIdByName(kTreeName, 0);
        checks.push_back({"nome do tile resolve por camada",
                          treeInProps >= 0 && treeInProps != treeInGround});
    }
    checks.push_back({"voltar para a vila depois da demo",
                      m_village.enter(m_world, m_renderer, "village")});

    // --- sprites maiores que um tile --------------------------------------
    checks.push_back({"entrar no mapa de props",
                      m_village.enter(m_world, m_renderer, "props_demo")});
    {
        const ue::Tilemap& demo = m_world.tilemap();
        checks.push_back({"mapa declara 7 props", demo.props().size() == 7});
        checks.push_back({"props substituem os NPCs do mapa anterior",
                          m_world.objects().size() == 8});

        // A casa é UM objeto de 48x32, não seis tiles de 16x16. O teste
        // acha pelo tamanho justamente para provar que o desenho não é
        // fatiado na grade.
        float houseDepth = -1.0f;
        bool houseBlocks = false;
        for (const auto& object : m_world.objects()) {
            if (object->size.x != 48.0f || object->size.y != 32.0f) {
                continue;
            }
            houseDepth = object->depth();
            houseBlocks = !m_world.canOccupy(object->collider());
        }
        checks.push_back({"casa e um sprite de 48x32 (3x2 tiles)", houseDepth >= 0.0f});
        checks.push_back({"pegada da casa bloqueia", houseBlocks});
        checks.push_back({"jogador nasce na frente da casa",
                          houseDepth >= 0.0f && player->depth() > houseDepth});
    }

    // --- mapa do Tiled (TMX) ---------------------------------------------
    checks.push_back({"entrar no mapa do Tiled",
                      m_village.enter(m_world, m_renderer, "tiled_demo")});
    {
        const ue::Tilemap& demo = m_world.tilemap();
        checks.push_back({"tmx le 24x16 com dois atlas",
                          demo.width() == 24 && demo.height() == 16 && demo.atlasCount() == 2});
        checks.push_back({"tmx le os 5 objetos como props", demo.props().size() == 5});
        checks.push_back({"agua do tmx bloqueia", demo.solidAt(19, 2)});
        checks.push_back({"caminho do tmx e livre", !demo.solidAt(8, 9)});
        checks.push_back({"espelho do tmx chega na celula",
                          demo.tileFlip(2, 12, 0) == 1 && demo.tileFlip(4, 12, 0) == 3});
        checks.push_back({"espelho chega na sub-camada de detalhe",
                          demo.tileFlip(3, 14, 1) == 1});
        checks.push_back({"camada com dois tilesets e dividida",
                          demo.layerAtlas(1) != demo.layerAtlas(2)});

        // O objeto da casa sobrescreve o colisor no TMX (44x12 em vez
        // dos 40x10 do `.tsx`): prova que a propriedade do objeto vence.
        bool houseFound = false;
        bool colliderOverridden = false;
        for (const auto& object : m_world.objects()) {
            if (object->size.x != 48.0f || object->size.y != 32.0f) {
                continue;
            }
            houseFound = true;
            const ue::Rect collider = object->collider();
            colliderOverridden = collider.w == 44.0f && collider.h == 12.0f;
        }
        checks.push_back({"casa do tmx vira um sprite 48x32", houseFound});
        checks.push_back({"propriedade do objeto vence a do tileset", colliderOverridden});

        // Porta autorada no Tiled: objeto `door` com to_map/to_x/to_y.
        // O retângulo cobre duas células, então as duas disparam.
        const Entrance* door = m_village.doorAt("tiled_demo", 11, 10);
        checks.push_back({"porta do tmx aponta para a casa",
                          door != nullptr && door->mapId == "house" &&
                              door->tileX == 6 && door->tileY == 6});
        checks.push_back({"retangulo de porta cobre as duas celulas",
                          m_village.doorAt("tiled_demo", 12, 10) != nullptr});
        if (door != nullptr) {
            const Entrance destination = *door;
            checks.push_back({"porta do tmx troca de mapa",
                              m_village.enter(m_world, m_renderer, destination) &&
                                  m_village.mapId() == "house"});
        }
    }
    checks.push_back({"voltar para a vila depois do tmx",
                      m_village.enter(m_world, m_renderer, "village")});

    int failures = 0;
    for (const Check& check : checks) {
        if (check.passed) {
            ue::log::info("teste '%s': ok", check.name);
        } else {
            ue::log::error("teste '%s': FALHOU", check.name);
            ++failures;
        }
    }

    ue::log::info("autoteste: %d/%d passaram", static_cast<int>(checks.size()) - failures,
                  static_cast<int>(checks.size()));
    return failures == 0;
}

} // namespace game
