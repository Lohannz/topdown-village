#pragma once

#include <chrono>

namespace ue {

/// Relógio de parede. O passo fixo da simulação fica no loop principal;
/// esta classe só responde "quanto tempo passou".
class Clock {
public:
    Clock();

    void reset();

    /// Segundos desde o último tick, limitado a `maxDelta`
    /// para não explodir depois de um breakpoint ou travada.
    float tick(float maxDelta = 0.1f);

    [[nodiscard]] float total() const { return m_total; }

private:
    using ClockType = std::chrono::steady_clock;
    ClockType::time_point m_last;
    float m_total = 0.0f;
};

} // namespace ue
