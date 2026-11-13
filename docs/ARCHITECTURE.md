# Arquitetura — tipos, contratos e ownership

Este documento descreve o desenho orientado a objetos do projeto sem
repetir o óbvio: assume que você sabe o que é herança, função virtual,
classe abstrata e RAII. O objetivo é dizer **onde cada conceito é usado
aqui**, **qual é o contrato de cada classe** e **quem é dono de quê**.

## 1. Tipos de classe no projeto

| Tipo | Definição usada aqui | Exemplos |
| --- | --- | --- |
| **Abstrata** | Não instanciável; declara ao menos uma função virtual pura. Pode ter estado e métodos concretos. | `Object`, `Character` |
| **Concreta** | Instanciável; implementa todo o contrato herdado. | `Player`, `Npc`, `World`, `Tilemap`, `Renderer`, `GameTime`, `DebugConsole`, `TextRenderer` |
| **Tipo de valor** | Sem identidade própria; copiável, comparável, barato. | `Vec2`, `Rect`, `Color`, `Mat4`, `Material` |
| **Recurso RAII** | Dono de um handle (GPU, janela). Non-copyable, move-enabled, libera no destrutor. | `Window`, `Shader`, `Texture`, `Mesh`, `BitmapFont` |
| **Serviço** | Objeto sem estado de domínio que executa uma operação. | `Renderer`, `Input`, `Clock`, `Assets` |

`Object` **não é uma interface pura**: ele carrega estado
(`position`, `size`, `visible`) e implementa `bounds()`, `collider()` e
`depth()`. É uma **classe base abstrata**, não um protocolo sem dados.

## 2. Hierarquia de cena

```
Object                 (abstrata)
└── Character          (abstrata)
    ├── Player         (concreta)
    └── Npc            (concreta)
```

| Classe | Tipo | Contrato / o que implementa |
| --- | --- | --- |
| `Object` | abstrata | `update(float, World&) = 0` e `draw(Renderer&) = 0`. Fornece `bounds()`, `collider()`, `depth()` com implementação padrão e `virtual ~Object()`. |
| `Character` | abstrata | Implementa `draw()` e `collider()`; adiciona sprite sheet, `Animator`, direção e movimento. **Não** implementa `update()` — por isso continua abstrata. |
| `Player` | concreta | Implementa `update()`: lê `Input` via `World` e delega o deslocamento a `World::moveWithCollision`. |
| `Npc` | concreta | Implementa `update()`: vira para o jogador quando ele se aproxima e volta à pose original depois. |

Pontos de despacho dinâmico:

- `World::update` chama `object->update(dt, *this)` para cada objeto.
- `World::draw` chama `object->draw(renderer)` na ordem do y-sort.
- O y-sort chama `object->depth()`; a colisão chama `object->collider()`.
- `World` destrói via `unique_ptr<Object>`, o que exige o destrutor
  virtual em `Object`.

Invariantes que as subclasses devem respeitar:

- `position` é sempre o canto superior esquerdo do sprite.
- `depth()` é a base do sprite (`position.y + size.y`).
- Em `Character`, o `collider()` é centrado nos pés, não no sprite.
- `update()` pode alterar `position`, mas o movimento deve passar por
  `World::moveWithCollision` para respeitar a colisão.

## 3. Ownership e tempo de vida

| Dono | O que possui | Como |
| --- | --- | --- |
| `Game` | `Window`, `Renderer`, `DebugConsole`, `Input`, `World`, `Village` | membros por valor |
| `World` | todos os `Object` da cena, o `Tilemap`, a `Camera` e o `GameTime` | `std::vector<std::unique_ptr<Object>>` e membros por valor |
| `DebugConsole` | `TextRenderer`, histórico e registro de comandos | membros por valor |
| `TextRenderer` | `BitmapFont` (e a `Texture` do atlas) | membro por valor |
| `Character` | `SpriteSheet` (e a `Texture` dentro dele) | membro por valor |
| `Renderer` | `Mesh`, `Shader`, `Texture` branca | membros por valor |
| `Tilemap` | `SpriteSheet` do tileset | membro por valor |

Referências **não possuidoras** (quem aponta não controla o lifetime):

- `World::m_player` e `World::m_drawOrder` apontam para objetos que o
  próprio `World` possui. `Village::build` registra o ponteiro depois de
  `world.add(...)`.
- `World::m_input` aponta para o `Input` que o `Game` possui.

### Mapas

- `World::load` troca o `Tilemap` e reajusta os limites da câmera, mas
  **não** mexe nos objetos. Quem decide o que sai é `Village::enter`.
- `World::clearObjects` remove todos os objetos **exceto** `m_player`:
  o jogador atravessa portas, os NPCs do mapa anterior não.
- `Tilemap::load` zera `m_layers` antes de ler. Sem isso, recarregar um
  mapa no mesmo `Tilemap` empilharia as camadas antigas.
- `Village` guarda o catálogo `kMaps` (id, arquivo e tile de spawn) e é
  quem cria os objetos de cada mapa em `populate`.
- `Material::m_shader` e `Material::m_texture` apontam para `Shader` e
  `Texture` que o `Renderer` ou o `Character` possuem.
- `TextRenderer::m_material` aponta para o shader do `Renderer` e para a
  `Texture` do `BitmapFont`, que o próprio `TextRenderer` possui.

Consequências práticas:

- `Material` é um tipo de valor, mas seus ponteiros não são donos. Um
  `Material` só é válido enquanto o shader/textura apontados viverem.
- `Character::loadSprite` cria um `Material` apontando para
  `m_sheet.texture()`, que é um membro do próprio personagem. Por isso
  personagens vivem em `unique_ptr` e nunca são copiados/movidos: mover
  o objeto invalidaria o ponteiro interno.
- Em `Game`, a ordem de declaração dos membros importa. Eles são
  destruídos na ordem inversa: `Clock`, `Village`, `World`, `Input`,
  `Console`, `Renderer`, `Window`. Assim o mundo e o console (com seus
  materiais) morrem antes do `Renderer` que forneceu shader e textura.

## 4. RAII e recursos

`Window`, `Shader`, `Texture` e `Mesh` seguem o mesmo padrão:

- construtor padrão não adquire nada;
- `create`/`load`/`fromImage` adquirem o recurso;
- destrutor chama `destroy()`;
- cópia deletada, move disponível (`= default` ou implementado).

`Renderer` foge um pouco do padrão: usa `init()`/`shutdown()` explícitos,
porque depende de um contexto OpenGL já criado e porque o `Game` controla
o momento do desligamento.

## 5. Composição vs herança

A herança é usada **só** na hierarquia de cena (`Object` → `Character` →
`Player`/`Npc`). Todo o resto é composição:

- `World` **tem** `Tilemap`, `Camera`, `GameTime` e uma coleção de `Object`.
- `Character` **tem** `SpriteSheet`, `Animator` e `Material`.
- `Game` **tem** `Window`, `Renderer`, `DebugConsole`, `Input`, `World` e `Village`.
- `Renderer` **tem** `Mesh`, `Shader`, `Texture` e um lote de vértices.
- `DebugConsole` **tem** `TextRenderer` e uma coleção de comandos.

Não há ECS. O motivo está em
[ADR 0003](adr/0003-poo-simples-em-vez-de-ecs.md): com dezenas de
objetos, a hierarquia é mais legível e o custo de ECS não se paga.

## 6. Tempo: mecanismo e política

`GameTime`, em `engine/core`, é mecanismo puro: acumula minutos de jogo
contínuos a partir de `dt` real e deriva mostrador (`hour()`/`minute()`,
quantizados no tick) e iluminação (`dayProgress()`, contínuo). Não inclui
OpenGL, janela, input nem framerate.

`World` possui o `GameTime` e chama `advance(dt)` no topo de
`World::update`, antes dos objetos. Assim o relógio e a simulação usam a
mesma linha do tempo: pausar o passo fixo pausa os dois.

A política fica em `game/`:

- `Village::build` configura o dia 06:00–02:00 e o tick de 10 min / 7 s;
- `Game` aplica `--time-scale` e o comando `timescale` via
  `GameTime::setTimeScale`, que não reinicia o dia;
- `Game::step` verifica `dayEnded()` e decide a transição
  (`beginNextDay()`);
- `game::ambientAt()` mapeia a hora para a cor de luz ambiente.

O `Renderer` não sabe que horas são: `Game::render` calcula a cor e a
passa para `Renderer::begin`, que a envia no uniform `uAmbient`.

Detalhes em [ADR 0007](adr/0007-relogio-continuo-com-tick.md).

## 7. Console e texto

`DebugConsole`, em `engine/ui`, é um serviço com estado de depuração:
histórico, linha de edição e um vetor de comandos `std::function`. Ele
**não inclui SDL**: `Game` lê o texto de `Window::takeTextInput`, as
teclas de `Input` e chama `typeText`, `backspace` e `submit`.

Cada comando é registrado pelo jogo:

```cpp
console.registerCommand("timescale", "timescale <x>", [this](auto& args) {
    m_world.time().setTimeScale(std::stod(args[1]));
    return "ok";
});
```

A engine não conhece `hour`, `speed` ou qualquer variável de domínio; só
faz parsing, edição e desenho. `Game::registerConsoleCommands` concentra
a política.

Texto usa `BitmapFont` (atlas 8x12 versionado) e `TextRenderer`, que
emite um quad por caractere no mesmo shader dos sprites. No render,
`Renderer::beginUi(w, h)` fecha o lote do mundo, troca para projeção de
tela e zera `uAmbient`; depois o console desenha por cima. Enquanto está
aberto, `World::setInputCaptured(true)` impede o jogador de andar sem
parar o relógio nem os NPCs.

Detalhes em [ADR 0008](adr/0008-console-de-debug-com-fonte-bitmap.md).

## 8. Fronteiras entre camadas

```
main
└── game::Game
    ├── ue::Window / ue::Input / ue::Renderer
    ├── ue::DebugConsole ── ue::TextRenderer ── ue::BitmapFont
    ├── ue::World
    │   ├── ue::Tilemap ── ue::SpriteSheet ── ue::Texture
    │   ├── ue::Camera
    │   ├── ue::GameTime
    │   └── ue::Object* (Player, Npc, ...)
    └── game::Village (monta a cena e configura o relógio)
```

Regras:

- `engine/core` não depende de ninguém.
- `engine/gfx` depende de `core`.
- `engine/platform` depende de `core` e `gfx` (carregador de GL).
- `engine/ui` depende de `core` e `gfx`; não inclui `platform` nem `game`.
- `engine/scene` depende de `core` e `gfx`.
- `game` depende de `engine`; `engine` nunca inclui `game`.
- Nenhum objeto de cena chama OpenGL. Só `Renderer`, `Texture`, `Mesh`,
  `Shader` e `Window` tocam na API gráfica.

## 9. Como estender

Novo tipo de objeto do mundo:

1. Herde de `Object` (ou de `Character`, se for animado).
2. Implemente `update()` e, se necessário, `draw()`.
3. Adicione ao mundo com `world.add(std::make_unique<T>(...))`.
4. Se for controlado pelo jogador, chame `world.setPlayer(...)`.

Novo material/efeito visual:

1. Use `Renderer::createMaterial(texture)` para entrar no mesmo shader.
2. Se precisar de outro shader, adicione um caminho em `Renderer` — o
   flush do lote já ocorre na troca de material.

Novo mapa:

1. Gere o arquivo no formato de `assets/maps/village.map`.
2. Ajuste `assets/tiles/tileset.rules` para a colisão.
3. Carregue com `World::load`.

Nova regra dependente do tempo:

1. Leia o relógio de `world.time()` — não crie um segundo contador.
2. Se for comportamento de objeto, use `update(dt, world)`.
3. Se for política de jogo (horário de loja, spawn noturno), mantenha em
   `game/`, olhando `hour()`/`minute()` ou `dayProgress()`.
4. Se for visual, calcule a cor em `game/` e passe ao `Renderer`; não
   coloque regras de calendário no shader.

Novo comando de console:

1. Em `Game::registerConsoleCommands`, chame
   `m_console.registerCommand("nome", "ajuda", callback)`.
2. O callback recebe `const std::vector<std::string>&` e devolve uma
   string de resultado (ou vazia).
3. Valide argumentos e lance exceção só para entrada inválida; o console
   captura e imprime `erro: ...`.
4. Se o comando mudar estado do mundo, prefira métodos existentes
   (`setTimeScale`, `setMinutesOfDay`, `setSpeed`) a mexer em campos.
