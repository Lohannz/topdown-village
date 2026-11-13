#pragma once

#include "engine/core/Color.h"

namespace ue {

class Shader;
class Texture;

/// Estado de desenho de um sprite: qual programa, qual textura e qual
/// tingimento. O renderizador agrupa sprites que compartilham o mesmo
/// material em um único draw call.
///
/// `Material` é um tipo de valor, mas `m_shader` e `m_texture` são
/// ponteiros não possuidores: quem cria o material deve garantir que os
/// dois recursos vivam enquanto ele for usado.
class Material {
public:
    Material() = default;
    Material(Shader* shader, Texture* texture);

    void setShader(Shader* shader) { m_shader = shader; }
    void setTexture(Texture* texture) { m_texture = texture; }
    void setTint(const Color& tint) { m_tint = tint; }

    [[nodiscard]] Shader* shader() const { return m_shader; }
    [[nodiscard]] Texture* texture() const { return m_texture; }
    [[nodiscard]] const Color& tint() const { return m_tint; }

    /// Dois materiais são compatíveis quando podem dividir o mesmo lote.
    /// O tingimento não entra na comparação porque é gravado por vértice.
    [[nodiscard]] bool compatibleWith(const Material& other) const {
        return m_shader == other.m_shader && m_texture == other.m_texture;
    }

private:
    Shader* m_shader = nullptr;
    Texture* m_texture = nullptr;
    Color m_tint = Color::white();
};

} // namespace ue
