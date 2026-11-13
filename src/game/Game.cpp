#include "game/Game.h"

#include "engine/core/Clock.h"
#include "engine/core/GameTime.h"
#include "engine/core/Log.h"
#include "engine/platform/Screenshot.h"
#include "engine/scene/Character.h"
#include "engine/scene/Object.h"
#include "game/DayNight.h"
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
/// Tile de árvore no tileset (assets/tiles/tileset.rules).
constexpr int kTreeTile = 8;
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

    if (options.startHour >= 0.0f) {
        m_world.time().setMinutesOfDay(static_cast<double>(options.startHour) * 60.0);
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

    // Se o jogador andar para longe no meio do hold, cancela. O alvo
    // atual é sempre o m_tileTarget (só existe uma interação por vez).
    if (m_interaction.target() != nullptr) {
        const ue::Object* player = m_world.player();
        const ue::Vec2 from = player != nullptr ? player->collider().center() : ue::Vec2{};
        if (!inReach(from, m_tileTarget.tileX(), m_tileTarget.tileY(), m_world.tilemap().tileSize())) {
            ue::log::info("longe da arvore: hold cancelado");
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
                                 player->setFeet({static_cast<float>(tileX) * size + size * 0.5f,
                                                  static_cast<float>(tileY) * size + size});
                                 return m_world.canOccupy(player->collider())
                                            ? std::string("teleportado")
                                            : std::string("teleportado (aviso: tile solido)");
                             });

    m_console.registerCommand("map", "map <village|house>: troca de mapa",
                             [this](const std::vector<std::string>& args) {
                                 if (args.size() < 2) {
                                     return std::string("uso: map <village|house>");
                                 }
                                 // O alvo do hold aponta para um tile do
                                 // mapa antigo: cancela antes de trocar.
                                 m_interaction.cancel();
                                 if (!m_village.enter(m_world, m_renderer, args[1])) {
                                     return "mapa desconhecido: " + args[1];
                                 }
                                 return "mapa: " + m_village.mapId();
                             });

    m_console.registerCommand("stats", "mostra draw calls, sprites e fps",
                             [this](const std::vector<std::string>&) {
                                 char buffer[128];
                                 std::snprintf(buffer, sizeof(buffer), "%d draw calls  %d sprites  %.0f fps",
                                               m_renderer.drawCalls(), m_renderer.spritesDrawn(), m_fps);
                                 return std::string(buffer);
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
        const float size = static_cast<float>(tileSize) * m_world.camera().zoom();

        m_renderer.beginUi(m_width, m_height);
        m_renderer.drawRect({topLeft.x, topLeft.y, size, size}, ue::Color{255, 255, 0, 90});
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


        if (m_input.mousePressed(ue::MouseButton::Left) && !m_console.isOpen()) {
            const ue::Vec2 world = m_world.camera().screenToWorld(m_input.mousePosition());
            const int tileSize = m_world.tilemap().tileSize();
            const int tileX = static_cast<int>(std::floor(world.x / static_cast<float>(tileSize)));
            const int tileY = static_cast<int>(std::floor(world.y / static_cast<float>(tileSize)));

            // O alcance é medido do collider do jogador, não do sprite:
            // o sprite é alto, o collider é a caixa dos pés.
            const ue::Object* player = m_world.player();
            const ue::Vec2 reachFrom = player != nullptr ? player->collider().center() : world;

            // Árvore é tile, então procuramos de cima para baixo na pilha
            // de camadas. Se achar, o hold começa nela.
            for (int layer = m_world.tilemap().layerCount() - 1; layer >= 0; --layer) {
                if (m_world.tilemap().tileAt(tileX, tileY, layer) != kTreeTile) {
                    continue;
                }
                if (!inReach(reachFrom, tileX, tileY, tileSize)) {
                    ue::log::info("arvore em %d,%d esta longe: chegue ao lado", tileX, tileY);
                    break;
                }
                m_tileTarget.aim(m_world.tilemap(), tileX, tileY, layer, kTreeTile, kBreakSeconds);
                m_interaction.begin(&m_tileTarget);
                ue::log::info("segurando arvore em %d,%d", tileX, tileY);
                break;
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
                m_window.requestClose();
            }
        } else if (m_input.pressed(ue::Key::Escape)) {
            m_window.requestClose();
        }

        m_world.setInputCaptured(m_console.isReady() && m_console.isOpen());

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

        ++frame;
        if (options.maxFrames > 0 && frame >= options.maxFrames) {
            break;
        }
    }

    ue::log::info("ultimo frame: %d draw calls, %d sprites",
                  m_renderer.drawCalls(), m_renderer.spritesDrawn());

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

    // De ponta a ponta: uma arvore real do mapa vira tile vazio.
    int treeX = -1;
    int treeY = -1;
    int treeLayer = -1;
    for (int layer = 0; layer < m_world.tilemap().layerCount() && treeLayer < 0; ++layer) {
        for (int y = 0; y < m_world.tilemap().height() && treeLayer < 0; ++y) {
            for (int x = 0; x < m_world.tilemap().width(); ++x) {
                if (m_world.tilemap().tileAt(x, y, layer) == kTreeTile) {
                    treeX = x;
                    treeY = y;
                    treeLayer = layer;
                    break;
                }
            }
        }
    }
    checks.push_back({"mapa tem arvore para testar", treeLayer >= 0});

    if (treeLayer >= 0) {
        TileTarget target;
        target.aim(m_world.tilemap(), treeX, treeY, treeLayer, kTreeTile, kBreakSeconds);
        interaction.begin(&target);
        for (int i = 0; i < 90; ++i) {
            interaction.tick(1.0f / 60.0f);
        }
        checks.push_back({"arvore segurada vira tile vazio",
                          m_world.tilemap().tileAt(treeX, treeY, treeLayer) == -1});
    }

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
