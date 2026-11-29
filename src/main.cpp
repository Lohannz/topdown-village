#include "game/Game.h"

#include <cstdio>
#include <cstdlib>
#include <cstring>

namespace {

void printUsage() {
    std::printf(
        "Vila 2D - engine top-down em OpenGL 3.3\n"
        "\n"
        "  --frames <n>        roda apenas n frames e fecha (teste)\n"
        "  --screenshot <png>  grava o ultimo frame em PNG\n"
        "  --no-vsync          desliga a sincronizacao vertical\n"
        "  --fps <n>           teto de frames por segundo (0 = sem teto)\n"
        "  --selftest          roda as verificacoes e sai\n"
        "  --hour <h>          comeca em uma hora de debug (0..24)\n"
        "  --time-scale <x>    acelera o relogio (1 = normal, 5 = 5x)\n"
        "  --console           abre o console de debug ao iniciar\n"
        "  --cmd <texto>       executa um comando do console (pode repetir)\n"
        "  --help              mostra esta ajuda\n"
        "\n"
        "Controles: WASD / setas para andar, F1 ou ` abre o console, ESC sai.\n");
}

} // namespace

int main(int argc, char** argv) {
    game::Options options;

    for (int i = 1; i < argc; ++i) {
        const char* argument = argv[i];

        if (std::strcmp(argument, "--frames") == 0 && i + 1 < argc) {
            options.maxFrames = std::atoi(argv[++i]);
        } else if (std::strcmp(argument, "--screenshot") == 0 && i + 1 < argc) {
            options.screenshotPath = argv[++i];
        } else if (std::strcmp(argument, "--no-vsync") == 0) {
            options.vsync = false;
        } else if (std::strcmp(argument, "--fps") == 0 && i + 1 < argc) {
            options.fps = std::atoi(argv[++i]);
            if (options.fps < 0) {
                options.fps = 0;
            }
        } else if (std::strcmp(argument, "--selftest") == 0) {
            options.selfTest = true;
        } else if (std::strcmp(argument, "--hour") == 0 && i + 1 < argc) {
            options.startHour = static_cast<float>(std::atof(argv[++i]));
        } else if (std::strcmp(argument, "--time-scale") == 0 && i + 1 < argc) {
            options.timeScale = static_cast<float>(std::atof(argv[++i]));
            if (options.timeScale <= 0.0f) {
                options.timeScale = 1.0f;
            }
        } else if (std::strcmp(argument, "--console") == 0) {
            options.showConsole = true;
        } else if (std::strcmp(argument, "--cmd") == 0 && i + 1 < argc) {
            options.startupCommands.emplace_back(argv[++i]);
        } else if (std::strcmp(argument, "--help") == 0) {
            printUsage();
            return 0;
        } else {
            std::fprintf(stderr, "argumento desconhecido: %s\n", argument);
            printUsage();
            return 1;
        }
    }

    game::Game app;
    if (!app.init(options)) {
        return 1;
    }
    return app.run(options) ? 0 : 1;
}
