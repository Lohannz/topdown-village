#pragma once

#include "engine/core/GameTime.h"
#include "engine/core/Rect.h"
#include "engine/gfx/Camera.h"
#include "engine/scene/Object.h"
#include "engine/scene/Tilemap.h"

#include <memory>
#include <string>
#include <vector>

namespace ue {

class Input;
class Object;
class Renderer;

/// O mundo: mapa, objetos e câmera.
///
/// Ownership: `World` é dono dos `Object` (via `unique_ptr`) e dos
/// membros por valor (`Tilemap`, `Camera`). `m_player`, `m_drawOrder` e
/// `m_input` são referências não possuidoras; quem os registra deve
/// garantir que vivam mais que o mundo.
///
/// Também é o juiz da colisão. Objetos não consultam o mapa diretamente;
/// pedem para o mundo mover, o que mantém a regra de colisão num lugar só.
class World {
public:
    /// Carrega (ou recarrega) o tilemap e reajusta os limites da câmera.
    /// Não mexe nos objetos: quem decide o que sai e o que fica é o
    /// chamador (na troca de mapa, `Village::enter`).
    bool load(const std::string& mapPath, const std::string& tilesetPath, const std::string& rulesPath,
              Renderer& renderer);

    void add(std::unique_ptr<Object> object);

    /// Obstáculo estático que não é tile: o rodapé de uma casa, o tronco
    /// de uma árvore. O tilemap continua dono das regras de tile; isto
    /// complementa. Limpo a cada `load` (o obstáculo pertence ao mapa).
    void addStaticCollider(const Rect& box) { m_staticColliders.push_back(box); }

    /// Remove todos os objetos do mapa atual, exceto o jogador
    /// registrado em `setPlayer`. Usado na troca de mapas: o jogador
    /// atravessa a porta, os NPCs do mapa anterior não.
    void clearObjects();

    void setInput(Input* input) { m_input = input; }
    void setPlayer(Object* player) { m_player = player; }

    /// Quando capturado (console aberto), o jogador não lê o teclado.
    /// O resto da simulação continua normalmente.
    void setInputCaptured(bool captured) { m_inputCaptured = captured; }
    [[nodiscard]] bool inputCaptured() const { return m_inputCaptured; }

    void update(float dt);
    void draw(Renderer& renderer);

    [[nodiscard]] bool canOccupy(const Rect& box) const;

    /// Resolve o deslocamento eixo por eixo em passos de 1 pixel.
    /// Retorna o quanto foi de fato aplicado.
    [[nodiscard]] Vec2 moveWithCollision(const Rect& box, const Vec2& delta) const;

    [[nodiscard]] Tilemap& tilemap() { return m_tilemap; }
    [[nodiscard]] const Tilemap& tilemap() const { return m_tilemap; }
    [[nodiscard]] Camera& camera() { return m_camera; }
    [[nodiscard]] const Camera& camera() const { return m_camera; }
    [[nodiscard]] GameTime& time() { return m_time; }
    [[nodiscard]] const GameTime& time() const { return m_time; }
    [[nodiscard]] Input& input() { return *m_input; }
    [[nodiscard]] Object* player() const { return m_player; }
    [[nodiscard]] std::vector<std::unique_ptr<Object>>& objects() { return m_objects; }

private:
    Tilemap m_tilemap;
    Camera m_camera;
    GameTime m_time;
    std::vector<std::unique_ptr<Object>> m_objects;
    std::vector<Object*> m_drawOrder;
    std::vector<Rect> m_staticColliders;
    Input* m_input = nullptr;
    Object* m_player = nullptr;
    bool m_inputCaptured = false;
};

} // namespace ue
