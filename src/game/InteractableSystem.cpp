#include "InteractableSystem.h"

void InteractableSystem::begin(Interactable* target) {
    if (target == nullptr || !target->canInteract()) {
        return;
    }
    m_target = target;
    m_holdTime = 0.0f;
    target->onInteractStart();

    if (target->holdDuration() <= 0.0f) {
        target->onInteractComplete();
        m_target = nullptr;
    }
}

void InteractableSystem::cancel() {
    if (m_target != nullptr) {
        m_target->onInteractCancel();
    }
    m_target = nullptr;
    m_holdTime = 0.0;
}

void InteractableSystem::end() {
    if (m_target != nullptr && m_holdTime < m_target->holdDuration()) {
        m_target->onInteractCancel();
    }
    m_target = nullptr;
    m_holdTime = 0.0f;
}

void InteractableSystem::tick(float dt) {
    if (m_target == nullptr) {
        return;
    }

    m_holdTime += dt;
    if (m_holdTime >= m_target->holdDuration()) {
        Interactable* done = m_target;
        m_target = nullptr;          // limpa ANTES de agir
        m_holdTime = 0.0f;
        done->onInteractComplete();
    }
}

float InteractableSystem::progress() const {
    if (m_target == nullptr || m_target->holdDuration() <= 0.0f) {
        return 0.0f;
    }
    return static_cast<float>(m_holdTime / m_target->holdDuration());
}