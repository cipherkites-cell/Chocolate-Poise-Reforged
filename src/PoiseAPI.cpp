#include "PoiseAPI.h"

#include <algorithm>
#include <cmath>
#include <mutex>
#include <vector>

#include "AVManager.h"
#include "ActiveEffectHandler.h"
#include "HitEventHandler.h"

namespace {
    std::vector<PoiseDamageCallback_t> g_damageCallbacks;
    std::mutex g_damageCallbacksMutex;
}

bool RegisterDamageCallback(PoiseDamageCallback_t callback) {
    if (!callback) {
        return false;
    }

    std::lock_guard<std::mutex> lock(g_damageCallbacksMutex);

    if (std::find(g_damageCallbacks.begin(), g_damageCallbacks.end(), callback) != g_damageCallbacks.end()) {
        return false;
    }

    g_damageCallbacks.push_back(callback);
    return true;
}

void UnregisterDamageCallback(PoiseDamageCallback_t callback) {
    if (!callback) {
        return;
    }

    std::lock_guard<std::mutex> lock(g_damageCallbacksMutex);

    std::erase(g_damageCallbacks, callback);
}

float ApplyExternalDamageCallbacks(RE::Actor* attacker, RE::Actor* target, float damage) {
    std::vector<PoiseDamageCallback_t> callbacks;

    {
        std::lock_guard<std::mutex> lock(g_damageCallbacksMutex);
        callbacks = g_damageCallbacks;
    }

    for (auto callback : callbacks) {
        if (callback) {
            damage = callback(attacker, target, damage);
        }
    }

    return damage;
}

POISE_API float Poise_GetArmorReducedStagger(uint32_t formID, float stagger) {
    auto* dataHandler = RE::TESDataHandler::GetSingleton();

    if (!dataHandler || stagger <= 0.0f) {
        return 0.0f;
    }

    auto* form = RE::TESForm::LookupByID(formID);

    if (!form) {
        return 0.0f;
    }

    auto* actor = form->As<RE::Actor>();

    if (!actor) {
        return 0.0f;
    }

    float reducedStagger = HitEventHandler::GetSingleton()->ApplyArmorReduction(actor, stagger);

    return std::clamp(((stagger - reducedStagger) / stagger) * 100.0f, 0.0f, 100.0f);
}

POISE_API float Poise_GetEffectiveMagicResistance(RE::Actor* a_target) {
    if (!a_target) {
        return 0.0f;
    }

    return ActiveEffectHandler::GetSingleton()->GetEffectiveMagicResistance(a_target);
}

POISE_API float Poise_GetHandDamage(uint32_t formID, bool a_leftHand) {
    auto* form = RE::TESForm::LookupByID(formID);

    if (!form) {
        return 0.0f;
    }

    auto* actor = form->As<RE::Actor>();

    if (!actor) {
        return 0.0f;
    }

    return HitEventHandler::GetSingleton()->GetHandDamage(actor, a_leftHand);
}

POISE_API bool Poise_RegisterDamageCallback(PoiseDamageCallback_t callback) { return RegisterDamageCallback(callback); }

POISE_API void Poise_UnregisterDamageCallback(PoiseDamageCallback_t callback) { UnregisterDamageCallback(callback); }