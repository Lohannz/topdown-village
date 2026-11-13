#include "engine/core/Clock.h"

#include <algorithm>

namespace ue {

Clock::Clock() { reset(); }

void Clock::reset() {
    m_last = ClockType::now();
    m_total = 0.0f;
}

float Clock::tick(float maxDelta) {
    const auto now = ClockType::now();
    const std::chrono::duration<float> elapsed = now - m_last;
    m_last = now;

    const float delta = std::min(elapsed.count(), maxDelta);
    m_total += delta;
    return delta;
}

} // namespace ue
