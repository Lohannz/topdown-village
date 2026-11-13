#include "engine/gfx/Animator.h"

#include <algorithm>
#include <cmath>
#include <utility>

namespace ue {

void Animator::addClip(const std::string& name, AnimationClip clip) {
    if (clip.frames.empty()) {
        clip.frames.push_back(0);
    }
    if (clip.fps <= 0.0f) {
        clip.fps = 1.0f;
    }
    m_clips[name] = std::move(clip);
}

void Animator::play(const std::string& name) {
    if (m_current == name) {
        return;
    }
    if (m_clips.find(name) == m_clips.end()) {
        return;
    }
    m_current = name;
    m_time = 0.0f;
    m_frame = m_clips[m_current].frames.front();
}

void Animator::update(float dt) {
    if (m_current.empty()) {
        return;
    }

    const AnimationClip& clip = m_clips[m_current];
    m_time += dt;

    const auto step = static_cast<std::size_t>(std::max(0.0f, m_time) * clip.fps);
    std::size_t index = step;

    if (clip.loop) {
        index %= clip.frames.size();
    } else {
        index = std::min(index, clip.frames.size() - 1);
    }

    m_frame = clip.frames[index];
}

} // namespace ue
