#include "engine/gfx/Mesh.h"

#include "engine/core/Log.h"

#include <cstdint>
#include <vector>

namespace ue {

Mesh::~Mesh() { destroy(); }

bool Mesh::createBatch(int maxQuads) {
    destroy();
    m_maxQuads = maxQuads;

    std::vector<std::uint32_t> indices;
    indices.reserve(static_cast<std::size_t>(maxQuads) * 6);
    for (int quad = 0; quad < maxQuads; ++quad) {
        const auto base = static_cast<std::uint32_t>(quad * 4);
        indices.push_back(base + 0);
        indices.push_back(base + 1);
        indices.push_back(base + 2);
        indices.push_back(base + 2);
        indices.push_back(base + 3);
        indices.push_back(base + 0);
    }

    glGenVertexArrays(1, &m_vao);
    glGenBuffers(1, &m_vbo);
    glGenBuffers(1, &m_ebo);

    glBindVertexArray(m_vao);

    glBindBuffer(GL_ARRAY_BUFFER, m_vbo);
    glBufferData(GL_ARRAY_BUFFER, static_cast<GLsizeiptr>(sizeof(Vertex)) * maxQuads * 4, nullptr, GL_DYNAMIC_DRAW);

    glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, m_ebo);
    glBufferData(GL_ELEMENT_ARRAY_BUFFER,
                 static_cast<GLsizeiptr>(indices.size() * sizeof(std::uint32_t)),
                 indices.data(), GL_STATIC_DRAW);

    // location 0: posição
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, sizeof(Vertex),
                          reinterpret_cast<void*>(offsetof(Vertex, position)));
    // location 1: uv
    glEnableVertexAttribArray(1);
    glVertexAttribPointer(1, 2, GL_FLOAT, GL_FALSE, sizeof(Vertex),
                          reinterpret_cast<void*>(offsetof(Vertex, uv)));
    // location 2: cor RGBA normalizada
    glEnableVertexAttribArray(2);
    glVertexAttribPointer(2, 4, GL_UNSIGNED_BYTE, GL_TRUE, sizeof(Vertex),
                          reinterpret_cast<void*>(offsetof(Vertex, color)));

    glBindVertexArray(0);

    if (!m_vao) {
        log::error("mesh: falha ao criar VAO");
        return false;
    }
    return true;
}

void Mesh::destroy() {
    if (m_vao != 0) {
        glDeleteVertexArrays(1, &m_vao);
        glDeleteBuffers(1, &m_vbo);
        glDeleteBuffers(1, &m_ebo);
        m_vao = m_vbo = m_ebo = 0;
    }
    m_maxQuads = 0;
}

void Mesh::upload(const Vertex* vertices, int count) {
    if (count <= 0) {
        return;
    }
    glBindBuffer(GL_ARRAY_BUFFER, m_vbo);
    glBufferSubData(GL_ARRAY_BUFFER, 0, static_cast<GLsizeiptr>(sizeof(Vertex)) * count, vertices);
}

void Mesh::draw(int vertexCount) const {
    if (vertexCount <= 0) {
        return;
    }
    glBindVertexArray(m_vao);
    glDrawElements(GL_TRIANGLES, (vertexCount / 4) * 6, GL_UNSIGNED_INT, nullptr);
}

void Mesh::bind() const { glBindVertexArray(m_vao); }

void Mesh::unbind() { glBindVertexArray(0); }

} // namespace ue
