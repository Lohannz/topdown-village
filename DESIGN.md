# Vila 2D — documento de escopo técnico

> Documento vivo. Descreve o que a engine faz hoje, quais são as
> convenções do projeto e o que falta. O **gênero e o conteúdo do jogo
> não estão definidos**: a engine é deliberadamente agnóstica e o jogo
> será decidido depois, em cima desta base.

## 1. O que este projeto é

Uma engine 2D top-down em C++20 com OpenGL 3.3 core, mais um mundo de
demonstração jogável. O objetivo é ter uma base própria — não um wrapper
de framework — com pipeline gráfico, colisão, câmera e ciclo de vida de
objetos escritos no projeto, e uma arquitetura orientada a objetos que
qualquer pessoa consiga ler de fora.

O que existe hoje, de fato:

- Janela SDL3 + contexto OpenGL 3.3 core.
- Renderizador 2D em lote com atlas, câmera ortográfica e pixel snap.
- Tilemap em camadas carregado de arquivo texto, com regras de colisão.
- Movimento com colisão por grid, resolução eixo por eixo em passos de 1 px.
- Personagens animados em 4 direções, com y-sort.
- Câmera que segue o jogador com suavização e trava nas bordas do mapa.
- Relógio de jogo 06:00–02:00, com tick de 10 minutos a cada 7 segundos
  reais, independente do framerate.
- Luz ambiente de dia/noite aplicada no fragment shader.
- Console de debug com histórico, edição de linha e comandos ao vivo.
- Mundo de demonstração: 80x60 tiles, um jogador e dois NPCs.
- Autoteste de colisão, relógio e console (`--selftest`) e captura de
  frame (`--screenshot`).

O que **não** existe ainda: áudio, HUD de jogo, interação, diálogo,
save/load, inventário, combate, pathfinding, interiores, editor de mapa,
build web.

## 2. Convenções técnicas

| Item | Valor |
| --- | --- |
| Tile | 16x16 px |
| Personagem | 16x24 px, origem visual nos pés |
| Resolução da janela | 1280x720, redimensionável |
| Zoom padrão | 3.0 (mundo visível ≈ 427x320 px) |
| Inclinação da câmera | `tilt = 0.75`: chão 3/4, 16 px viram 12 px de altura |
| Atlas | uma textura por categoria (tiles, personagens) |
| Filtro de textura | `GL_NEAREST`, sem mipmap |
| Passo de simulação | fixo, 1/60 s, no máximo 5 passos por frame |
| Relógio de jogo | dia 06:00–02:00, 10 min de jogo por 7 s reais |
| Fonte do console | atlas 8x12 por glifo, desenhado em escala 2 |
| Câmera | follow exponencial, `pixelSnap` ligado por padrão |
| Caixa de colisão do personagem | 10x8 px centrada nos pés |

Regras de fronteira:

- `engine/` nunca inclui nada de `game/`.
- Objetos de cena nunca chamam OpenGL; só falam com `Renderer`.
- Colisão é decidida por `World`; objetos pedem para o mundo mover.
- Todo diálogo do mundo de demonstração é dado de exemplo, não conteúdo
  de jogo.

## 3. Estrutura de código

```
src/
  engine/
    core/       Vec2, Rect, Color, Mat4, Log, Clock, GameTime, Assets
    gfx/        GL, Shader, Texture, Image, Mesh, Material,
                Camera, Renderer, SpriteSheet, Animator
    platform/   Window, Input, Screenshot
    ui/         BitmapFont, TextRenderer, DebugConsole
    scene/      Object, Character, Npc, Tilemap, World
  game/
    Game        dono do loop, janela, renderizador e mundo
    Village     monta a cena e configura o relógio
    Player      personagem controlado pelo input
    DayNight    hora do jogo -> cor de luz ambiente
  main.cpp      parsing de argumentos
assets/
  tiles/        tileset.png + tileset.rules
  sprites/      player.png, npc_marta.png, npc_padre.png
  maps/         village.map
  shaders/      sprite.vert, sprite.frag
  fonts/        debug.png (atlas do console)
tools/
  gen_assets.py gerador determinístico de tiles, sprites e mapa
  gen_font.py   gerador do atlas da fonte (Pillow, opcional)
docs/
  adr/          decisões de arquitetura
  screenshot.png
```

Hierarquia de cena:

```
Object                  (abstrata)   update/draw virtuais puros
└── Character           (abstrata)   animação + collider, sem update
    ├── Player          (concreta)   input e movimento
    └── Npc             (concreta)   comportamento de proximidade
```

`World` guarda `std::vector<std::unique_ptr<Object>>`, atualiza todos,
ordena por `depth()` e desenha depois do tilemap. Ele também possui o
`GameTime` e o avança no topo de `World::update`. Tipos de classe,
contratos, ownership e pontos de extensão estão em
`docs/ARCHITECTURE.md`.

## 4. Renderização

Um único `Mesh` dinâmico pré-indexado para 8192 quads. Cada sprite gera
4 vértices de 20 bytes (posição 2f, UV 2f, cor RGBA8) e usa 6 índices
estáticos. O lote é enviado à GPU quando o material (shader + textura)
muda ou quando enche.

Medição no mundo de demonstração: **4 draw calls e 498 sprites por
frame**. O y-sort é resolvido antes da emissão dos vértices; a ordem de
desenho é a ordem de transparência correta para 2D.

Detalhes em `docs/adr/0004-renderizador-2d-em-lote.md`.

## 5. Mundo e colisão

Formato de mapa (`assets/maps/village.map`):

```
version 1
size 80 60
tilesize 16
layers 2
layer ground
<n linhas com largura inteira, -1 = vazio>
layer props
...
```

Colisão fica em `assets/tiles/<atlas>.rules`, uma linha por tile:
`<id> <nome> <solido> <em_pe>`. Se qualquer camada tiver um tile sólido na
célula, a célula bloqueia. Fora do mapa conta como parede. A quarta coluna
(`em_pe`) é opcional: vale 1 para tiles desenhados em pé na câmera 3/4.

Um mapa pode usar vários atlas: `tileset <nome>` no header define o padrão
e cada camada pode apontar o seu com `layer <nome> tileset <nome>`. Os ids
são **locais ao atlas**, então o jogo consulta o nome (`tileIdByName`) em
vez de fixar número — redesenhar a arte não quebra mais o corte de árvore.
Duas camadas no mesmo atlas compartilham textura e material. Detalhes e o
plano de autotiling em `docs/TILESETS.md`.

`World::moveWithCollision` resolve o deslocamento eixo por eixo, em
passos de 1 px, o que impede atravessar paredes em velocidades altas e
dá deslizamento lateral de graça.

### Câmera 3/4

A projeção é ortográfica com inclinação só no eixo Y: `Camera::setTilt(0.75)`
comprime o chão (o mundo visível passa a ter 427x320 px) sem girar nada.
Colisão, ordenação por `depth()` e o formato do mapa continuam em
coordenadas de mundo; a inclinação existe só na projeção.

Quem precisa parecer "de pé" desfaz a compressão: `Renderer::drawSpriteUpright`
mantém a base do sprite parada e cresce a altura por `1/tilt`. Personagens
usam sempre; tiles, quando `em_pe = 1` (árvore, cerca, parede, porta,
janela). Telhado fica deitado de propósito: telhado é superfície vista de
cima, parede é face vertical.

`Camera::uprightScreenRect` devolve o retângulo que o sprite ocupa na tela.
É ele que o clique usa para acertar NPC e árvore — o `bounds()` de mundo do
NPC fica comprimido e erraria por até um terço da altura. `beginUi` zera o
tilt, então caixa de diálogo e console não achatam.

Limites da arte atual: as árvores cabem em um tile, então ficam menores que
o personagem. Para o 3/4 render mais, o próximo passo é arte desenhada para
isso (copa de 2–3 tiles de altura).

Detalhes em `docs/adr/0005-formato-de-mapa-proprio.md`.

## 6. Tempo e luz

`GameTime` vive em `engine/core` e é mecanismo: guarda minutos contínuos
em `double`, avança por `dt` real e não conhece OpenGL, janela nem
framerate. `World` possui o relógio e o avança no topo do passo fixo,
antes dos objetos — tempo e simulação compartilham a mesma linha do
tempo.

A política é do jogo:

- `Village::build` configura o dia 06:00–02:00 com tick de 10 min a cada
  7 s reais;
- `--time-scale <x>` multiplica só a velocidade do relógio, sem mexer no
  movimento nem nos NPCs;
- `Game::step` reage ao `dayEnded()` e inicia o dia seguinte às 06:00;
- `game::ambientAt()` converte a hora em cor de luz ambiente;
- `Renderer::begin` recebe essa cor e a envia como `uAmbient`, multiplicada
  no fragment shader.

O mostrador (`hour()`/`minute()`) é quantizado no tick de 10 min; a
iluminação usa `dayProgress()` contínuo, então o pôr do sol é suave. O
título da janela mostra dia e hora. `--hour 18.5`, por exemplo, começa o
teste no pôr do sol.

Detalhes em `docs/adr/0007-relogio-continuo-com-tick.md`.

## 7. Console e texto

O jogo tem um console de debug em `engine/ui` para ajustar variáveis sem
recompilar. `F1` ou `` ` `` abre; `Enter` executa; `Esc` fecha. Enquanto
ele está aberto, `World::setInputCaptured(true)` impede o jogador de
andar, mas a simulação e o relógio continuam rodando.

O texto é um atlas bitmap próprio (`assets/fonts/debug.png`), desenhado
como um quad por caractere no mesmo shader dos sprites. `Renderer::beginUi`
troca para coordenadas de tela e zera a luz ambiente, então a UI não é
tingida pelo ciclo do dia.

`DebugConsole` cuida de histórico, edição e parsing; o jogo registra os
comandos em `Game::registerConsoleCommands`. Comandos atuais: `help`,
`time`, `hour`, `timescale`, `nextday`, `pause`, `speed`, `pos`, `tp`,
`map`, `talk`, `stats`, `fps`, `ambient`, `warmth`, `mouse`, `cursor`, `close` e
`clear`. `--console` abre o console na inicialização e
`--cmd "timescale 5"` executa um comando nesse momento. `close` existe
para tirar a sobreposição antes de `--screenshot`.

A caixa de diálogo com NPC fica na parte de baixo da tela
(`game/DialogueBox`): fundo escuro, nome em amarelo e fala quebrada na
largura disponível. Usa a mesma fonte do console, então o texto é ASCII
(acentos viram `?`). O fluxo é: clique no sprite do NPC (hit-test em
`bounds()`, não em tile) -> `NpcTarget` valida alcance e fala do dia ->
`onInteractComplete` guarda a linha -> `Game` abre a caixa. Com ela
aberta, `World::setInputCaptured(true)` para o jogador; clique, `Esc`,
`Espaço` ou `Enter` fecham. O comando `talk <nome>` percorre o mesmo
caminho sem depender do mouse.

Detalhes em `docs/adr/0008-console-de-debug-com-fonte-bitmap.md`.

## 8. Assets

Todos os assets são gerados por código:

```
python tools/gen_assets.py
```

`tools/gen_assets.py` desenha o tileset, os três personagens (4 direções
x 4 quadros), as regras de colisão e o mapa, com semente fixa. Não há
arte de terceiros e o resultado é determinístico.

O atlas da fonte do console é gerado por `tools/gen_font.py` (Pillow +
fonte monoespaciada do sistema) e versionado em
`assets/fonts/debug.png`. O jogo não depende de Pillow em runtime.

## 9. Build e execução

Toolchain: MSYS2 + mingw-w64 (GCC, CMake, Ninja, SDL3, SDL3_image).

```
cmake -S . -B build/debug -G Ninja -DCMAKE_BUILD_TYPE=Debug ^
  -DCMAKE_CXX_COMPILER=C:/msys64/mingw64/bin/g++.exe
cmake --build build/debug
```

A DLLs da SDL são copiadas ao lado do executável no pós-build.

Modos de linha de comando:

| Argumento | Efeito |
| --- | --- |
| `--frames <n>` | roda n frames e fecha (usado em teste) |
| `--screenshot <png>` | grava o último frame em PNG |
| `--no-vsync` | desliga vsync |
| `--fps <n>` | teto de frames por segundo (0 = sem teto) |
| `--selftest` | roda as verificações de colisão e relógio e sai |
| `--hour <h>` | começa em uma hora de debug (0–24) |
| `--time-scale <x>` | multiplica a velocidade do relógio (1 = normal) |
| `--console` | abre o console de debug ao iniciar |
| `--cmd <texto>` | executa um comando do console (pode repetir) |
| `--help` | ajuda |

## 10. Roadmap técnico

Sem datas e sem conteúdo de jogo definido. Cada etapa só entra se
resolver uma necessidade real da base.

**S1 — Mundo e ferramentas**
- ~~Importador de mapas do Tiled (`.tmx`/`.tsx`)~~ **feito**: `Tmx.cpp` +
  `Tilemap::loadTmx` (camadas, múltiplos tilesets, espelho, objetos e
  portas por dados). Ver `docs/TILED.md`.
- Autotile / transições de terreno (no Tiled, via terrain set e
  automapping; o motor não recalcula máscara).
- Sistema de interação genérico (alvo à frente + tecla de ação).
- HUD de jogo (o `TextRenderer` do console já cobre o desenho de texto).
- Áudio via SDL3.

**S2 — Jogabilidade e dados**
- Save/load versionado.
- Dados de entidades e falas fora do código (JSON).
- Transição entre cenas/áreas.
- Spawn e composição de objetos por dados.

**S3 — Produção e distribuição**
- Pipeline de conteúdo (mapas e sprites editáveis).
- CI no GitHub Actions compilando no Windows.
- Build empacotado para distribuição.
- Overlay de debug (posição, colisores, draw calls).

**S4 — Polimento**
- Partículas e efeitos.
- Polimento de câmera e animação.
- Documentação final e GIF no README.

## 11. Decisões já tomadas

Todas em `docs/adr/`:

1. **OpenGL 3.3 em vez de Vulkan** — 2D em lote não é limitado por API.
2. **SDL3 como plataforma** — janela, input e PNG sem dependências extras.
3. **POO simples em vez de ECS** — dezenas de objetos, hierarquia legível.
4. **Renderizador 2D em lote** — um VBO dinâmico, poucos draw calls.
5. **Formato de mapa próprio antes do Tiled** — destrava o motor primeiro.
6. **Carregador de GL próprio** — X-macro, sem codegen nem GLEW.
7. **Relógio contínuo com mostrador quantizado** — uma fonte para HUD e
   luz, avanço no passo fixo.
8. **Console de debug com fonte bitmap própria** — texto no mesmo lote,
   comandos registrados pelo jogo.

## 12. Critérios de qualidade

- Compila sem warnings com `-Wall -Wextra -Wpedantic`.
- `--selftest` passa 100%.
- Um frame do mundo de demonstração sai em poucos draw calls.
- Nenhum objeto de cena chama OpenGL diretamente.
- Toda decisão estrutural relevante vira um ADR.
