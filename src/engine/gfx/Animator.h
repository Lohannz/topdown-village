#pragma once

#include <string>
#include <unordered_map>
#include <vector>

namespace ue {

/// Uma animação nomeada: quais quadros da folha, em que velocidade.
struct AnimationClip {
    std::vector<int> frames;
    float fps = 8.0f;
    bool loop = true;
};

/// Toca um clipe por vez e devolve o índice de quadro atual da folha.
class Animator {
public:
    void addClip(const std::string& name, AnimationClip clip);
    void play(const std::string& name);

    void update(float dt);

    [[nodiscard]] int frame() const { return m_frame; }
    [[nodiscard]] const std::string& currentClip() const { return m_current; }
    [[nodiscard]] bool isPlaying(const std::string& name) const { return m_current == name; }

private:
    std::unordered_map<std::string, AnimationClip> m_clips;
    std::string m_current;
    float m_time = 0.0f;
    int m_frame = 0;
};

} // namespace ue
