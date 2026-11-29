# Tilesets e autotiling

Referência de trabalho: como o `vila-2d` lê tilesets, o que falta para
autotiling, o formato decidido e o que você precisa desenhar.

Status:

| Passo | Estado |
| --- | --- |
| **A** — atlas por camada, id por nome | **feito** (54/54 no autoteste) |
| **B** — camada de terreno + máscara de 47 | desenhado, não implementado |
| **C** — editor com camadas e pincel de autotile | proposto |

## 1. Como funciona hoje

| Peça | Arquivo | O que faz |
| --- | --- | --- |
| Atlas | `assets/tiles/<nome>.png` | PNG recortado em células de `tilesize` |
| Regras | `assets/tiles/<nome>.rules` | `<id> <nome> <solido> <em_pe>` por tile |
| Mapa | `assets/maps/<nome>.map` | camadas nomeadas com matriz de ids |
| Carregador | `src/engine/scene/Tilemap.cpp` | recorta, valida e desenha |

O id de um tile é a posição no atlas, da esquerda para a direita, de cima
para baixo:

```
id = linha * colunas + coluna

atlas 8x8             ids
+----+----+----+     0  1  2  3
| 0  | 1  | 2  |     8  9 10 11
+----+----+----+    16 17 18 19
| 8  | 9  | 10 |     ...
+----+----+----+
```

`SpriteSheet` calcula colunas e linhas pelo tamanho real do PNG, então
qualquer atlas 16x16 funciona: 8x8, 32x8, 8x1, retangular. Não existe
tamanho fixo.

## 2. O que o Passo A acrescentou

- **`tileset <nome>` no header do mapa** — atlas padrão de todas as
  camadas.
- **`layer <nome> tileset <nome>`** — uma camada pode usar outro atlas.
  Duas camadas com o mesmo atlas compartilham textura e material.
- **Id é local ao atlas.** A célula 8 pode ser árvore em `props` e grama
  em `chao`. Por isso `isSolidTile`, `isUprightTile` e `tileIdByName`
  recebem a camada.
- **Nomes em vez de números.** `kTreeName = "tree"` e `kDoorName = "door"`
  no `Game`; o id vem de `tileIdByName(nome, camada)`. Redesenhar o atlas
  não quebra mais o corte de árvore nem a porta.
- **Aviso de id fora do atlas.** `SpriteSheet::uv` faz wrap do índice; o
  carregador agora confere cada camada na carga e avisa
  (`camada 1 tem 3 ids fora do atlas 'props' (8 tiles); primeiro em 4,7`).
  Desenhar um tile errado em silêncio é o pior resultado possível para
  dado autoral.

Prova viva: `assets/maps/atlas_demo.map` usa `tileset tileset` no chão e
`layer props tileset props` nos objetos. Gere com
`python tools/gen_demo_atlas.py`, abra com `map atlas_demo`. Screenshot em
`docs/atlas-demo.png`.

```
version 1
size 18 12
tilesize 16
tileset tileset
layers 2
layer ground
<ids do atlas tileset>
layer props tileset props
<ids do atlas props>
```

## 3. Por que autotiling não cabia no modelo antigo

Autotiling precisa do contrário do que o mapa guardava: em vez do desenho
final, a célula diz **o que ela é** (grama, terra, água) e o motor escolhe
o desenho olhando os vizinhos. Além disso, um esquema com 47 desenhos por
terreno é impossível de manter com ids fixos espalhados em `.map`.

## 4. Vocabulário

| Termo | Significado |
| --- | --- |
| **Atlas** | um PNG de tiles, com nome (`chao`, `props`) |
| **Célula** | um quadrado do atlas, do tamanho de `tilesize` |
| **Id local** | posição da célula dentro de um atlas |
| **Camada** | matriz desenhada em ordem; a ordem é a oclusão |
| **Terreno** | o material de uma célula: grama, terra, água |
| **Máscara** | 8 bits dizendo quais vizinhos são do mesmo terreno |
| **Blob** | conjunto de tiles que cobre todas as máscaras (47 no caso completo) |
| **Variante** | tiles alternativos para a mesma máscara, escolhidos por posição |
| **Bake** | gravar o id final no mapa (o oposto de resolver na carga) |

## 5. Esquemas de autotiling — comparação

| Esquema | Tiles | Usa | Diagonais | Canto interno | Risco de tile errado |
| --- | --- | --- | --- | --- | --- |
| **4 bits por canto** (marching squares) | 16 | os 4 cantos | sim | sim | **alto**: corredor de 1 tile e curva côncava usam o mesmo desenho |
| **4 bits por aresta** | 16 | as 4 arestas | não | não | médio para chão, bom para cerca/estrada |
| **Blob de 47** | 47 | 4 arestas + 4 cantos, com restrição | sim, correta | sim, dedicado | **baixo** |
| **8 bits crus (mixed)** | 256 | os 8 vizinhos | sim | sim | mínimo, mas arte inviável |

Conclusão: **blob de 47**. É o único que fecha ao mesmo tempo diagonal,
canto interno e corredor fino — exatamente os casos que aparecem num
top-down com trilha de terra e rio. O 16-tile é mais barato de desenhar,
mas erra justamente no corredor de 1 tile.

Custo real de arte: 47 desenhos, mas só ~9 são peças novas (base, 4 bordas,
4 cantos internos); o resto é composição.

## 6. Como o Stardew Valley faz (para não mitificar)

Documentado na wiki de modding, mantida pela comunidade:

- mapas em `.tmx` (Tiled) ou `.tbin`, tiles de 16x16;
- várias tilesheets por mapa, e **a ordem delas importa** — trocar a ordem
  faz o jogo ler o tile errado;
- cada `.tsx` guarda animações, propriedades e **terrain sets** do Tiled;
- o `.tmx` guarda o **gid concreto** de cada célula.

Ou seja: no Stardew o autotiling é **ajuda de pintura**; o que o jogo lê é
o id já resolvido. *Dedução*: por isso não existe "terreno lógico" no
formato lido pelo jogo. O ajuste de paths quando o jogador cava é lógica
de gameplay escrevendo ids, não autotiling de autoria — e essa parte é
observação/decompilação da comunidade, sem fonte primária.

Nossa escolha é diferente de propósito (resolver na carga), porque aqui o
atlas vai ser redesenhado muitas vezes e ids prontos quebrariam o mapa a
cada mudança de layout.

## 7. Formato do terreno (Passo B, proposto)

**Uma camada por terreno.** A camada guarda pertinência (`1` pertence,
`-1` não), não id. O desenho do terreno de cima tem borda em alfa, então
o de baixo aparece por baixo — assim dois terrenos nunca precisam de tiles
combinados, e 3+ terrenos não explodem em combinações.

No mapa:

```
layer grass  terrain grass
layer dirt   terrain dirt
layer props  tileset props
```

`terrain <nome>` carrega `assets/tiles/<nome>.terrain`, que declara o
atlas e a tabela:

```
# assets/tiles/dirt.terrain
version 1
atlas chao

# terreno <nome> <primeiroId> <modo> <edge>
#   modo: blob (47) | corner (16, previsto, não implementado)
#   edge: o que conta como "fora do mapa" -> empty (borda) | same (vaza)
terrain dirt 48 blob empty

# Tabela máscara -> id. Opcional: sem ela, vale a ordem canônica da
# seção 9 a partir de <primeiroId>. Existe para reposicionar tiles.
table dirt
    0    48
    1    49
    4    50
    5    51
  255    94
endtable

# Variantes: a mesma máscara com vários desenhos, sorteados por posição.
variant dirt 255  94 95 96

# Animação: frames extras e duração única (como o Tiled/TBW).
anim dirt 255  97 98 99 180
```

Regras:

- `variant` só em máscara de interior (255) ou isolada (0). Em borda,
  variar vira ruído.
- A escolha da variante é **hash da posição**, não `rand()` na hora de
  desenhar: senão o mapa pisca ao recarregar.
- `edge empty` desenha borda na beirada do mapa; `edge same` faz o terreno
  vazar para fora (bom para água).

## 8. A máscara

Oito vizinhos, sentido horário a partir do norte (a mesma ordem do `wangid`
do Tiled):

```
 bit 0  N     bit 1  NE    bit 2  E     bit 3  SE
 bit 4  S     bit 5  SW    bit 6  W     bit 7  NW

 NW  N  NE      128  1  2
  W  .  E       64   .  4
 SW  S  SE       32  16  8
```

`same()` compara **pertinência ao terreno**, não igualdade de id — com
variantes, o id muda e a máscara não pode mudar junto.

### Canonização

Um canto só existe se **as duas arestas adjacentes** forem do terreno:

```
se N ou E não são deste terreno: NE = 0
se E ou S não são deste terreno: SE = 0
se S ou W não são deste terreno: SW = 0
se W ou N não são deste terreno: NW = 0
```

Isso leva 256 combinações possíveis a **47 válidas**. Decomposição
(verificada por enumeração):

| cantos ativos | máscaras |
| --- | --- |
| 0 | 16 |
| 1 | 16 |
| 2 | 10 |
| 3 | 4 |
| 4 | 1 |
| **total** | **47** |

Por outro lado, contando por arestas: 0 aresta = 1, 1 = 4, 2 adjacentes =
8, 2 opostas = 2, 3 = 16, 4 = 16 → também 47. As duas contagens fecham.

O 48º slot existe porque conjuntos vendidos como "3x3 / 48 tiles" incluem
o caso "centro desligado" — para nós isso é `-1`, não precisa de arte.

## 9. Ordem canônica dos 47 tiles (layout do atlas)

Bloco de 8 colunas x 6 linhas (128x96 px), agrupado por número de cantos e,
dentro do grupo, máscara crescente:

```text
linha 0:    0    1    4    5   16   17   20   21
linha 1:   64   65   68   69   80   81   84   85
linha 2:    7   23   28   29   71   87   92   93
linha 3:  112  113  116  117  193  197  209  213
linha 4:   31   95  119  124  125  199  215  221
linha 5:  241  245  127  223  247  253  255    —
```

Como ler: `255` é o interior (cercado de si mesmo), `0` é o tile isolado,
`5` é uma peça com norte e leste, `85` é o "T" com os quatro cardinais.
O slot vazio é o último (índice 47).

Com essa ordem, `terrain dirt 48 blob empty` sem `table` já funciona: o
motor soma o índice da máscara na lista ao primeiro id.

## 10. O que o motor faz na carga

```
para cada camada:
    escolher o atlas (tileset <nome> ou o atlas do terreno)
    se a camada é `terrain <nome>`:
        máscara = 8 vizinhos que pertencem ao terreno
        máscara = canonizar(máscara)
        id = tabela[máscara] (ou primeiroId + índice canônico)
        id = variante(id, x, y) se houver
    guardar (id resolvido, terreno lógico)
```

Custo: uma passada O(n). 80x60 = 4800 células, microssegundos.

**Manter a grade lógica em memória** (um byte por célula) não é luxo: no
dia em que o jogo mudar terreno (cavar, colocar caminho), `retile(x, y)`
recalcula a célula e as 8 vizinhas. Sem a grade lógica, isso exige
refatorar o carregador. Decisão: guardar as duas.

## 11. Passos

| Passo | Entrega | Prova |
| --- | --- | --- |
| **A** | atlas por camada, id por nome, aviso de id inválido | `map atlas_demo` com dois atlas; 54/54 |
| **B** | camada de terreno, máscara 47, variantes, comando `bake` | uma mancha de terra com borda desenhada sozinha |
| **C** | editor com camadas e pincel de autotile | pintar e ver a borda ao vivo |

## 12. O que desenhar

**Por atlas:** células de 16x16, fundo transparente onde não há tile.
Atlas pequenos e focados (`chao`, `casas`, `objetos`) são mais fáceis de
redesenhar que um 512x512 com tudo.

**Por terreno com autotiling:** um bloco 8x6 (48 slots, 47 usados) na
ordem da seção 9.

Dicas que valem antes de desenhar 47 tiles:

- **interior (255) primeiro**: é o tile que mais aparece. Só depois bordas.
- **borda de 2-3 px**, não de 1 px: no zoom 3x a borda de 1 px fica dura.
- **canto interno** (as peças com uma diagonal do outro terreno) é o que
  mais aparece em curva e o mais esquecido.
- **desenhe pensando no 16x12**: a câmera 3/4 comprime o Y em 0.75, então
  detalhe de 1 px no topo/base do tile fica esmagado. Melhor: desenhar a
  borda mais para dentro.
- **terreno de cima com alfa**: só o terreno base precisa ser opaco nos 47.
- **variantes só de interior** (linha extra no atlas).
- **água**: 1 blob estático + 3 frames do tile cheio. Animação de borda
  d'água (47 x 4 frames) não vale no começo.

## 13. Armadilhas

1. **Wrap silencioso de id.** Já tratado no Passo A com aviso na carga.
2. **Máscara 0 sem arte.** Todo mundo desenha os 46 "com vizinho" e esquece
   o tile sozinho. Ele aparece no primeiro tile solto.
3. **Bordas do mapa.** Misturar `edge same` e `edge empty` na mesma camada
   faz borda aparecer no meio do nada.
4. **Terreno em camada de objeto.** Árvore e casa não entram no autotile:
   elas precisam de ordem por `y` da base. `em_pe` só em camada de objeto.
5. **Sangramento de atlas.** `GL_NEAREST` já está ligado; se ainda sangrar,
   1 px de padding por célula.
6. **Determinismo.** Variante por hash da posição, nunca `rand()` no draw.
7. **Editor e motor divergirem.** O editor precisa usar a mesma
   canonização, senão o erro só aparece no runtime.
8. **Ordem das camadas é oclusão.** Reordenar linhas do header muda o mapa
   visualmente. Comente isso no arquivo.
9. **Autotile só na carga.** Ver `retile` na seção 10.

## 14. Fontes

- Tiled, *Using Terrains* (corner/edge/mixed, 16/16/256, 47, 15 com
  rotação, probabilidade): https://doc.mapeditor.org/en/stable/manual/terrain/
- Tiled, *TMX Map Format* (`wangid`, `<animation>` frame/duração):
  https://doc.mapeditor.org/en/stable/reference/tmx-map-format/
- BorisTheBrave, *Classification of Tilesets* (`S-V2E2-Blob`, a regra
  `aresta = 0 => canto = 0`, 16 tiles para 2-corner/2-edge):
  https://www.boristhebrave.com/2021/11/14/classification-of-tilesets/
- BorisTheBrave, *Beyond Basic Autotiling* (explosão combinatória,
  autotiling em camadas, "ripple" do Tiled):
  https://www.boristhebrave.com/2021/09/12/beyond-basic-autotiling/
- Godot, *Using TileSets* (3 modos de terrain, peering bits, padding):
  https://docs.godotengine.org/en/stable/tutorials/2d/using_tilesets.html
- Stardew Valley Wiki, *Modding:Maps* (`.tmx`/`.tbin`, 16x16, camadas,
  ordem de tilesheets, terrain types, animação com duração fixa):
  https://stardewvalleywiki.com/Modding:Maps
- Unity, *Rule Tile* (regras 3x3 `This`/`Not This`/`Don't Care`):
  https://docs.unity3d.com/Packages/com.unity.2d.tilemap.extras@1.6/manual/RuleTile.html
- RPG Maker Web, *How Autotiles Work* (bloco 2x3, 4 minitiles por tile):
  https://www.rpgmakerweb.com/blog/classic-tutorial-how-autotiles-work

Fatos verificados nesta pesquisa: a contagem 47, a decomposição
16/16/10/4/1, a regra de canonização e a tabela de layout da seção 9
(por enumeração). As páginas acima sustentam as afirmações sobre cada
ferramenta. A explicação do 48º tile e a conclusão sobre o bake do
Stardew são dedução, não documentação oficial.
