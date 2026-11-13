# Cookbook

Receitas curtas para mudar o jogo sem precisar lembrar do projeto inteiro.

**Como usar:** cada receita tem *objetivo*, *onde mexer*, *passos* e *prova*.
Números de linha envelhecem; procure pelo **símbolo** (nome da função, da
constante) com `grep` ou com o "ir para símbolo" do editor.

Antes de qualquer receita, o ciclo básico:

```powershell
$env:PATH = 'C:\msys64\mingw64\bin;' + $env:PATH
cd C:\Users\lohan\Documents\AI-Agent\projects\vila-2d
cmake --build build\debug
.\build\debug\vila-2d.exe --selftest
```

```powershell
# rodar
.\build\debug\vila-2d.exe

# rodar sem abrir janela e gravar um frame
.\build\debug\vila-2d.exe --frames 5 --cmd "map house" --screenshot build\teste.png
```

> Regra do projeto: **uma frase, um arquivo, uma prova.**
> Se a mudança não cabe numa frase com gatilho e resultado observável,
> o escopo está grande demais.

---

## Onde fica cada coisa

| Assunto | Arquivo |
| --- | --- |
| loop principal, input, render, comandos, autoteste | `src/game/Game.cpp` |
| spawn, NPCs, catálogo de mapas | `src/game/Village.cpp` |
| mapa, tiles, colisão, objetos do mundo | `src/engine/scene/Tilemap.*`, `World.*` |
| câmera (zoom, follow, screen↔world) | `src/engine/gfx/Camera.*` |
| teclado e mouse | `src/engine/platform/Input.*` |
| console | `src/engine/ui/DebugConsole.*` |
| interação por hold | `src/game/Interactable*.h`, `src/game/TileTarget.*` |
| dados (mapas, tiles, sprites) | `assets/` |

---

## 1. Adicionar um comando no console

**Objetivo:** `meucomando` fazer algo e devolver uma linha de resposta.

**Onde:** `Game::registerConsoleCommands` em `src/game/Game.cpp`.

```cpp
m_console.registerCommand("meucomando", "descricao no help",
                          [this](const std::vector<std::string>& args) {
                              if (args.size() < 2) {
                                  return std::string("uso: meucomando <valor>");
                              }
                              return "recebi: " + args[1];
                          });
```

`args[0]` é o nome do comando. O retorno aparece no console.

**Prova:** abrir o console (`F1`) e digitar `help` — o comando tem que estar
listado — e depois `meucomando teste`.

---

## 2. Adicionar um NPC

**Objetivo:** um personagem parado em um tile, com falas.

**Onde:** `Village::populate` em `src/game/Village.cpp`.

```cpp
auto novo = std::make_unique<ue::Npc>();
if (!novo->loadSprite(ue::assets::path("sprites/npc_novo.png"),
                      16, 24, renderer)) {
    return false;
}
novo->setFeet(feetAt(41, 31));
novo->configure("Nome", {"Primeira fala.", "Segunda fala."}, ue::Direction::Down);
world.add(std::move(novo));
```

O sprite precisa existir. Para gerar um: adicione uma paleta em `outfits`
dentro de `tools/gen_assets.py` e rode `python tools/gen_assets.py`.
A folha precisa ter as 4 linhas de direção (baixo, cima, esquerda, direita).

**Prova:** `map village`, andar até o NPC e ver a fala aparecer.

---

## 3. Ajustar o corte da árvore

**Onde:** `src/game/Game.cpp` (namespace anônimo no topo) e `src/game/TileTarget.cpp`.

| O que mudar | Símbolo |
| --- | --- |
| id do tile que é árvore | `kTreeTile` |
| tempo segurando | `kBreakSeconds` |
| alcance (1 tile) | `inReach` |
| o que acontece ao completar | `TileTarget::onInteractComplete` |
| quem pode ser alvo | `TileTarget::canInteract` |

`setTile(x, y, -1, layer)` apaga o tile. Trocar por `16` faria aparecer o
tile 16 (precisa existir no tileset e no `tileset.rules`).

**Prova:** segurar o botão esquerdo numa árvore ao lado; a barra enche e o
terminal mostra `arvore derrubada em X,Y`. O `--selftest` tem um teste
ponta a ponta que derruba uma árvore real.

---

## 4. Criar um mapa novo

**Objetivo:** um arquivo de mapa novo, carregável por `map <id>`.

**Onde:** `assets/maps/` + `kMaps` em `src/game/Village.cpp`.

**Passos:**

1. Copie `assets/maps/house.map` e ajuste o cabeçalho:
   ```
   version 1
   size <largura> <altura>
   tilesize 16
   layers 2
   layer ground
   <altura linhas com largura inteiros>
   layer props
   <altura linhas com largura inteiros>
   ```
2. Cada linha precisa ter **exatamente** `largura` números. `-1` = vazio.
3. Os ids vêm do grid do `tileset.png` (8×8 células de 16 px, id = linha*8 + coluna).
4. O que é sólido está em `assets/tiles/tileset.rules` (`<id> <nome> <solido>`).
5. Adicione uma linha no catálogo:
   ```cpp
   constexpr MapEntry kMaps[] = {
       {"village", "maps/village.map", 40, 30},
       {"house", "maps/house.map", 6, 6},
       {"minha_casa", "maps/minha_casa.map", 4, 4},   // <- aqui
   };
   ```

**Prova:** `.\build\debug\vila-2d.exe --cmd "map minha_casa" --frames 5 --screenshot build\m.png`
e abrir `build/m.png`.

**Armadilha:** `tools/gen_assets.py` **regenera** `village.map` e
`tileset.png`. Se você editou esses arquivos à mão, rodar o gerador
sobrescreve tudo. Para mapas novos (como `house.map`) não há problema.

---

## 5. Fazer uma porta trocar de mapa

**Objetivo:** pisar num tile e ir para outro mapa.

**Onde:** `Game::step` (registro do gatilho) e `Village::enter` (a troca).

**Passos:**

1. Torne a porta atravessável em `assets/tiles/tileset.rules`:
   `14 door 0`.
2. No `step`, depois de `m_world.update(dt)`, leia o tile dos pés:
   ```cpp
   const ue::Character* player = static_cast<ue::Character*>(m_world.player());
   const int tile = m_world.tilemap().tileSize();
   const int tx = static_cast<int>(player->feet().x / tile);
   const int ty = static_cast<int>(player->feet().y / tile);
   if (m_world.tilemap().tileAt(tx, ty, 1) == 14) {
       m_village.enter(m_world, m_renderer, "house");
   }
   ```
3. Cuidado: `enter` recarrega o mapa e limpa os objetos. Não chame em todo
   passo — uma porta precisa de um "já estou trocando" ou de comparar o
   mapa atual (`m_village.mapId()`).

**Prova:** andar até a porta e ver o mapa trocar no terminal
(`vila: mapa 'house' ...`).

---

## 6. Adicionar um teste no autoteste

**Onde:** `Game::runSelfTest` em `src/game/Game.cpp`.

```cpp
checks.push_back({"nome do teste", condicao_booleana});
```

O resumo final conta sozinho (`autoteste: N/N passaram`). Testes de lógica
pura não precisam de janela nem mouse.

**Prova:** `--selftest` e o contador aumentar.

---

## 7. Armadilhas que já custaram tempo

| Problema | Causa | Solução |
| --- | --- | --- |
| mapa com camadas dobradas | `Tilemap::load` empilhava `m_layers` | zerar no início do `load` (já feito) |
| hold de 1,5 s nunca completa | 90 × `1/60` em `float` = `1,4999999` | acumular em `double` |
| NPC da vila aparece na casa | `World` não sabia limpar objetos | `World::clearObjects()` (já feito) |
| clique quebra árvore longe | não havia regra de alcance | `inReach` (já feito) |
| jogo rápido demais / FPS 10 | `m_clock.tick()` fora do `while` | `delta` dentro do loop |
| console e jogo reagindo juntos | input não capturado | `m_console.isOpen()` / `World::inputCaptured` |

---

## 8. Como pedir ajuda (modo navegador)

Mande nesse formato:

```
Objetivo: quando eu pisar na porta, quero ir para a casa.
Onde estou: Game::step, linha ~84.
O que tentei: if (tileAt(...) == 14) { enter(...); } -> troca em loop.
Saída: entra e sai da casa sem parar.
```

Eu respondo com **onde** mexer (`arquivo:linha`), o **porquê** e qual
conceito está em jogo — sem escrever o código, a não ser que você peça.
Se você pedir "implementa", eu implemento; caso contrário, o código é seu.

Antes de pedir, tente isto: escreva a frase do objetivo e rode `--selftest`.
Metade dos problemas aparece como teste falhando, e não como dúvida.

---

## 9. Git

Um commit por passo que funciona. Nunca commite `build/` (já está no
`.gitignore`).

```powershell
git status --short
git diff                      # o que mudou, linha por linha
git add projects/vila-2d
git commit -m "vila-2d: porta liga casa e vila"
git log --oneline -5
```

Se algo quebrou e você quer voltar só um arquivo:

```powershell
git checkout -- projects/vila-2d/src/game/Game.cpp
```

Isso descarta as mudanças **não commitadas** daquele arquivo.
