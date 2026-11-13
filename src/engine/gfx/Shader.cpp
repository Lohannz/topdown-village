#include "engine/gfx/Shader.h"

#include "engine/core/Log.h"

#include <fstream>
#include <sstream>
#include <utility>
#include <vector>

namespace ue {
namespace {

std::string readFile(const std::string& path) {
    std::ifstream file(path, std::ios::binary);
    if (!file) {
        log::error("shader: nao foi possivel abrir '%s'", path.c_str());
        return {};
    }
    std::ostringstream buffer;
    buffer << file.rdbuf();
    return buffer.str();
}

} // namespace

Shader::~Shader() { destroy(); }

Shader::Shader(Shader&& other) noexcept : m_program(other.m_program), m_uniforms(std::move(other.m_uniforms)) {
    other.m_program = 0;
}

Shader& Shader::operator=(Shader&& other) noexcept {
    if (this != &other) {
        destroy();
        m_program = other.m_program;
        m_uniforms = std::move(other.m_uniforms);
        other.m_program = 0;
    }
    return *this;
}

unsigned int Shader::compile(unsigned int type, const std::string& source, const char* label) {
    const unsigned int shader = glCreateShader(type);
    const char* sourcePtr = source.c_str();
    glShaderSource(shader, 1, &sourcePtr, nullptr);
    glCompileShader(shader);

    int success = 0;
    glGetShaderiv(shader, GL_COMPILE_STATUS, &success);
    if (success == GL_FALSE) {
        int length = 0;
        glGetShaderiv(shader, GL_INFO_LOG_LENGTH, &length);
        std::vector<char> message(static_cast<std::size_t>(length > 1 ? length : 1));
        glGetShaderInfoLog(shader, length, nullptr, message.data());
        log::error("shader: falha ao compilar %s\n%s", label, message.data());
        glDeleteShader(shader);
        return 0;
    }
    return shader;
}

bool Shader::loadFromFiles(const std::string& vertexPath, const std::string& fragmentPath) {
    const std::string vertexSource = readFile(vertexPath);
    const std::string fragmentSource = readFile(fragmentPath);
    if (vertexSource.empty() || fragmentSource.empty()) {
        return false;
    }
    return loadFromSource(vertexSource, fragmentSource);
}

bool Shader::loadFromSource(const std::string& vertexSource, const std::string& fragmentSource) {
    const unsigned int vertex = compile(GL_VERTEX_SHADER, vertexSource, "vertex");
    if (vertex == 0) {
        return false;
    }

    const unsigned int fragment = compile(GL_FRAGMENT_SHADER, fragmentSource, "fragment");
    if (fragment == 0) {
        glDeleteShader(vertex);
        return false;
    }

    const unsigned int program = glCreateProgram();
    glAttachShader(program, vertex);
    glAttachShader(program, fragment);
    glLinkProgram(program);

    int success = 0;
    glGetProgramiv(program, GL_LINK_STATUS, &success);
    glDeleteShader(vertex);
    glDeleteShader(fragment);

    if (success == GL_FALSE) {
        int length = 0;
        glGetProgramiv(program, GL_INFO_LOG_LENGTH, &length);
        std::vector<char> message(static_cast<std::size_t>(length > 1 ? length : 1));
        glGetProgramInfoLog(program, length, nullptr, message.data());
        log::error("shader: falha ao linkar\n%s", message.data());
        glDeleteProgram(program);
        return false;
    }

    destroy();
    m_program = program;
    m_uniforms.clear();
    return true;
}

void Shader::destroy() {
    if (m_program != 0) {
        glDeleteProgram(m_program);
        m_program = 0;
    }
    m_uniforms.clear();
}

void Shader::bind() const { glUseProgram(m_program); }

int Shader::uniformLocation(const char* name) {
    const auto found = m_uniforms.find(name);
    if (found != m_uniforms.end()) {
        return found->second;
    }
    const int location = glGetUniformLocation(m_program, name);
    m_uniforms.emplace(name, location);
    return location;
}

void Shader::setInt(const char* name, int value) { glUniform1i(uniformLocation(name), value); }

void Shader::setFloat(const char* name, float value) { glUniform1f(uniformLocation(name), value); }

void Shader::setVec2(const char* name, const Vec2& value) { glUniform2f(uniformLocation(name), value.x, value.y); }

void Shader::setColor(const char* name, const Color& value) {
    glUniform4f(uniformLocation(name),
                static_cast<float>(value.r) / 255.0f,
                static_cast<float>(value.g) / 255.0f,
                static_cast<float>(value.b) / 255.0f,
                static_cast<float>(value.a) / 255.0f);
}

void Shader::setMat4(const char* name, const Mat4& value) {
    glUniformMatrix4fv(uniformLocation(name), 1, GL_FALSE, value.m);
}

} // namespace ue
