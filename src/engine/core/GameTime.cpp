#include "engine/core/GameTime.h"

#include <algorithm>
#include <cmath>

namespace ue {

void GameTime::configure(const Config& config) {
    m_config = config;

    // Normaliza valores inválidos em vez de deixar o relógio travar.
    if (m_config.minutesPerTick <= 0.0) {
        m_config.minutesPerTick = 10.0;
    }
    if (m_config.secondsPerTick <= 0.0) {
        m_config.secondsPerTick = 7.0;
    }
    if (m_config.endMinutes <= m_config.startMinutes) {
        m_config.endMinutes = m_config.startMinutes + 24.0 * 60.0;
    }

    m_day = 1;
    m_minutes = m_config.startMinutes;
    m_timeScale = 1.0;
    m_dayEnded = false;
}

double GameTime::minutesPerSecond() const {
    return (m_config.minutesPerTick / m_config.secondsPerTick) * m_timeScale;
}

void GameTime::advance(float dt) {
    if (m_dayEnded || dt <= 0.0f) {
        return;
    }

    m_minutes += static_cast<double>(dt) * minutesPerSecond();

    if (m_minutes >= m_config.endMinutes) {
        m_minutes = m_config.endMinutes;
        m_dayEnded = true;
    }
}

void GameTime::beginNextDay() {
    ++m_day;
    m_minutes = m_config.startMinutes;
    m_dayEnded = false;
}

void GameTime::setMinutesOfDay(double minutes) {
    m_minutes = std::clamp(minutes, 0.0, m_config.endMinutes);
    m_dayEnded = false;
}

void GameTime::setTimeScale(double scale) {
    m_timeScale = (scale > 0.0 && std::isfinite(scale)) ? scale : 1.0;
}

int GameTime::displayMinutes() const {
    const int step = std::max(1, static_cast<int>(m_config.minutesPerTick));
    return (static_cast<int>(m_minutes) / step) * step;
}

int GameTime::hour() const {
    return (displayMinutes() / 60) % 24;
}

int GameTime::minute() const {
    return displayMinutes() % 60;
}

double GameTime::minutesOfDay() const {
    return std::fmod(m_minutes, 24.0 * 60.0);
}

float GameTime::dayProgress() const {
    return static_cast<float>(minutesOfDay() / (24.0 * 60.0));
}

} // namespace ue
