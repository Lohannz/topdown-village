#pragma once

namespace ue {

/// Relógio de simulação, independente de renderização e de framerate.
///
/// Modelo Stardew-like: a fonte da verdade é um acumulador contínuo em
/// minutos de jogo. O mostrador (hora/minuto) é quantizado em
/// `minutesPerTick`, mas a iluminação usa `dayProgress()` contínuo, para
/// não andar aos saltos.
///
/// Não conhece OpenGL, janela nem delta de frame. Quem chama `advance()`
/// é o passo fixo da simulação (`World::update`).
class GameTime {
public:
    struct Config {
        double startMinutes = 6.0 * 60.0;  // 06:00
        double endMinutes = 26.0 * 60.0;   // 02:00 do dia seguinte
        double minutesPerTick = 10.0;      // mostrador anda de 10 em 10
        double secondsPerTick = 7.0;       // 7 s reais por tick
    };

    /// Reinicia no dia 1, na hora inicial configurada.
    void configure(const Config& config);

    /// Avança `dt` segundos reais. Chamar apenas no passo fixo.
    void advance(float dt);

    /// Fim de dia: incrementa o dia e volta para a hora inicial.
    /// A transição é decidida por quem chama, não pelo relógio.
    void beginNextDay();

    /// Ajuste direto para debug/teste. Não faz parte do fluxo normal.
    void setMinutesOfDay(double minutes);

    /// Multiplicador do relógio em relação ao ritmo configurado.
    /// Não mexe no acumulador nem reinicia o dia; 1 = ritmo normal.
    void setTimeScale(double scale);
    [[nodiscard]] double timeScale() const { return m_timeScale; }

    [[nodiscard]] bool dayEnded() const { return m_dayEnded; }

    [[nodiscard]] int day() const { return m_day; }
    [[nodiscard]] int hour() const;
    [[nodiscard]] int minute() const;

    /// Minutos do mostrador, já quantizados no tick (ex.: 370 -> 370).
    [[nodiscard]] int displayMinutes() const;

    /// Minutos desde o início do dia, contínuos (ex.: 370.42).
    [[nodiscard]] double rawMinutes() const { return m_minutes; }

    /// Minutos desde a meia-noite, em [0, 1440).
    [[nodiscard]] double minutesOfDay() const;

    /// Progresso do dia civil em [0, 1), para iluminação.
    [[nodiscard]] float dayProgress() const;

private:
    [[nodiscard]] double minutesPerSecond() const;

    Config m_config;
    double m_minutes = 6.0 * 60.0;
    double m_timeScale = 1.0;
    int m_day = 1;
    bool m_dayEnded = false;
};

} // namespace ue
