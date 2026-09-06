#include "ActiveEffectHandler.h"

#include <algorithm>
#include <magic_enum/magic_enum.hpp>

#include "Integrations.h"
#include "PoiseAV.h"
#include "Settings.h"

float ActiveEffectHandler::CalculateEffectMultiplier(RE::ActorValue a_actorValue, bool a_detrimental) {
    auto settings = Settings::GetSingleton();

    const std::string effectType = a_detrimental ? "Damage" : "Recovery";

    std::string avName{magic_enum::enum_name(a_actorValue)};

    if (avName.empty()) {
        return 0.0f;
    }

    // Remove k prefix (kHealth -> Health)
    avName.erase(0, 1);

    const auto jsonValue = settings->JSONSettings["Magic Effects"]["Actor Values"][effectType][avName];

    return jsonValue != nullptr ? static_cast<float>(jsonValue) : 0.0f;
}

void ActiveEffectHandler::ProcessValueModifier(RE::Actor* a_target, RE::ActorValue a_actorValue, float a_magnitudeDelta,
                                               RE::Actor* a_aggressor) {
    auto settings = Settings::GetSingleton();

    if (!a_target || std::abs(a_magnitudeDelta) <= 0.001f) {
        return;
    }

    std::string avName(magic_enum::enum_name(a_actorValue));

    if (avName.empty()) {
        return;
    }

    avName.erase(0, 1);

    const bool detrimental = a_magnitudeDelta > 0.0f;

    auto jsonAV = settings->JSONSettings["Magic Effects"]["Actor Values"][detrimental ? "Damage" : "Recovery"][avName];

    if (jsonAV == nullptr) {
        return;
    }

    auto poiseAV = PoiseAV::GetSingleton();

    if (!poiseAV->CanDamageActor(a_target)) {
        return;
    }

    const float effectMultiplier = static_cast<float>(jsonAV);

    const bool logMagic = settings->Debug.LogMagicEffectCalcs && std::abs(a_magnitudeDelta) >= 0.1f;

    if (logMagic) {
        logger::info(
            "[Magic Poise] {}\n"
            "  Attacker: {}\n"
            "  Effect: {}\n"
            "  Effect Strength: {:.2f}",
            a_target->GetName(), a_aggressor ? a_aggressor->GetName() : "None", avName, a_magnitudeDelta);
    }

    float poiseDamage = effectMultiplier * a_magnitudeDelta;

    if (logMagic) {
        logger::info(
            "[Magic Base Poise] {}\n"
            "  Effect Strength: {:.2f}\n"
            "  Effect Multiplier: {:.2f}x\n"
            "  Starting Poise Damage: {:.2f}",
            a_target->GetName(), a_magnitudeDelta, effectMultiplier, poiseDamage);
    }

    if (poiseDamage <= 0.0f) {
        return;
    }

    //
    // Perk modifiers
    //

    if (a_aggressor) {
        float baseMult = 1.0f;

        PoiseAV::ApplyPerkEntryPoint(34, a_aggressor->As<RE::Character>(), a_target->As<RE::Character>(), &baseMult);

        PoiseAV::ApplyPerkEntryPoint(33, a_target->As<RE::Character>(), a_aggressor->As<RE::Character>(), &baseMult);

        const float before = poiseDamage;

        poiseDamage *= baseMult;

        if (logMagic) {
            logger::info(
                "[Magic Perks] {}\n"
                "  Perk Damage Modifier: {:.2f}x\n"
                "  Poise Damage: {:.2f} -> {:.2f}",
                a_target->GetName(), baseMult, before, poiseDamage);
        }

        if (poiseDamage > 0.0f) {
            const float damageMultiplier = settings->GetDamageMultiplier(a_aggressor, a_target);

            const float damageBefore = poiseDamage;

            poiseDamage *= damageMultiplier;

            if (logMagic) {
                logger::info(
                    "[Magic Difficulty] {}\n"
                    "  Difficulty Damage Modifier: {:.2f}x\n"
                    "  Poise Damage: {:.2f} -> {:.2f}",
                    a_target->GetName(), damageMultiplier, damageBefore, poiseDamage);
            }
        }
    }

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

    if (poiseDamage > 25.0f) {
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

    const float beforeResist = poiseDamage;

    poiseDamage = ApplyMagicPoiseResistance(a_target, poiseDamage);

    if (logMagic) {
        logger::info(
            "[Magic Final Poise] {}\n"
            "  Effect: {}\n"
            "  Before Magic Resistance: {:.2f}\n"
            "  Final Poise Damage: {:.2f}",
            a_target->GetName(), avName, beforeResist, poiseDamage);
    }

    if (poiseDamage < 1.0f) {
        return;
    }

    poiseAV->DamageAndCheckPoise(a_target, a_aggressor, poiseDamage);
}

float ActiveEffectHandler::ApplyMagicPoiseResistance(RE::Actor* a_target, float a_damage) {
    if (!a_target) {
        return a_damage;
    }

    auto* settings = Settings::GetSingleton();

    const float effectiveResist = GetEffectiveMagicResistance(a_target);
    const float finalMult = 1.0f - (effectiveResist / 100.0f);
    const float finalDamage = a_damage * finalMult;

    if (settings->Debug.LogMagicEffectCalcs && a_damage >= 1.0f) {
        if (effectiveResist >= 0.0f) {
            logger::info(
                "[Magic Resistance] {}\n"
                "  Effective Magic Resistance: {:.1f}%\n"
                "  Poise Damage Reduction: {:.1f}%\n"
                "  Poise Damage: {:.2f} -> {:.2f}",
                a_target->GetName(), effectiveResist, effectiveResist, a_damage, finalDamage);
        } else {
            logger::info(
                "[Magic Resistance] {}\n"
                "  Effective Magic Resistance: {:.1f}%\n"
                "  Poise Damage Increase: {:.1f}%\n"
                "  Poise Damage: {:.2f} -> {:.2f}",
                a_target->GetName(), effectiveResist, -effectiveResist, a_damage, finalDamage);
        }
    }

    return finalDamage;
}

// API Function
float ActiveEffectHandler::GetEffectiveMagicResistance(RE::Actor* a_target) {
    if (!a_target) {
        return 0.0f;
    }

    auto* avOwner = a_target->AsActorValueOwner();
    if (!avOwner) {
        return 0.0f;
    }

    auto* settings = Settings::GetSingleton();

    const float magicResist = avOwner->GetActorValue(RE::ActorValue::kResistMagic);

    const float fireResist = avOwner->GetActorValue(RE::ActorValue::kResistFire);

    const float frostResist = avOwner->GetActorValue(RE::ActorValue::kResistFrost);

    const float shockResist = avOwner->GetActorValue(RE::ActorValue::kResistShock);

    const float elementalAverage = (fireResist + frostResist + shockResist) / 3.0f;

    float effectiveResist = (magicResist * 0.65f) + (elementalAverage * 0.35f);

    if (Integrations::bladeAndBluntInstalled) {
        effectiveResist += GetBladeAndBluntMagicResistance(a_target) * 100.0f;
    }

    effectiveResist = std::clamp(effectiveResist, -100.0f, 100.0f);

    if (effectiveResist <= 0.0f) {
        return effectiveResist;
    }

    const float normalized = effectiveResist / 100.0f;
    const float scaled = normalized * (1.5f * settings->Magic.ResistanceMult);

    const float reduction = scaled / (1.0f + scaled);

    return reduction * 100.0f;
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
