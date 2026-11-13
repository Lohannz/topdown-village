#include "engine/gfx/Material.h"

namespace ue {

Material::Material(Shader* shader, Texture* texture) : m_shader(shader), m_texture(texture) {}

} // namespace ue
