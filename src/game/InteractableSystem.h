#pragma once

#include "Interactable.h"
class InteractableSystem {
public:

    void begin(Interactable * target);
    void cancel();
    void end();
    void tick(float dt);

    [[nodiscard]] Interactable *target () const {   return m_target;}
    [[nodiscard]] float progress() const;
private:
    Interactable* m_target = nullptr;   // não possuidor
    /// Tempo acumulado em double: somar 90 passos de `1/60` em float
    /// chega a 1.4999999 e nunca cruza 1.5.
    double m_holdTime = 0.0;
};
