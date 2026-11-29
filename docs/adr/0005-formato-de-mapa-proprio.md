# 0005 — Formato de mapa próprio antes do Tiled

## Contexto

Mapas precisam de camadas de tiles com IDs e regras de colisão. A
ferramenta óbvia seria o Tiled (`.tmx`), mas integrá-lo exige parser
de XML, resolução do `.tsx`, offsets e encoding.

## Decisão

Formato texto trivial, de uma linha por linha do mapa:

```
version 1
size 80 60
tilesize 16
layers 2
layer ground
<80 inteiros por linha, -1 = vazio>
layer props
...
```

Colisão vem de um arquivo separado (`tileset.rules`), também texto:
`<id> <nome> <solido> <em_pe>`, com a última coluna opcional.

## Motivo

- O parser tem 60 linhas e nenhuma dependência. Isso permite ter mapa
  na tela no primeiro dia em vez de na segunda semana.
- O Tiled é a ferramenta certa para autorar conteúdo, não para
  destravar o motor. A migração é aditiva: `Tilemap` já isola o
  carregamento em `load()`.
- O formato é legível e versionável em diff, o que ajuda a depurar
  mudanças de mapa.

## Consequências

- Autoria manual de mapa é desconfortável. O mapa atual é gerado por
  `tools/gen_assets.py`, o que serve para testar o motor mas não para
  produzir conteúdo.
- Quando o Tiled entrar, `Tilemap::load` ganha um segundo caminho e o
  formato texto pode ser mantido como formato de teste.
