#pragma once

#include "engine/core/Color.h"
#include "engine/core/Vec2.h"
#include "engine/gfx/GL.h"

#include <cstddef>

namespace ue {

/// Vértice único do renderizador 2D. 20 bytes: posição, UV e cor.
/// Manter o layout compacto é o que permite milhares de sprites por lote.
struct Vertex {
    Vec2 position;
    Vec2 uv;
    Color color;
};

static_assert(sizeof(Vertex) == 20, "Vertex deve ter exatamente 20 bytes");

/// Geometria na GPU (VAO + VBO + EBO).
///
/// No renderizador 2D ele existe em um único modo: um lote dinâmico
/// pré-indexado para N quads. Cada quad usa 4 vértices e 6 índices.
class Mesh {
public:
    Mesh() = default;
    ~Mesh();

    Mesh(const Mesh&) = delete;
    Mesh& operator=(const Mesh&) = delete;

    /// Cria o lote dinâmico. Os índices são estáticos (0,1,2, 2,3,0 ...),
    /// então só os vértices são reenviados a cada flush.
    bool createBatch(int maxQuads);
    void destroy();

    /// Envia `count` vértices para o VBO. Deve ser múltiplo de 4.
    void upload(const Vertex* vertices, int count);

    /// Desenha os quads correspondentes a `vertexCount` vértices.
    void draw(int vertexCount) const;

    void bind() const;
    static void unbind();

    [[nodiscard]] int maxQuads() const { return m_maxQuads; }
    [[nodiscard]] bool valid() const { return m_vao != 0; }

private:
    unsigned int m_vao = 0;
    unsigned int m_vbo = 0;
    unsigned int m_ebo = 0;
    int m_maxQuads = 0;
};

} // namespace ue
