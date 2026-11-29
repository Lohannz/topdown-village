# Vila 2D

Engine 2D top-down própria em **C++20 + OpenGL 3.3 core**, com um mundo de
demonstração jogável: tilemap em camadas, colisão por grid, animação em
quatro direções, y-sort e câmera que segue o jogador.

O gênero e o conteúdo do jogo ainda não estão definidos. Esta base é a
engine e um sandbox para validá-la — o jogo entra depois, em cima dela.

![Screenshot do mundo de demonstração](docs/screenshot.png)

## Estado atual

| Área | Situação |
| --- | --- |
| Janela e contexto OpenGL 3.3 core | pronto |
| Renderizador 2D em lote | pronto — 4 draw calls / 498 sprites |
| Tilemap em camadas + colisão | pronto |
| Movimento com colisão e deslizamento | pronto — coberto pelo autoteste |
| Personagens animados (4 direções) | pronto |
| Câmera com follow e pixel snap | pronto |
| NPC que reage à proximidade | pronto |
| Relógio de jogo 06:00–02:00 (Stardew-like) | pronto — 10 min por 7 s |
| Luz ambiente de dia/noite | pronto |
| Console de debug com comandos | pronto — F1 ou `` ` `` |
| Interação por clique/segurar (árvore) | protótipo — segure o botão esquerdo 1,5 s |
| Múltiplos mapas (vila + casa) | protótipo — comando `map` no console |
| Áudio, HUD de jogo, save/load | ainda não |

## Controles

| Tecla | Ação |
| --- | --- |
| `W` `A` `S` `D` ou setas | andar |
| botão esquerdo (segurar) | corta a árvore ao lado (1,5 s) |
| `F1` ou `` ` `` | abre/fecha o console |
| `Enter` / `Backspace` | executa / apaga no console |
| `Esc` | fecha o console ou sai |

## Build

Requisitos: MSYS2 com o toolchain mingw-w64.

```sh
pacman -S --needed mingw-w64-x86_64-gcc mingw-w64-x86_64-cmake \
  mingw-w64-x86_64-ninja mingw-w64-x86_64-sdl3 mingw-w64-x86_64-sdl3-image
```

No PowerShell, com o mingw64 no `PATH`:

```powershell
$env:PATH = 'C:\msys64\mingw64\bin;' + $env:PATH

cmake -S . -B build\debug -G Ninja -DCMAKE_BUILD_TYPE=Debug `
  -DCMAKE_CXX_COMPILER=C:/msys64/mingw64/bin/g++.exe
cmake --build build\debug
.\build\debug\vila-2d.exe
```

As DLLs da SDL3 e SDL3_image são copiadas para o lado do executável no
pós-build. Também há presets: `cmake --preset debug` e
`cmake --build --preset debug`.

### Opções de linha de comando

```sh
vila-2d.exe --frames 120 --screenshot docs/screenshot.png --no-vsync
vila-2d.exe --selftest
```

| Argumento | Efeito |
| --- | --- |
| `--frames <n>` | roda apenas `n` frames e fecha |
| `--screenshot <png>` | grava o último frame em PNG |
| `--no-vsync` | desliga a sincronização vertical |
| `--fps <n>` | teto de frames por segundo (0 = sem teto) |
| `--selftest` | roda as verificações e sai |
| `--hour <h>` | começa em uma hora de debug (0–24) |
| `--time-scale <x>` | multiplica a velocidade do relógio (1 = normal) |
| `--console` | abre o console de debug ao iniciar |
| `--cmd <texto>` | executa um comando do console (pode repetir) |
| `--help` | mostra a ajuda |

## Arquitetura

```
Object                  (abstrata)  contrato update/draw + estado comum
└── Character           (abstrata)  sprite sheet, animação, collider nos pés
    ├── Player          (concreta)  lê input e delega o movimento ao World
    └── Npc             (concreta)  reage à proximidade do jogador
```

`Object` é uma **classe base abstrata**, não uma interface pura: declara
`update()` e `draw()` como virtuais puros, mas também carrega estado e
implementações padrão (`bounds()`, `collider()`, `depth()`). `Character`
continua abstrata porque implementa `draw()` e `collider()`, mas não
`update()`.

`World` é dono do tilemap, da câmera, do relógio de jogo e dos objetos
(`unique_ptr<Object>`). Ele também é o juiz da colisão: objetos não
consultam o mapa, pedem para o mundo mover.

Contratos, ownership, RAII e pontos de extensão estão detalhados em
[`docs/ARCHITECTURE.md`](docs/ARCHITECTURE.md). Receitas de mudança
("adicionar NPC", "criar mapa", "ajustar o corte da árvore") estão em
[`docs/COOKBOOK.md`](docs/COOKBOOK.md).

| Camada | Responsabilidade |
| --- | --- |
| `engine/core` | `Vec2`, `Rect`, `Color`, `Mat4`, log, clock, relógio de jogo, caminhos de asset |
| `engine/gfx` | carregador de GL, shader, textura, mesh, material, câmera, batcher, sprites |
| `engine/platform` | janela SDL3, input, captura de frame |
| `engine/ui` | fonte bitmap, renderização de texto, console de debug |
| `engine/scene` | `Object`, `Character`, `Npc`, `Tilemap`, `World` |
| `game` | loop principal, montagem da cena, jogador e paleta dia/noite |

Regra de fronteira: `engine/` nunca inclui nada de `game/`, e nenhum
objeto de cena chama OpenGL diretamente.

## Como o renderizador funciona

Todo sprite vira um quad de 4 vértices (posição, UV, cor RGBA8 = 20 bytes)
em um único VBO dinâmico pré-indexado para 8192 quads. O lote só é enviado
à GPU quando o material (shader + textura) muda ou quando enche. Por isso
o mundo inteiro sai em poucos draw calls.

A câmera é ortográfica, com translação arredondada em pixels de tela para
manter a pixel art nítida, e trava nas bordas do mapa.

## Tempo e ciclo de dia

O relógio de jogo é independente do renderizador e do framerate:

- dia vai de **06:00 a 02:00**;
- o mostrador anda **10 minutos a cada 7 segundos reais**;
- o avanço acontece no passo fixo da simulação (`World::update`), não no
  render;
- `GameTime` guarda minutos contínuos (`double`); o HUD usa o valor
  quantizado em 10 min e a iluminação usa o progresso contínuo;
- ao chegar em 02:00, o relógio sinaliza `dayEnded()` e o jogo decide a
  transição (hoje: inicia o dia seguinte às 06:00).

A luz ambiente é calculada em `game::ambientAt()` e enviada como uniform
`uAmbient`, multiplicada no fragment shader. Use `--hour 18.5`, por
exemplo, para ver o pôr do sol. Já `--time-scale 5` roda o relógio cinco
vezes mais rápido, sem alterar o movimento do jogador nem dos NPCs.

## Console de debug

`F1` ou `` ` `` abre o console. Ele recebe o teclado, então o jogador não
anda enquanto estiver aberto; a simulação e o relógio continuam rodando.
`Enter` executa, `Backspace` apaga e `Esc` fecha.

| Comando | Efeito |
| --- | --- |
| `help` | lista os comandos |
| `time` | mostra dia, hora e escala |
| `hour <h>` | pula para a hora `h` (0–26) |
| `timescale <x>` | acelera/freia o relógio ao vivo |
| `nextday` | avança para o dia seguinte às 06:00 |
| `pause` | pausa/retoma a simulação |
| `speed <px/s>` | velocidade do jogador |
| `pos` | posição do sprite e dos pés |
| `tp <x> <y>` | teleporta para o tile `x,y` |
| `map <id>` | troca de mapa (`village`, `house`) |
| `talk <nome>` | fala com o NPC sem depender do mouse |
| `stats` | draw calls, sprites e FPS |
| `fps [n]` | teto de FPS (0 = sem teto) |
| `ambient` | cor de luz ambiente atual |
| `warmth <x>` | esquenta/esfria a luz (-1 frio, 1 quente) |
| `mouse` | posição do mouse em tela e em mundo |
| `cursor` | liga/desliga a mira no tile sob o cursor |
| `close` | fecha o console (útil com `--cmd` antes de capturar) |
| `clear` | limpa o histórico |

O texto usa um atlas bitmap próprio em `assets/fonts/debug.png` e o mesmo
shader dos sprites. `--console` abre o console já na inicialização;
`--cmd "timescale 5"` executa um comando nesse momento (pode repetir).

## Mapas

O caminho principal é o **Tiled**: mapas `.tmx` com tilesets `.tsx`
externos, dados de camada em CSV. O motor lê o mapa e desenha; não há
matriz de números para editar à mão. O guia completo (como autorar,
propriedades, objetos, portas) está em `docs/TILED.md`.

O que o motor entende do `.tmx`:

- **Camadas de tile** na ordem do arquivo. Se uma camada mistura
  tilesets, ela é dividida em sub-camadas na leitura.
- **Vários tilesets**, com `firstgid` (o GID global vira id local).
- **Espelho/rotação** dos bits altos do GID (`X`/`Y`/`Z` no Tiled).
- **Tile objects** → `Prop`: sprite de tamanho livre, com âncora nos pés
  e colisor próprio (`solid`, `upright`, `collider_w`, `collider_h` no
  `.tsx` ou no objeto).
- **Retângulos `type="door"`** com `to_map`/`to_x`/`to_y` → portas sem
  código por porta.

As propriedades dos tiles podem ficar no `.tsx`; se não houver, o motor
cai num `.rules` ao lado da imagem (`<id> <nome> <solido> <em_pe>`), o
que mantém a arte antiga funcionando.

O formato de texto antigo continua abrindo como formato de teste
(`engine/scene/Tilemap.h`):

```
version 1
size <largura> <altura>
tilesize <pixels>
tileset <nome>
layers <n>
layer <nome> [tileset <nome>]
<altura linhas com largura inteiros, -1 = vazio>
```

Mapas de demonstração:

| id | arquivo | o que mostra |
| --- | --- | --- |
| `village` | `maps/village.map` | vila, NPCs, portas estáticas |
| `house` | `maps/house.map` | interior, volta para a vila |
| `atlas_demo` | `maps/atlas_demo.map` | dois atlas no mesmo mapa |
| `props_demo` | `maps/props_demo.map` | sprites maiores que um tile |
| `tiled` | `maps/map.tmx` | mapa do Tiled do usuário |
| `tiled_demo` | `maps/tiled_demo.tmx` | camadas, 3 tilesets, espelho, objetos e porta |

O catálogo `kMaps` em `game/Village.cpp` diz quais mapas existem e em
qual tile o jogador aparece. `map tiled_demo` troca em tempo real: o
tilemap é recarregado, os objetos do mapa anterior saem (menos o jogador)
e a câmera é reposicionada. A câmera centraliza mapas menores que a tela,
o que é o caso da casa (12×8 tiles).

Portas: no `.tmx` são objetos `door` (dados); nos mapas `.map` antigos,
a tabela `kDoors`. Em ambos os casos o jogador só precisa pisar na
célula.

## Assets

Nenhum asset de terceiros: tudo é desenhado por código com semente fixa.

```sh
python tools/gen_assets.py
```

Gera `assets/tiles/tileset.png`, `assets/tiles/tileset.rules`,
`assets/sprites/*.png` e `assets/maps/village.map`.

O atlas da fonte do console é separado:

```sh
python tools/gen_font.py
```

Ele requer Pillow e uma fonte monoespaciada do sistema, mas o PNG
resultante é versionado — o jogo não depende de Pillow em runtime.

## Testes

```sh
.\build\debug\vila-2d.exe --selftest
```

Valida spawn livre, borda do mapa sólida, deslocamento livre integral,
bloqueio por parede, caixa final válida, movimento diagonal e o relógio
(7 s = 10 min, fim do dia às 02:00, novo dia às 06:00, `timescale`).
Também executa comandos do console (`timescale` e `hour`) sem teclado.

## Decisões de arquitetura

- [0001 — OpenGL 3.3 em vez de Vulkan](docs/adr/0001-opengl-3.3-em-vez-de-vulkan.md)
- [0002 — SDL3 como camada de plataforma](docs/adr/0002-sdl3-como-plataforma.md)
- [0003 — POO simples em vez de ECS](docs/adr/0003-poo-simples-em-vez-de-ecs.md)
- [0004 — Renderizador 2D em lote](docs/adr/0004-renderizador-2d-em-lote.md)
- [0005 — Formato de mapa próprio](docs/adr/0005-formato-de-mapa-proprio.md)
- [0006 — Carregador de OpenGL próprio](docs/adr/0006-carregador-gl-proprio.md)
- [0007 — Relógio contínuo com mostrador quantizado](docs/adr/0007-relogio-continuo-com-tick.md)
- [0008 — Console de debug com fonte bitmap própria](docs/adr/0008-console-de-debug-com-fonte-bitmap.md)

Escopo técnico e roadmap: [DESIGN.md](DESIGN.md).
