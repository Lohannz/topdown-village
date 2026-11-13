#include "game/DayNight.h"

#include "engine/core/GameTime.h"

#include <array>
#include <cstddef>
#include <cstdint>

namespace game {
namespace {

struct Key {
    float minute;
    ue::Color color;
};

// Keyframes em minutos desde a meia-noite. A última fecha o ciclo com a
// mesma cor da primeira (00:00).
constexpr std::array<Key, 10> kKeys{{
    {0.0f,    {95, 110, 165}},   // 00:00 noite
    {270.0f,  {110, 125, 170}},  // 04:30 antes do amanhecer
    {360.0f,  {255, 185, 145}},  // 06:00 amanhecer
    {480.0f,  {255, 240, 220}},  // 08:00 manhã
    {720.0f,  {255, 238, 225}},  // 12:00 meio-dia
    {960.0f,  {255, 120, 110}},  // 16:00 tarde
    {1110.0f, {255, 100, 100}},  // 18:30 pôr do sol
    {1200.0f, {170, 140, 180}},  // 20:00 crepúsculo
    {1320.0f, {110, 125, 175}},  // 22:00 noite
    {1440.0f, {95, 110, 165}},   // 00:00 (fecha o ciclo)
}};

/// Converte um float para canal de cor, limitando a 0..255.
/// O cast é explícito porque float -> inteiro é narrowing.
std::uint8_t toByte(float value) {
    return static_cast<std::uint8_t>(value < 0.0f ? 0.0f : (value > 255.0f ? 255.0f : value));
}

ue::Color mix(const ue::Color& a, const ue::Color& b, float t) {
    const auto channel = [t](std::uint8_t x, std::uint8_t y) {
        const float value = static_cast<float>(x) +
                            (static_cast<float>(y) - static_cast<float>(x)) * t;
        return toByte(value);
    };
    return {channel(a.r, b.r), channel(a.g, b.g), channel(a.b, b.b), 255};
}

/// Empurra a cor para o quente (warmth > 0) ou para o frio (warmth < 0).
/// Positivo soma no vermelho e subtrai no azul; negativo faz o contrário.
/// `warmth` é limitado a -1..1 e 60 é o deslocamento máximo por canal.
ue::Color applyWarmth(const ue::Color& color, float warmth) {
    const float clamped = warmth < -1.0f ? -1.0f : (warmth > 1.0f ? 1.0f : warmth);
    const float shift = clamped * 60.0f;

    return {toByte(static_cast<float>(color.r) + shift),
            color.g,
            toByte(static_cast<float>(color.b) - shift),
            color.a};
}

} // namespace

ue::Color ambientAt(const ue::GameTime& time, float warmth) {
    const float minute = static_cast<float>(time.minutesOfDay());

    // Calcula a cor base do horário...
    ue::Color base = kKeys.front().color;
    for (std::size_t i = 0; i + 1 < kKeys.size(); ++i) {
        if (minute >= kKeys[i].minute && minute < kKeys[i + 1].minute) {
            const float span = kKeys[i + 1].minute - kKeys[i].minute;
            const float t = (minute - kKeys[i].minute) / span;
            base = mix(kKeys[i].color, kKeys[i + 1].color, t);
            break;
        }
    }

    // ...e só depois aplica o ajuste, para os dois caminhos passarem por ele.
    return applyWarmth(base, warmth);
}

} // namespace game
