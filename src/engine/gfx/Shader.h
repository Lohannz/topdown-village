#pragma once

#include "engine/core/Color.h"
#include "engine/core/Mat4.h"
#include "engine/core/Vec2.h"
#include "engine/gfx/GL.h"

#include <string>
#include <unordered_map>

namespace ue {

/// Programa GLSL compilado. Guarda o cache de localização dos uniforms
/// para não chamar glGetUniformLocation a cada frame.
class Shader {
public:
    Shader() = default;
    ~Shader();

    Shader(const Shader&) = delete;
    Shader& operator=(const Shader&) = delete;
    Shader(Shader&& other) noexcept;
    Shader& operator=(Shader&& other) noexcept;

    bool loadFromFiles(const std::string& vertexPath, const std::string& fragmentPath);
    bool loadFromSource(const std::string& vertexSource, const std::string& fragmentSource);
    void destroy();

    void bind() const;

    void setInt(const char* name, int value);
    void setFloat(const char* name, float value);
    void setVec2(const char* name, const Vec2& value);
    void setColor(const char* name, const Color& value);
    void setMat4(const char* name, const Mat4& value);

    [[nodiscard]] unsigned int id() const { return m_program; }
    [[nodiscard]] bool valid() const { return m_program != 0; }

private:
    int uniformLocation(const char* name);
    static unsigned int compile(unsigned int type, const std::string& source, const char* label);

    unsigned int m_program = 0;
    std::unordered_map<std::string, int> m_uniforms;
};

} // namespace ue
