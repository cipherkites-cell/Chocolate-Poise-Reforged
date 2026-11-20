#include "ActiveEffectHandler.h"

#include <algorithm>
#include <cmath>
#include <magic_enum/magic_enum.hpp>
#include <mutex>
#include <optional>
#include <shared_mutex>
#include <string>

#include "AVManager.h"
#include "PoiseAV.h"
#include "Settings.h"

namespace SmallMagicTick {
    void Damage(RE::Actor* target, RE::Actor* aggressor, float poiseDamage);
}

namespace {
    // Incoming damage is already reduced by Skyrim's magic/elemental resistance.
    // This is a magnitude-based small-tick heuristic, not true DoT identification.
    constexpr float kSmallMagicHitThreshold = 5.0f;

    // Shared read-only lookup: missing or malformed entries must not modify JSONSettings.
    std::optional<float> FindEffectMultiplier(const std::string& a_avName, bool a_detrimental) {
        const auto& config = Settings::GetSingleton()->JSONSettings;
        if (!config.is_object()) return std::nullopt;

        const auto magic = config.find("Magic Effects");
        if (magic == config.end() || !magic->is_object()) return std::nullopt;

        const auto actorValues = magic->find("Actor Values");
        if (actorValues == magic->end() || !actorValues->is_object()) return std::nullopt;

        const auto effectType = actorValues->find(a_detrimental ? "Damage" : "Recovery");
        if (effectType == actorValues->end() || !effectType->is_object()) return std::nullopt;

        const auto value = effectType->find(a_avName);
        if (value == effectType->end() || !value->is_number()) return std::nullopt;

        return value->get<float>();
    }
}

float ActiveEffectHandler::CalculateEffectMultiplier(RE::ActorValue a_actorValue, bool a_detrimental) {
    std::string avName{magic_enum::enum_name(a_actorValue)};

    if (avName.empty()) {
        return 0.0f;
    }

    // Remove k prefix (kHealth -> Health)
    avName.erase(0, 1);

    return FindEffectMultiplier(avName, a_detrimental).value_or(0.0f);
}

void ActiveEffectHandler::ProcessValueModifier(RE::Actor* a_target, RE::ActorValue a_actorValue, float a_magnitudeDelta,
                                               RE::Actor* a_aggressor) {
    auto settings = Settings::GetSingleton();

    if (!a_target || !std::isfinite(a_magnitudeDelta) || a_magnitudeDelta == 0.0f) {
        return;
    }

    std::string avName(magic_enum::enum_name(a_actorValue));

    if (avName.empty()) {
        return;
    }

    avName.erase(0, 1);

    const bool detrimental = a_magnitudeDelta > 0.0f;

    const auto effectMultiplier = FindEffectMultiplier(avName, detrimental);

    if (!effectMultiplier) {
        return;
    }

    const float multiplier = *effectMultiplier;
    if (!std::isfinite(multiplier)) return;
    const bool logMagic = settings->Debug.LogMagicEffectCalcs && std::abs(a_magnitudeDelta) >= 0.1f;

    // Recovery deltas are negative under the existing hook sign convention.
    // Restore the custom Poise actor value directly; do not treat healing as
    // incoming damage, and do not apply damage-only scaling or resistance.
    if (!detrimental) {
        const float poiseRestored = multiplier * -a_magnitudeDelta;
        if (!std::isfinite(poiseRestored) || poiseRestored <= 0.0f || a_target->IsDead()) {
            return;
        }

        auto* avManager = AVManager::GetSingleton();
        {
            std::lock_guard<std::shared_mutex> lock(avManager->mtx);
            avManager->RestoreActorValue(PoiseAV::g_avName, a_target, poiseRestored);
        }

        if (logMagic) {
            logger::info(
                "[Magic Poise Recovery] {}\n"
                "  Effect: {}\n"
                "  Recovery Magnitude: {:.2f}\n"
                "  Recovery Multiplier: {:.2f}x\n"
                "  Poise Restored (requested): {:.2f}",
                a_target->GetName(), avName, -a_magnitudeDelta, multiplier, poiseRestored);
        }
        return;
    }

    auto poiseAV = PoiseAV::GetSingleton();

    if (!poiseAV->CanDamageActor(a_target)) {
        return;
    }

    if (logMagic) {
        logger::info(
            "[Magic Poise] {}\n"
            "  Attacker: {}\n"
            "  Effect: {}\n"
            "  Effect Strength: {:.2f}",
            a_target->GetName(), a_aggressor ? a_aggressor->GetName() : "None", avName, a_magnitudeDelta);
    }

    const bool smallMagicHit = a_magnitudeDelta < kSmallMagicHitThreshold;
    float poiseDamage = multiplier * a_magnitudeDelta;

    if (logMagic) {
        logger::info(
            "[Magic Base Poise] {}\n"
            "  Effect Strength: {:.2f}\n"
            "  Effect Multiplier: {:.2f}x\n"
            "  Starting Poise Damage: {:.2f}",
            a_target->GetName(), a_magnitudeDelta, multiplier, poiseDamage);
    }

    if (!std::isfinite(poiseDamage) || poiseDamage <= 0.0f) {
        return;
    }

    // Stagger perks and difficulty scaling are applied once by
    // PoiseAV::DamageAndCheckPoise(), after magic-specific calculations.

    //
    // Magic damage multiplier
    //

    const float magicDamageBefore = poiseDamage;

    poiseDamage *= settings->Magic.DamageMult;

    if (logMagic) {
        logger::info(
            "[Magic Damage Modifier] {}\n"
            "  Magic Damage Modifier: {:.2f}x\n"
            "  Poise Damage: {:.2f} -> {:.2f}",
            a_target->GetName(), settings->Magic.DamageMult, magicDamageBefore, poiseDamage);
    }

    //
    // Magic scaling
    //

    if (smallMagicHit) {
        // Linear small-hit conversion; the configurable factor is applied
        // after the global magic multiplier. No impact-tier selection.
        poiseDamage *= settings->Magic.SmallHitDamageMult;
    } else if (poiseDamage > 25.0f) {
        // Preserve the established full-hit scaling formula exactly.
        const float before = poiseDamage;
        const float excess = poiseDamage - 25.0f;
        poiseDamage = 25.0f + (excess / (1.0f + (excess / 100.0f)));

        if (logMagic) {
            logger::info(
                "[Magic Scaling] {}\n"
                "  Poise Damage Before Scaling: {:.2f}\n"
                "  Poise Damage After Scaling: {:.2f}",
                a_target->GetName(), before, poiseDamage);
        }
    }

    // a_magnitudeDelta is the native resistance-adjusted damage. Applying
    // CPR's old average-resistance approximation here would double-count it.
    if (!std::isfinite(poiseDamage) || poiseDamage <= 0.0f) {
        return;
    }

    if (logMagic) {
        logger::info(
            "[Magic Final Poise] {}\n"
            "  Effect: {}\n"
            "  Small Tick: {}\n"
            "  Final Poise Damage: {:.3f}",
            a_target->GetName(), avName, smallMagicHit, poiseDamage);
    }

    if (smallMagicHit) {
        SmallMagicTick::Damage(a_target, a_aggressor, poiseDamage);
    } else {
        poiseAV->DamageAndCheckPoise(a_target, a_aggressor, poiseDamage);
    }
}

// Kept for API compatibility. The native damage hook is post-resistance,
// so CPR must not multiply it by another independent resistance estimate.
float ActiveEffectHandler::ApplyMagicPoiseResistance(RE::Actor* a_target, float a_damage) {
    (void)a_target;
    return a_damage;
}

// API: the actor's general magic resistance component only. The effective
// combined MR + ER depends on the incoming effect's elemental type, which
// this actor-only interface cannot determine.
float ActiveEffectHandler::GetEffectiveMagicResistance(RE::Actor* a_target) {
    if (!a_target) {
        return 0.0f;
    }

    auto* avOwner = a_target->AsActorValueOwner();
    if (!avOwner) {
        return 0.0f;
    }

    const float magicResist = avOwner->GetActorValue(RE::ActorValue::kResistMagic);
    if (!std::isfinite(magicResist)) {
        return 0.0f;
    }

    return std::clamp(magicResist, -100.0f, a_target->IsPlayerRef() ? 85.0f : 100.0f);
}

float ActiveEffectHandler::GetBladeAndBluntMagicResistance(RE::Actor* a_target) {
    if (!a_target) {
        return 0.0f;
    }

    float armor = std::max(0.0f, static_cast<float>(a_target->GetActorRuntimeData().armorRating));

    float armorMagicResistance = 0.0f;

    // Blade & Blunt:
    // 0-500 AR:
    //     0.05% spell resistance per point
    //     25% at 500 AR
    //
    // 500-1000 AR:
    //     0.03% spell resistance per point
    //     40% at 1000 AR
    //
    // 1000+ AR:
    //     capped at 40%

    if (armor <= 500.0f) {
        armorMagicResistance = armor * 0.0005f;
    } else {
        armorMagicResistance = 0.25f + ((armor - 500.0f) * 0.0003f);
    }

    return std::clamp(armorMagicResistance, 0.0f, 0.40f);
}
