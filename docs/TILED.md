# Tiled → motor: pipeline e manual

Como o motor lê mapas do Tiled. O código está em
`src/engine/scene/Tmx.{h,cpp}` (leitura do `.tmx`/`.tsx`) e
`src/engine/scene/Tilemap.cpp` (`loadTmx`: atlas, camadas, objetos).

Objetivo cumprido: o Tiled é o editor de mundo; o motor só lê `.tmx`/
`.tsx` e desenha. Casas, árvores, camadas e terreno saem do editor, não de
código. O `.map` antigo continua abrindo como formato de teste.

> Para autorar, pule direto para a **seção 13**. As seções 1–12 explicam
> o formato e as contas; são referência, não tarefa.

## 0. O pipeline

```
Tiled (você pinta)  ->  village.tmx + tiles/ground.tsx + PNGs
                              |
                              v
                    Tmx loader no motor
                              |
                              v
                    Tilemap / Prop / jogo
```

O motor deixa de ter formato próprio de mapa. O `.map` atual vira
formato de teste (ou morre no T5).

## 1. Vocabulário

| Termo | O que é |
| --- | --- |
| **TMX** | o mapa (XML) |
| **TSX** | um tileset (XML), normalmente externo ao mapa |
| **GID** | id global de um tile dentro do mapa: `firstgid + id local` |
| **firstgid** | onde o tileset começa na numeração global do mapa |
| **tile layer** | camada de tiles (matriz de GIDs) |
| **object layer** | camada de objetos (casas, árvores, pontos, áreas) |
| **tile object** | objeto que referencia um tile (`gid`) e tem tamanho livre |
| **property** | par nome/valor preso a um tile, objeto ou camada |
| **terrain set** | metadado de bordas/cantos usado pelo pincel de terreno |
| **automapping** | regras que o Tiled aplica ao editar, gerando tiles |

## 2. Configuração do Tiled (uma vez)

- **Mapa novo:** orientação *Orthogonal*, tamanho fixo, tile 16x16,
  render order *Right Down*, **Infinite desligado**.
- **Tilesets:** desmarque *Embed in map*. Assim cada tileset é um `.tsx`
  reutilizável, e o mapa só guarda `firstgid + source`.
- **Salvar:** o padrão do Tiled já é TMX (XML). Confirme em
  *Preferences → General → Save as*.
- **Dados da camada:** ao salvar, o Tiled grava `encoding="csv"` se você
  não usar compressão. Se aparecer `base64`, mude em
  *Preferences → General → Store tile layer data as* → **CSV**.

Não use mapa isométrico. A inclinação 3/4 do seu motor é só compressão
de Y na hora de desenhar; mapa isométrico dobraria a matemática.

## 3. Como o arquivo se parece

Mapa 3x2, uma camada de tile, um objeto:

```xml
<?xml version="1.0" encoding="UTF-8"?>
<map version="1.10" tiledversion="1.10.2" orientation="orthogonal"
     renderorder="right-down" width="3" height="2"
     tilewidth="16" tileheight="16" infinite="0"
     nextlayerid="3" nextobjectid="2">
 <tileset firstgid="1" source="tiles/ground.tsx"/>
 <layer id="1" name="ground" width="3" height="2">
  <data encoding="csv">
1,1,1,
1,3,1,
1,1,1
  </data>
 </layer>
 <objectgroup id="2" name="props">
  <object id="1" name="tree" gid="9" x="16" y="32" width="16" height="32">
   <properties>
    <property name="collider_w" type="int" value="8"/>
    <property name="collider_h" type="int" value="6"/>
    <property name="upright" type="bool" value="true"/>
   </properties>
  </object>
 </objectgroup>
</map>
```

Tileset externo (`assets/tiles/ground.tsx`):

```xml
<?xml version="1.0" encoding="UTF-8"?>
<tileset version="1.10" tiledversion="1.10.2" name="ground"
         tilewidth="16" tileheight="16" tilecount="64" columns="8">
 <image source="ground.png" width="128" height="128"/>
 <tile id="8">
  <properties>
   <property name="solid" type="bool" value="true"/>
   <property name="upright" type="bool" value="true"/>
  </properties>
 </tile>
</tileset>
```

Tileset de **imagens soltas** (cada prop é um PNG de tamanho próprio —
é assim que casa 64x48 e árvore 24x48 entram na paleta):

```xml
<tileset name="props" tilewidth="0" tileheight="0" tilecount="2" columns="0">
 <tile id="0"><image source="props/house.png" width="64" height="48"/></tile>
 <tile id="1"><image source="props/tree.png"  width="24" height="48"/></tile>
</tileset>
```

## 4. O modelo mental (como o motor resolve)

**Uma camada do TMX não pertence a um atlas.** Cada célula tem um GID, e
o GID resolve para um tileset. Na mesma camada pode haver tiles de dois
tilesets.

O motor não guarda um `Cell` por célula: ele **divide a camada em uma
sub-camada por atlas** na leitura. Cada sub-camada tem o seu grid de ids
locais e um grid paralelo de flags de espelho; células dos outros atlas
ficam `-1` (vazias). O desenho continua sendo "um atlas por camada", que
é o que o `Renderer` já faz bem.

Três consequências:

1. `solid` e `upright` são consultados no atlas **da sub-camada**.
2. A validação é `gid conhecido` + `localId < tilecount`; ids fora do
   atlas geram um aviso com a primeira célula problemática.
3. `layerCount()` conta sub-camadas: uma camada do Tiled com dois
   tilesets vira duas no motor. O `layerAtlas(i)` mostra qual é qual.

## 5. O que mudou no motor

| Antes | Agora |
| --- | --- |
| `Tilemap::load(path, tileset, rules)` | continua, mas `.tmx` ramifica para `loadTmx` |
| `layer <nome> tileset <nome>` | o GID diz o tileset; a camada é dividida |
| `.rules` com `id nome solido em_pe` | propriedades no `.tsx` (`.rules` ainda serve de fallback) |
| `prop nome x y` no `.map` | object layer do TMX (tile object → `Prop`) |
| `tileIdByName` | igual, mas por sub-camada/atlas |
| autotiling de 47 máscaras | terrain set + automapping no Tiled |
| ids locais validados contra 1 atlas | GIDs validados contra N tilesets |

Arquivos: `Tmx.cpp` lê o XML e resolve GIDs; `Tilemap.cpp` monta atlas,
sub-camadas, props e portas; `Village.cpp` transforma props em `Prop` e
portas em entradas.

## 6. Roteiro

Status: **T1, T2, T3 e T5 feitos**; T4 é trabalho de autoria no Tiled (o
motor não muda).

### T1 — abrir um mapa do Tiled ✓

> **Implementado** em `Tmx.cpp` + `Tilemap::loadTmx`. O gabarito de
> leitura `src/xml_skeleton.cpp` continua no repositório como laboratório
> (fora do CMake) para inspecionar um `.tmx` sem abrir o jogo.

- Parser XML (tinyxml2, já no projeto).
- Ler `<map>`: `width`, `height`, `tilewidth`, `tileheight`.
- Ler `<tileset firstgid source>` e o `.tsx` (imagem, `tilewidth`,
  `tileheight`, `tilecount`, `columns`).
- Ler `<layer>` com `<data encoding="csv">`.
- Resolver GID → tileset + id local.
- Desenhar com o `SpriteSheet`/`Material` que já existem.

**Aceite:** um mapa 4x3 com 3 ids diferentes aparece no jogo igual ao
Tiled. Compare lado a lado. → `assets/maps/map.tmx` e o demo
`tiled_demo.tmx` cobrem isso.

### T2 — camadas, tilesets e espelho ✓

- Várias camadas, na ordem do arquivo (a ordem é a oclusão).
- Vários tilesets no mesmo mapa, inclusive na mesma camada (divisão em
  sub-camadas).
- Flags de espelho/rotação aplicadas no UV (`Renderer::drawSpriteFlags`).
- Camada com `visible="0"` não desenha.

**Aceite:** chão + detalhes + props em camadas separadas; um tile
espelhado no Tiled aparece espelhado no jogo. → o demo tem as duas
camadas e células com `flipH`, `flipV`, `flipH|flipV` e diagonal.

### T3 — objetos grandes ✓

- `<objectgroup>` → lista de objetos.
- Objeto com `gid` = tile object: vira `Prop`.
- `x`,`y` do tile object é o **canto inferior esquerdo**.
- Propriedades `collider_w`, `collider_h`, `upright`, `solid` alimentam o
  `Prop`; o objeto sobrescreve o que veio do tile.
- A imagem vem do tileset de imagens soltas (`<tile id><image>`).

**Aceite:** casa e árvore posicionadas no Tiled, com colisão vinda das
propriedades, sem nenhuma linha de posição no código. → demo
`tiled_demo.tmx` (casa com colisor 44x12 sobrescrito no objeto).

### T4 — terreno e automação no editor

- Terrain set no Tiled para grama/terra/água. O pincel grava os ids
  finais; o motor não muda.
- Automapping para detalhes (cercas, flores, sombra de casa).
- Nenhuma máscara de 47 no motor.

**Aceite:** pintar terra no Tiled gera borda sozinha; o jogo desenha o
resultado sem saber o que é terreno.

### T5 — aposentar o formato antigo ✓ (parcial)

- `.tmx` é o caminho novo; `.map`/`.rules` continuam abrindo para não
  quebrar os mapas de teste e o autoteste.
- `tools/gen_assets.py` continua gerando a arte; o mapa de teste segue
  em `.map` até o `.tmx` da vila substituí-lo.

**Aceite:** trocar de mapa no jogo carrega dois `.tmx` diferentes. →
`map tiled` e `map tiled_demo` funcionam.

## 7. O parser XML mínimo

Não use `find("<layer")` nem regex. Atributos podem vir em qualquer
ordem, com aspas simples ou duplas, e comentários existem. Um tokenizer
de ~120 linhas resolve e dá erro com número de linha.

Esboço do laço:

```
i = 0
pilha = [raiz]
enquanto i < tamanho:
    pule espaços e texto
    se não achou '<': fim
    se começa "<?": pule até "?>"
    se começa "<!--": pule até "-->"
    se começa "</": leia nome, feche a pilha
    senão:
        leia nome até espaço, '>' ou '/'
        leia atributos nome="valor" até '>' ou '/>'
        crie nó, anexe em pilha.top()
        se não for auto-fechado ('/>'), empilhe
```

Decisões que valem a pena desde o início:

- **Entidades**: decodifique `&amp; &lt; &gt; &quot; &apos;` nos valores.
  Propriedade com aspas ou `&` aparece no Tiled.
- **Auto-fechado**: `<image .../>` não empilha.
- **Erro com linha**: conte `\n` até o offset e reporte
  `arquivo:linha: tag inesperada`.
- **UTF-8**: leia bytes crus; não converta para `wchar_t`.
- **Comentários**: o Tiled pode inserir; ignore.

Não implemente namespaces, DTD, CDATA nem entidades numéricas no v1.
O Tiled não usa isso no TMX/TSX.

## 8. As contas que erram

### GID e flags

```cpp
constexpr uint32_t kFlipH  = 0x80000000u;  // espelho horizontal
constexpr uint32_t kFlipV  = 0x40000000u;  // espelho vertical
constexpr uint32_t kFlipD  = 0x20000000u;  // anti-diagonal
constexpr uint32_t kHex    = 0x10000000u;  // rotação hexagonal
constexpr uint32_t kGidMask = 0x0FFFFFFFu;

uint32_t raw = ...;
bool flipH = (raw & kFlipH) != 0;
bool flipV = (raw & kFlipV) != 0;
bool flipD = (raw & kFlipD) != 0;
uint32_t gid = raw & kGidMask;
```

`gid == 0` é célula vazia. **Sempre** mascare antes de procurar o
tileset, senão um tile espelhado vira id gigante e não acha nada.

### firstgid

Guarde os tilesets em ordem crescente de `firstgid` e escolha o **último**
com `firstgid <= gid`. O id local é `gid - firstgid`. Nunca assuma que o
primeiro tileset começa em 1 (o Tiled pode começar em outro número).

### CSV

O texto tem vírgulas, quebras de linha e um espaço de indentação. Não
quebre por linha: troque `,` por espaço e leia inteiros com
`std::istringstream`. O último elemento pode vir seguido de vírgula.

### Âncora de objeto

- **Tile object** (`gid` presente): `x`,`y` é o canto **inferior
  esquerdo**. Os pés são `{x + width/2, y}`.
- **Retângulo/elipse/polígono** (sem `gid`): `x`,`y` é o canto
  **superior esquerdo**.

Confundir os dois é o erro mais comum: a casa aparece meia tile
deslocada.

### Caminhos relativos

`<image source="...">` dentro de um `.tsx` é relativo **ao `.tsx`**, não
ao mapa. `source` do `<tileset>` é relativo ao `.tmx`. Monte o caminho a
partir da pasta do arquivo que contém a referência.

### margin e spacing

Se o tileset tiver `margin` ou `spacing`, `id = linha*colunas + coluna`
não basta: o UV precisa de `margin + coluna*(tile+spacing)`. Se você
desenhar com margem 0, mantenha margem 0 na arte. `SpriteSheet` atual não
suporta os dois; ou estenda, ou proíba.

## 9. Como testar

1. **Mapa mínimo conhecido.** 3x3 com ids 1..9 em ordem. O teste confere
   a matriz lida contra o esperado, sem GPU.
2. **Comparação visual.** Mesmo mapa no Tiled e no jogo, lado a lado.
3. **Golden file.** Um TMX pequeno no repositório; o autoteste lê e
   confere largura, altura, número de camadas e o primeiro tile.
4. **Erro proposital.** Tire o `.tsx` do lugar e veja se a mensagem diz
   qual arquivo faltou, não "crash".

## 10. Armadilhas

1. `firstgid` não é id local.
2. Flags de espelho precisam ser mascaradas antes da busca.
3. Tile object ancora embaixo; retângulo ancora em cima.
4. Caminho de imagem é relativo ao `.tsx`.
5. Camada pode misturar tilesets — o modelo "um atlas por camada" morre.
6. Mapa infinito usa `<chunk>`; use tamanho fixo.
7. `gid="0"` em objeto é forma, não tile.
8. Tiled 1.9+ grava `class` onde antes era `type`.
9. Propriedade é string: `type="bool"` vale `"true"`, não `1`.
10. `renderorder` diferente de `right-down` muda a ordem das linhas.
11. `visible="0"` existe e deve ser respeitado.
12. Não parseie XML com `find`/regex; atributos têm ordem livre.
13. Tile layer também pode ter propriedades (ex.: `collision`), não só
    o tileset.
14. `tileoffset` existe em tilesets 3/4 e desloca o desenho; se usar,
    aplique no destino.

## 11. Terreno e automapping (por que o motor não precisa de máscara)

O **terrain set** do Tiled é metadado de edição: você pinta e o Tiled
grava os ids finais na camada. O motor vê ids, como qualquer tile.

O **automapping** é um conjunto de regras (arquivos `.tmx` numa pasta
`rules/`) que o Tiled aplica ao editar: "se houver grama em cima de
terra, coloque o tile de borda na camada de detalhes". Também grava ids.

Ou seja: autotiling de autoria não é problema do motor. O `docs/TILESETS.md`
continua útil para entender máscaras, mas a parte de resolver 47 máscaras
na carga deixa de ser necessária. Só volte a ela se o **gameplay** mudar
terreno (cavar, colocar caminho) — aí você precisa de um `retile(x,y)`
pequeno, com tabela pré-gerada.

## 12. Fontes

- TMX Map Format: https://doc.mapeditor.org/en/stable/reference/tmx-map-format/
- TSX/Tileset: https://doc.mapeditor.org/en/stable/reference/tmx-map-format/#tileset
- Using Tilesets (margin, spacing, image collection): https://doc.mapeditor.org/en/stable/manual/editing-tilesets/
- Terrains: https://doc.mapeditor.org/en/stable/manual/terrain/
- Automapping: https://doc.mapeditor.org/en/stable/manual/automapping/
- Object layers: https://doc.mapeditor.org/en/stable/manual/objects/

## 13. Autorando no Tiled (o que o motor entende)

### Mapa novo

1. **Map → New → Map**: *Orthogonal*, tamanho fixo, tile 16x16,
   *Infinite* desligado.
2. **Map → Add External Tileset**: escolha o `.tsx` (ex.: `ground.tsx`).
   Não use *Embed in Map*.
3. **Preferences → General → Store tile layer data as: CSV**.
4. Pinte as camadas. Nome delas é livre; a ordem no painel é a ordem de
   desenho (a de cima oclui).
5. Salve em `assets/maps/<nome>.tmx` e registre o id no jogo (abaixo).

### Adicionar o mapa ao jogo

Uma linha em `kMaps` (`src/game/Village.cpp`):

```cpp
{"meumapa", "maps/meumapa.tmx", 8, 8},
```

`spawnTileX/Y` é onde os pés caem no boot e no comando `map`. Depois:

```
map meumapa
```

### Propriedades de tile (no `.tsx`, dentro de `<tile id="...">`)

| Propriedade | Tipo | Efeito |
| --- | --- | --- |
| `name` | string | nome do tile (usado por `tileIdByName`, ex.: `tree`) |
| `solid` | bool | bloqueia a passagem |
| `upright` | bool | desenha em pé (sem a compressão 3/4) |
| `collider_w` | número | largura da pegada de um tile object |
| `collider_h` | número | altura da pegada |

Sem propriedades no `.tsx`, o motor procura um `.rules` ao lado da
imagem (`tileset.rules`) ou do `.tsx` (`ground.rules`), no formato
`<id> <nome> <solido> <em_pe>`. Assim a arte antiga continua valendo.

### Objetos: casa, árvore, placa

Use um **tileset de imagens soltas** (cada `<tile>` aponta um PNG, ver
seção 3) e arraste o tile para a *object layer*. O objeto pode ser
redimensionado no Tiled: o desenho é esticado, não fatiado.

- `gid` presente = sprite (`Prop`).
- A âncora é o **canto inferior esquerdo**; o motor usa
  `{x + width/2, y}` como pés.
- Propriedades no objeto vencem as do tile. Ex.: a casa do demo usa
  `collider_w=44`/`collider_h=12` só nela.
- Sem `collider_w`/`collider_h`, o objeto não bloqueia.

### Portas (sem código por porta)

Crie um **retângulo** (não tile object) sobre a célula em frente à porta
e dê a ele:

- `type` (ou `class`) = `door`
- propriedade `to_map` = id do mapa de destino (ex.: `house`)
- propriedade `to_x`, `to_y` = tile de chegada no destino

```xml
<object id="6" name="porta" type="door" x="176" y="160" width="16" height="16">
 <properties>
  <property name="to_map" value="house"/>
  <property name="to_x" value="6"/>
  <property name="to_y" value="6"/>
 </properties>
</object>
```

O motor dispara quando os pés entram em **qualquer célula coberta pelo
retângulo**. Um retângulo de 2 tiles num buraco da cerca é uma porta só
que funciona nas duas células. A porta de volta é outro objeto no mapa de
dentro, apontando para o mapa de fora — não precisa de tabela estática.

> O mapa de destino ainda precisa existir em `kMaps`. Interiores são
> mapas normais: pinte um cômodo em `assets/maps/casa_1.tmx`, registre
> `{"casa_1", "maps/casa_1.tmx", 6, 6}` e aponte a porta da vila para
> ele.

### Espelho e rotação

Pinte com **X** / **Y** / **Z** no Tiled (ou Ctrl+clique). O motor lê os
bits altos do GID e aplica no UV; não há nada a configurar.

### Conferir o arquivo sem abrir o jogo

```
build\xml_skeleton.exe assets\maps\map.tmx
```

Ele imprime a grade resolvida (`.` = vazio, `?` = id fora do tileset) e o
resumo de tilesets. É o teste mais rápido de TMX/TSX/CSV antes de rodar o
jogo. Para ver o resultado desenhado:

```
cmake --build build\debug
.\build\debug\vila-2d.exe --cmd "map tiled" --cmd "close"
```

O título mostra o FPS; `stats` no console mostra draw calls. Se o mapa
não abrir, o terminal diz o motivo (`[error] tilemap: ...`).

### Demo pronta

`assets/maps/tiled_demo.tmx` exercita tudo: 3 tilesets (dois de grade +
um de imagens soltas), 2 camadas (uma delas com dois tilesets), espelho,
5 objetos e uma porta para a casa. Regenerar:

```
python tools/gen_tiled_demo.py
```

Testar:

```
map tiled_demo     # spawn no caminho
tp 11 10           # em cima da porta -> entra na casa
map village        # volta
```

### Limites conhecidos

- Só mapa **ortogonal** e **finito**; isométrico/infinito dão erro claro.
- **Group Layer não é lido**: camadas dentro de um grupo são ignoradas
  (o loader avisa no terminal). Deixe as camadas na raiz do mapa.
- O **editor de colisão do tile** (shapes dentro de `<tile>`) é ignorado.
  Colisão é por propriedade: `solid`, `collider_w`, `collider_h`.
- Tileset de imagens soltas não desenha como camada de tiles (só como
  objeto). Para o chão, use um atlas de grade.
- `margin`/`spacing` no tileset não são suportados: mantenha 0.
- Um tileset por camada evita a divisão em sub-camadas (funciona, mas
  gera mais draw calls).
- O `.tmx` precisa estar em CSV **sem compressão**.
- `<animation>`, `offsetx/offsety`, `parallax` e `tileoffset` são
  ignorados.
- Id local além do `tilecount` não desenha (o loader avisa a primeira
  célula).
