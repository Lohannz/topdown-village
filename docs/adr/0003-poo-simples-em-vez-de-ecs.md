# 0003 — POO simples em vez de ECS

## Contexto

Jogos com muitos tipos de entidade costumam adotar Entity Component
System. O mundo aqui tem dezenas de objetos, não milhares.

## Decisão

Hierarquia de classes com herança:

```
Object
├── Character
│   ├── Player
│   └── Npc
```

Cada objeto carrega o próprio estado e sabe se desenhar. O mundo guarda
`std::vector<std::unique_ptr<Object>>`.

## Motivo

- ECS paga o custo quando há milhares de entidades com combinações de
  componentes e quando o cache importa. Aqui, `update` de 10 objetos
  custa microssegundos.
- A hierarquia é legível por quem nunca viu o projeto: `Npc` é um
  `Character`, que é um `Object`. Isso importa mais que performance
  que não está sendo gasta.
- ECS é fácil de errar: ordem de sistemas, queries, ciclo de vida.
  Adotá-lo cedo troca um problema real (organização) por um problema
  inventado (arquitetura de dados).

## Consequências

- Se o projeto crescer para milhares de entidades, a migração vai
  doer. O ponto de troca é `World::update` e `World::draw`, que já
  operam sobre uma coleção uniforme.
- Não existe composição de comportamento: um objeto que precisa de
  "animado" e "interagível" usa herança ou duplicação. Aceitável
  nesta escala.
