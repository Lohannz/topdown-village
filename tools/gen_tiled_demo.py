#!/usr/bin/env python3
"""
Gera a demonstração de TMX que exercita tudo o que o motor lê do Tiled:

  assets/tiles/objects.tsx     tileset "image collection" (um PNG por tile)
  assets/tiles/props_atlas.tsx segundo atlas de grade (props.png, 8x16)
  assets/maps/tiled_demo.tmx   mapa 24x16 com 3 tilesets, 2 camadas de
                               tiles, espelho e uma object layer

O objetivo NÃO é ser arte final: é um mapa pequeno onde cada recurso do
formato aparece pelo menos uma vez. O mapa `tiled` (map.tmx) é o do
usuário; este aqui é o laboratório.

Uso:  python tools/gen_tiled_demo.py
"""

from __future__ import annotations

import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))

import gen_assets as ga

ROOT = ga.ROOT

W, H = 24, 16
TILE = 16

# Ids locais dos tiles de chão (assets/tiles/tileset.rules).
GRASS, GRASS_ALT, FLOWERS, DIRT, DIRT_ALT = 0, 1, 2, 3, 4
WATER, WATER_DEEP, SAND = 5, 6, 7
TREE, BUSH, ROCK, FENCE = 8, 9, 10, 11

# firstgid de cada tileset no mapa.
GROUND_FIRST = 1
PROPS_FIRST = 65   # props_atlas tem 8 tiles: 65..72
OBJECTS_FIRST = 73  # objects.tsx tem 4 tiles: 73..76

# Bits altos do GID.
FLIP_H = 0x80000000
FLIP_V = 0x40000000
FLIP_D = 0x20000000


def gid(local: int, first: int = GROUND_FIRST, flags: int = 0) -> int:
    return (local + first) | flags


# ------------------------------------------------------------------ tsx


def write_objects_tsx(path: str) -> None:
    """Tileset de objetos: cada tile é um PNG solto (image collection)."""
    tiles = [
        # id, nome, arquivo, largura, altura, solido, em_pe, colisor w/h
        (0, "house", "../props/house.png", 48, 32, "true", "true", 40, 10),
        (1, "tree", "../props/tree.png", 16, 32, "true", "true", 8, 6),
        (2, "bush", "../props/bush.png", 16, 12, "true", "false", 12, 5),
        (3, "rock", "../props/rock.png", 14, 10, "true", "false", 12, 6),
    ]

    lines = [
        '<?xml version="1.0" encoding="UTF-8"?>',
        '<tileset version="1.10" tiledversion="1.12.2" name="objects" '
        f'tilewidth="{TILE}" tileheight="{TILE}" tilecount="{len(tiles)}" columns="0">',
    ]
    for tid, name, image, w, h, solid, upright, cw, ch in tiles:
        lines.append(f' <tile id="{tid}" type="{name}">')
        lines.append(f'  <image source="{image}" width="{w}" height="{h}"/>')
        lines.append("  <properties>")
        lines.append(f'   <property name="solid" value="{solid}"/>')
        lines.append(f'   <property name="upright" value="{upright}"/>')
        lines.append(f'   <property name="collider_w" value="{cw}"/>')
        lines.append(f'   <property name="collider_h" value="{ch}"/>')
        lines.append("  </properties>")
        lines.append(" </tile>")
    lines.append("</tileset>")

    with open(path, "w", encoding="utf-8", newline="\n") as f:
        f.write("\n".join(lines) + "\n")


def write_props_atlas_tsx(path: str) -> None:
    """Segundo atlas de grade, só para provar a troca de atlas por célula.

    As regras vêm de assets/tiles/props.rules (fallback pelo nome da
    imagem), então este `.tsx` fica sem propriedades de propósito.
    """
    lines = [
        '<?xml version="1.0" encoding="UTF-8"?>',
        '<tileset version="1.10" tiledversion="1.12.2" name="props_atlas" '
        f'tilewidth="{TILE}" tileheight="{TILE}" tilecount="8" columns="8">',
        ' <image source="props.png" width="128" height="16"/>',
        "</tileset>",
    ]
    with open(path, "w", encoding="utf-8", newline="\n") as f:
        f.write("\n".join(lines) + "\n")


# ------------------------------------------------------------------ mapa


def build_ground() -> list[int]:
    """Chão: grama, caminho de terra, lago e areia na margem."""
    cells = [gid(GRASS)] * (W * H)

    def put(x: int, y: int, local: int, flags: int = 0) -> None:
        cells[y * W + x] = gid(local, GROUND_FIRST, flags)

    # Lago no canto superior direito, com borda de areia.
    for y in range(1, 5):
        for x in range(18, 23):
            put(x, y, WATER_DEEP if 2 <= x <= 21 and 2 <= y <= 3 else WATER)
    for x in range(17, 24):
        for y in range(0, 6):
            if cells[y * W + x] == gid(GRASS):
                put(x, y, SAND)

    # Caminho de terra ligando a esquerda à casa.
    for x in range(0, 18):
        put(x, 8, DIRT if x % 3 else DIRT_ALT)
        put(x, 9, DIRT_ALT if x % 3 else DIRT)
    for y in range(6, 12):
        put(11, y, DIRT if y % 2 else DIRT_ALT)
        put(12, y, DIRT_ALT if y % 2 else DIRT)

    # Manchas de grama alternativa, para o chão não ficar chapado.
    for x, y in ((3, 2), (7, 5), (16, 12), (4, 13), (20, 10)):
        put(x, y, GRASS_ALT)

    # Prova de espelho: quatro células com os mesmos bits do Tiled.
    put(2, 12, DIRT, FLIP_H)
    put(3, 12, DIRT, FLIP_V)
    put(4, 12, DIRT, FLIP_H | FLIP_V)
    put(5, 12, FLOWERS, FLIP_D)
    put(6, 12, FLOWERS, FLIP_H | FLIP_D)

    return cells


def build_detail() -> list[int]:
    """Camada decorativa. Mistura os dois ATLAS DE GRADE de propósito.

    O motor desenha um atlas por camada, então uma camada que pinta
    tiles de dois tilesets é dividida em sub-camadas na leitura. Este
    mapa prova isso: `layerAtlas` das sub-camadas é diferente.
    """
    # 0 = célula vazia no TMX (o Tiled nunca grava -1).
    cells = [0] * (W * H)

    def put(x: int, y: int, local: int, first: int = GROUND_FIRST, flags: int = 0) -> None:
        cells[y * W + x] = gid(local, first, flags)

    # Flores espalhadas.
    for x, y in ((5, 4), (9, 2), (14, 5), (3, 10), (19, 12)):
        put(x, y, FLOWERS)

    # Cerca de madeira do atlas de chão...
    for x in range(14, 18):
        put(x, 12, FENCE)

    # ...e uma cerca do OUTRO atlas, na mesma camada (firstgid 65).
    for x in range(14, 18):
        put(x, 13, 3, PROPS_FIRST)

    # Cerca normal ao lado da espelhada: a diferença é visível no jogo
    # (o mourão troca de lado), então dá para conferir o espelho a olho.
    put(2, 14, FENCE)
    put(3, 14, FENCE, GROUND_FIRST, FLIP_H)

    # Duas árvores de tile, uma espelhada.
    put(21, 7, TREE)
    put(2, 6, TREE, GROUND_FIRST, FLIP_H)

    return cells


def csv_block(cells: list[int], columns: int) -> str:
    rows = []
    for y in range(0, len(cells), columns):
        row = cells[y:y + columns]
        rows.append(",".join(str(c) for c in row) + ",")
    return "\n".join(rows)


def build_objects() -> list[dict]:
    """Objetos de tile e a porta (retângulo sem gid).

    Para tile object, x,y do Tiled é o canto INFERIOR esquerdo; a porta
    é um retângulo ancorado no canto superior esquerdo.
    """
    # feet = ponto entre os pés; x = feet.x - largura/2, y = feet.y.
    return [
        {"name": "house", "gid": gid(0, OBJECTS_FIRST), "feet": (176, 160),
         "width": 48, "height": 32, "props": {"collider_w": "44", "collider_h": "12"}},
        {"name": "tree", "gid": gid(1, OBJECTS_FIRST), "feet": (48, 128),
         "width": 16, "height": 32, "props": {}},
        {"name": "tree", "gid": gid(1, OBJECTS_FIRST), "feet": (96, 112),
         "width": 16, "height": 32, "props": {}},
        {"name": "bush", "gid": gid(2, OBJECTS_FIRST), "feet": (224, 192),
         "width": 16, "height": 12, "props": {}},
        {"name": "rock", "gid": gid(3, OBJECTS_FIRST), "feet": (304, 96),
         "width": 14, "height": 10, "props": {}},
        # Porta na frente da casa, nas células (11,10) e (12,10). Um
        # retângulo de 2 tiles vira DOIS gatilhos: o jogador entra em
        # qualquer um deles. É o mesmo caso de um buraco na cerca.
        {"name": "porta", "gid": 0, "type": "door", "rect": (176, 160, 32, 16),
         "props": {"to_map": "house", "to_x": "6", "to_y": "6"}},
    ]


def write_tmx(path: str) -> None:
    ground = build_ground()
    detail = build_detail()

    lines = [
        '<?xml version="1.0" encoding="UTF-8"?>',
        '<map version="1.10" tiledversion="1.12.2" orientation="orthogonal" '
        f'renderorder="right-down" width="{W}" height="{H}" '
        f'tilewidth="{TILE}" tileheight="{TILE}" infinite="0" '
        'nextlayerid="4" nextobjectid="7">',
        f' <tileset firstgid="{GROUND_FIRST}" source="../tiles/ground.tsx"/>',
        f' <tileset firstgid="{PROPS_FIRST}" source="../tiles/props_atlas.tsx"/>',
        f' <tileset firstgid="{OBJECTS_FIRST}" source="../tiles/objects.tsx"/>',
        f' <layer id="1" name="chao" width="{W}" height="{H}">',
        '  <data encoding="csv">',
        csv_block(ground, W),
        "  </data>",
        " </layer>",
        f' <layer id="2" name="detalhe" width="{W}" height="{H}">',
        '  <data encoding="csv">',
        csv_block(detail, W),
        "  </data>",
        " </layer>",
        ' <objectgroup id="3" name="objetos">',
    ]

    for oid, obj in enumerate(build_objects(), start=1):
        if obj["gid"] == 0:
            x, y, w, h = obj["rect"]
        else:
            feet_x, feet_y = obj["feet"]
            x = feet_x - obj["width"] / 2
            y = feet_y
            w, h = obj["width"], obj["height"]

        attrs = f'  <object id="{oid}" name="{obj["name"]}"'
        if obj["gid"] != 0:
            attrs += f' gid="{obj["gid"]}"'
        if obj.get("type"):
            attrs += f' type="{obj["type"]}"'
        attrs += f' x="{x:g}" y="{y:g}" width="{w:g}" height="{h:g}"'
        if not obj["props"]:
            lines.append(attrs + "/>")
            continue

        lines.append(attrs + ">")
        lines.append("   <properties>")
        for key, value in obj["props"].items():
            lines.append(f'    <property name="{key}" value="{value}"/>')
        lines.append("   </properties>")
        lines.append("  </object>")

    lines.append(" </objectgroup>")
    lines.append("</map>")

    with open(path, "w", encoding="utf-8", newline="\n") as f:
        f.write("\n".join(lines) + "\n")


def main() -> None:
    os.makedirs(os.path.join(ROOT, "assets", "maps"), exist_ok=True)
    write_objects_tsx(os.path.join(ROOT, "assets", "tiles", "objects.tsx"))
    write_props_atlas_tsx(os.path.join(ROOT, "assets", "tiles", "props_atlas.tsx"))
    write_tmx(os.path.join(ROOT, "assets", "maps", "tiled_demo.tmx"))
    print("ok: assets/tiles/objects.tsx")
    print("ok: assets/tiles/props_atlas.tsx")
    print("ok: assets/maps/tiled_demo.tmx")


if __name__ == "__main__":
    main()
