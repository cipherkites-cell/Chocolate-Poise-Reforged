#include "PoiseAV.h"
#include <unordered_map>
#include "AVManager.h"
#include "HitEventHandler.h"
#include "PoiseAPI.h"
#include "PoiseAVHUD.h"
#include "Settings.h"
#undef max
#include <limits>
namespace {
    std::unordered_map<RE::FormID, uint32_t> poiseBreakColors;
    constexpr float kStaggerRetryInterval = 0.25f;
    std::unordered_map<RE::FormID, float> staggerRetryDelays;
    // A staggered actor remains at zero poise while TrueHUD flashes its special bar.
    // Match TrueHUD's 0.6s short flash; long flashes last 1.2s and can linger after refill.
    constexpr float kPoiseBreakFlashInterval = 0.60f;
    // The timer entry also records that this actor actually entered a stagger.
    std::unordered_map<RE::FormID, float> staggerFlashTimers;
    // Graph selectors are short-lived animation triggers, not persistent state.
    constexpr float kImpactGraphDuration = 0.25f;
    std::unordered_map<RE::FormID, float> impactGraphResetDelays;
    // Scoped per-thread flag: small magic ticks use normal damage processing
    // without selecting an OAR impact tier or direction.
    thread_local bool processingSmallMagicTick = false;
    // Resolve the stagger mode for a specific target. PlayerStaggerMode only
    // overrides the global mode for the player; NPCs and creatures always use it.
    int ResolveStaggerMode(RE::Actor* a_actor) {
        auto* settings = Settings::GetSingleton();
        if (a_actor && a_actor->IsPlayerRef()) {
            const int playerMode = settings->Modes.PlayerStaggerMode;
            if (playerMode >= 0 && playerMode <= 2) {
                return playerMode;
            }
        }
        return settings->Modes.StaggerMode;
    }
    void SetImpactGraphTier(RE::Actor* target, std::int32_t tier) {
        if (!target) return;
        // The previous tier/direction were cleared at the start of CheckImpact.
        // Massive direction, when applicable, is assigned before the tier.
        const bool writeOK = target->SetGraphVariableInt("StaggerTierCPR", tier);
        std::int32_t readback = -1;
        const bool readOK = target->GetGraphVariableInt("StaggerTierCPR", readback);
        logger::info("[CPR GRAPH DIAG] Tier actor={:08X} expected={} writeOK={} readOK={} actual={}",
                     target->GetFormID(), tier, writeOK, readOK, readback);
        const auto actorID = target->GetFormID();
        if (tier == 0) {
            impactGraphResetDelays.erase(actorID);
        } else {
            // A newer hit refreshes the 250 ms window instead of allowing an
            // older hit's timer to clear its graph values prematurely.
            impactGraphResetDelays[actorID] = kImpactGraphDuration;
        }
    }
    // Keep debug enumeration separate from the damage pipeline.
    class StaggerPerkVisitor final : public RE::PerkEntryVisitor {
    public:
        StaggerPerkVisitor(RE::Actor* a_actor, const char* a_label) : actor(a_actor), label(a_label) {}
        RE::BSContainer::ForEachResult Visit(RE::BGSPerkEntry* a_entry) override {
            auto* perkEntry = skyrim_cast<RE::BGSEntryPointPerkEntry*>(a_entry);
            if (!perkEntry) {
                return RE::BSContainer::ForEachResult::kContinue;
            }
            auto* perk = perkEntry->perk;
            logger::info(FMT_STRING("[{}] Actor={} Perk={} EntryPoint={}"), label, actor->GetName(),
                         perk ? perk->GetName() : "NULL",
                         static_cast<int>(perkEntry->entryData.entryPoint.underlying()));
            return RE::BSContainer::ForEachResult::kContinue;
        }
        RE::Actor* actor;
        const char* label;
    };
    void LogStaggerPerks(RE::Actor* actor, RE::BGSEntryPointPerkEntry::EntryPoint entryPoint, const char* label) {
        if (!actor) return;
        StaggerPerkVisitor visitor(actor, label);
        actor->ForEachPerkEntry(entryPoint, visitor);
    }
    // The native perk entry points are applied in the same order as before.
    float ApplyVanillaStaggerPerks(RE::Actor* target, RE::Actor* aggressor, float poiseDamage, bool logPerkCalcs) {
        float incomingMult = 1.0f;
        float targetMult = 1.0f;
        if (logPerkCalcs) {
            LogStaggerPerks(aggressor, static_cast<RE::BGSEntryPointPerkEntry::EntryPoint>(34), "Incoming");
        }
        PoiseAV::ApplyPerkEntryPoint(34, aggressor->As<RE::Character>(), target->As<RE::Character>(), &incomingMult);
        if (logPerkCalcs) {
            LogStaggerPerks(target, static_cast<RE::BGSEntryPointPerkEntry::EntryPoint>(33), "Target");
        }
        PoiseAV::ApplyPerkEntryPoint(33, target->As<RE::Character>(), aggressor->As<RE::Character>(), &targetMult);
        const float vanillaStaggerMult = incomingMult * targetMult;
        if (logPerkCalcs && std::abs(vanillaStaggerMult - 1.0f) > 0.001f) {
            logger::info(FMT_STRING("[Vanilla Stagger Perks]\n"
                                    "  Attacker Perk Modifier: {:.2f}x\n"
                                    "  Target Perk Modifier: {:.2f}x\n"
                                    "  Combined Effect: {:.2f}x\n"
                                    "  Poise Damage: {:.2f} -> {:.2f}"),
                         incomingMult, targetMult, vanillaStaggerMult, poiseDamage, poiseDamage * vanillaStaggerMult);
        }
        return poiseDamage * vanillaStaggerMult;
    }
    bool HasActive3DActor(RE::FormID id) {
        auto* form = RE::TESForm::LookupByID(id);
        auto* actor = form ? form->As<RE::Actor>() : nullptr;
        if (!actor) return false;
        auto& runtime = actor->GetActorRuntimeData();
        return runtime.currentProcess && runtime.currentProcess->InHighProcess() && actor->Is3DLoaded();
    }
    template <typename TValue>
    void PruneInactiveEntries(std::unordered_map<RE::FormID, TValue>& entries) {
        for (auto it = entries.begin(); it != entries.end();) {
            if (HasActive3DActor(it->first)) {
                ++it;
            } else {
                it = entries.erase(it);
            }
        }
    }
}
float PoiseAV::ApplyDamageModifiers(RE::Actor* a_target, float a_damage) {
    auto settings = Settings::GetSingleton();
    if (!a_target) {
        return a_damage;
    }
    if (a_target->IsPlayerRef()) {
        a_damage *= settings->Global.ToPCMult;
    } else {
        a_damage *= settings->Global.ToNPCMult;
    }
    return a_damage;
}
bool PoiseAV::CanDamageActor(RE::Actor* a_actor) {
    auto settings = Settings::GetSingleton();
    const int staggerMode = ResolveStaggerMode(a_actor);
    bool result = false;
    if (a_actor && a_actor->GetActorRuntimeData().currentProcess && !a_actor->IsChild()) {
        switch (staggerMode) {
            case 0:
                result = true;
                break;
            case 1:
                result = true;
                if (auto actorState = a_actor->AsActorState()) {
                    result = !actorState->actorState2.staggered;
                }
                break;
            case 2:
                // Souls-like: always accept poise damage, even while staggered.
                result = true;
                break;
        }
    }
    if (settings->Debug.LogActorCalcs && result) {
        logger::info(FMT_STRING("[Poise Eligibility] {}\n"
                                "  Stagger Mode: {}\n"
                                "  Can Receive Poise Damage: Yes"),
                     a_actor ? a_actor->GetName() : "NULL", staggerMode);
    }
    return result;
}
float PoiseAV::GetBaseActorValue(RE::Actor* a_actor) {
    auto settings = Settings::GetSingleton();
    if (!a_actor) {
        return settings->Health.BaseHealth;
    }
    std::string editorID;
    if (auto race = a_actor->GetRace()) {
        editorID = race->GetFormEditorID();
    }
    float health = settings->Health.BaseHealth;
    float mass = 1.0f;
    auto& races = settings->JSONSettings["Races"];
    mass = a_actor->AsActorValueOwner()->GetBaseActorValue(RE::ActorValue::kMass);
    if (!editorID.empty()) {
        auto raceIt = races.find(editorID);
        if (raceIt != races.end() && raceIt->is_number()) {
            mass = raceIt->get<float>();
        }
    }
    mass = std::clamp(mass, 0.5f, 10.0f);
    float massMultiplier = mass * settings->Health.MassMult;
    // Souls-like: reduce the influence of mass without capping it.
    if (ResolveStaggerMode(a_actor) == 2) {
        massMultiplier = 1.0f + (massMultiplier - 1.0f) * 0.5f;
    }
    health *= massMultiplier;
    if (settings->Debug.LogActorCalcs && health != settings->Health.BaseHealth) {
        logger::info(FMT_STRING("[Base Poise] {}\n"
                                "  Race: {}\n"
                                "  Base Poise: {:.1f}\n"
                                "  Mass: {:.2f}\n"
                                "  Mass Multiplier: {:.2f}x\n"
                                "  Final Max Poise: {:.1f}"),
                     a_actor->GetName(), editorID, settings->Health.BaseHealth, mass, massMultiplier, health);
    }
    return std::max(health, 0.0f);
}
float PoiseAV::GetActorValueMax(RE::Actor* a_actor) { return GetBaseActorValue(a_actor); }
bool PoiseAV::IsActorPerformingAction(RE::Actor* a_actor) {
    if (!a_actor) {
        return false;
    }
    if (auto actorState = a_actor->AsActorState()) {
        if (actorState->GetAttackState() != RE::ATTACK_STATE_ENUM::kNone) {
            return true;
        }
    }
    if (!a_actor->Get3D()) {
        return false;
    }
    bool castLeft = false;
    bool castRight = false;
    bool castDual = false;
    a_actor->GetGraphVariableBool("IsCastingLeft", castLeft);
    a_actor->GetGraphVariableBool("IsCastingRight", castRight);
    a_actor->GetGraphVariableBool("IsCastingDual", castDual);
    auto hasWardKeyword = [](RE::SpellItem* spell) {
        if (!spell) {
            return false;
        }
        auto keyword = RE::TESForm::LookupByEditorID<RE::BGSKeyword>("MagicWard");
        return keyword && spell->HasKeyword(keyword);
    };
    auto leftSpell = a_actor->GetEquippedObject(true);
    auto rightSpell = a_actor->GetEquippedObject(false);
    bool leftWard = hasWardKeyword(leftSpell ? leftSpell->As<RE::SpellItem>() : nullptr);
    bool rightWard = hasWardKeyword(rightSpell ? rightSpell->As<RE::SpellItem>() : nullptr);
    // True dual cast
    if (castDual) {
        if (leftWard || rightWard) {
            if (Settings::GetSingleton()->Debug.LogStaggerCalcs) {
                logger::info(
                    "[Attack of Opportunity Check] {}\n"
                    "  Action: Dual Ward Casting\n"
                    "  Counts as Attack of Opportunity: No",
                    a_actor->GetName());
            }
            return false;
        }
        return true;
    }
    // Independent left/right casting
    if (castLeft && leftWard) {
        if (Settings::GetSingleton()->Debug.LogStaggerCalcs) {
            logger::info(
                "[Attack of Opportunity Check] {}\n"
                "  Action: Left-Hand Ward Casting\n"
                "  Counts as Attack of Opportunity: No",
                a_actor->GetName());
        }
        return false;
    }
    if (castRight && rightWard) {
        if (Settings::GetSingleton()->Debug.LogStaggerCalcs) {
            logger::info(
                "[Attack of Opportunity Check] {}\n"
                "  Action: Right-Hand Ward Casting\n"
                "  Counts as Attack of Opportunity: No",
                a_actor->GetName());
        }
        return false;
    }
    return castLeft || castRight;
}
float PoiseAV::ApplyAttackOfOpportunityMult(RE::Actor* a_target, float a_poiseDamage) {
    auto settings = Settings::GetSingleton();
    if (!IsActorPerformingAction(a_target)) {
        return a_poiseDamage;
    }
    float beforeDamage = a_poiseDamage;
    a_poiseDamage *= settings->Attack.AttackOfOpportunityMult;
    if (settings->Debug.LogStaggerCalcs && beforeDamage != a_poiseDamage) {
        logger::info(FMT_STRING("[Attack of Opportunity] {}\n"
                                "  Poise Damage: {:.2f} -> {:.2f}\n"
                                "  Multiplier: {:.2f}x"),
                     a_target->GetName(), beforeDamage, a_poiseDamage, settings->Attack.AttackOfOpportunityMult);
    }
    return a_poiseDamage;
}
float PoiseAV::GetWardPoiseReduction(RE::Actor* a_actor) {
    if (!a_actor) {
        return 0.0f;
    }
    auto keyword = RE::TESForm::LookupByEditorID<RE::BGSKeyword>("MagicWard");
    if (!keyword) {
        return 0.0f;
    }
    bool castLeft = false;
    bool castRight = false;
    bool castDual = false;
    a_actor->GetGraphVariableBool("IsCastingLeft", castLeft);
    a_actor->GetGraphVariableBool("IsCastingRight", castRight);
    a_actor->GetGraphVariableBool("IsCastingDual", castDual);
    auto settings = Settings::GetSingleton();
    float restoration = a_actor->AsActorValueOwner()->GetBaseActorValue(RE::ActorValue::kRestoration);
    auto checkWard = [&](RE::SpellItem* spell, const char* hand) {
        if (!spell || !spell->HasKeyword(keyword)) {
            return 0.0f;
        }
        const RE::Effect* wardEffect = nullptr;
        for (const auto* effect : spell->effects) {
            if (!effect) {
                continue;
            }
            if (!wardEffect) {
                wardEffect = effect;
            }
            if (effect->baseEffect && effect->baseEffect->HasKeyword(keyword)) {
                wardEffect = effect;
                break;
            }
        }
        if (!wardEffect) {
            return 0.0f;
        }
        float magnitude = wardEffect->effectItem.magnitude;
        float spellPart = magnitude * 0.005f;
        float restorationPart = restoration * 0.004f;
        float reduction = std::clamp(spellPart + restorationPart, 0.2f, 0.8f);
        if (settings->Debug.LogMagicEffectCalcs) {
            logger::info(
                "[Ward Poise Reduction] {}\n"
                "  Hand: {}\n"
                "  Spell: {}\n"
                "  Poise Reduction: {:.1f}%",
                a_actor->GetName(), hand, spell->GetName(), reduction * 100.0f);
        }
        return reduction;
    };
    float reduction = 0.0f;
    auto leftSpell = a_actor->GetEquippedObject(true);
    auto rightSpell = a_actor->GetEquippedObject(false);
    if (castDual) {
        // True dual cast: either hand contributes
        reduction = std::max(checkWard(leftSpell ? leftSpell->As<RE::SpellItem>() : nullptr, "Dual Left"),
                             checkWard(rightSpell ? rightSpell->As<RE::SpellItem>() : nullptr, "Dual Right"));
    } else {
        // Independent hand casts
        if (castLeft) {
            reduction = std::max(reduction, checkWard(leftSpell ? leftSpell->As<RE::SpellItem>() : nullptr, "Left"));
        }
        if (castRight) {
            reduction = std::max(reduction, checkWard(rightSpell ? rightSpell->As<RE::SpellItem>() : nullptr, "Right"));
        }
    }
    return reduction;
}
float PoiseAV::ApplyDifficultyScaling(RE::Actor* a_target, RE::Actor* a_aggressor, float a_poiseDamage) {
    auto settings = Settings::GetSingleton();
    if (!a_target || !a_aggressor || a_target == a_aggressor || a_poiseDamage <= 0.0f) {
        return a_poiseDamage;
    }
    float rawDifficultyMult = settings->GetDamageMultiplier(a_aggressor, a_target);
    float damageMultiplier = 1.0f + (rawDifficultyMult - 1.0f) * settings->Global.DifficultyScaling;
    float beforeDamage = a_poiseDamage;
    a_poiseDamage *= damageMultiplier;
    if (settings->Debug.LogStaggerCalcs && beforeDamage > 1.0f && std::abs(damageMultiplier - 1.0f) > 0.001f) {
        logger::info(FMT_STRING("[Difficulty Scaling] {}\n"
                                "  Difficulty Multiplier: {:.2f}x\n"
                                "  Scaling Strength: {:.2f}\n"
                                "  Applied Multiplier: {:.2f}x\n"
                                "  Poise Damage: {:.2f} -> {:.2f}"),
                     a_target->GetName(), rawDifficultyMult, settings->Global.DifficultyScaling, damageMultiplier,
                     beforeDamage, a_poiseDamage);
    }
    return a_poiseDamage;
}
float PoiseAV::ApplyLevelDifferenceScaling(RE::Actor* a_target, RE::Actor* a_aggressor, float a_poiseDamage) {
    if (!a_target || !a_aggressor || a_poiseDamage <= 0.0f) {
        return a_poiseDamage;
    }
    auto settings = Settings::GetSingleton();
    int attackerLevel = a_aggressor->GetLevel();
    int targetLevel = a_target->GetLevel();
    int levelDifference = attackerLevel - targetLevel;
    // Attacker higher level = deal more poise damage
    // Attacker lower level = deal less poise damage
    float levelMult = 1.0f + (levelDifference * settings->Global.LevelDifferenceMult);
    // Prevent extreme scaling
    levelMult = std::clamp(levelMult, 0.7f, 1.3f);
    float beforeDamage = a_poiseDamage;
    a_poiseDamage *= levelMult;
    if (settings->Debug.LogStaggerCalcs && beforeDamage > 1.0f && std::abs(levelMult - 1.0f) > 0.001f) {
        logger::info(FMT_STRING("[Level Scaling] {}\n"
                                "  Attacker Level: {}\n"
                                "  Target Level: {}\n"
                                "  Level Difference: {}\n"
                                "  Damage Adjustment: {:.2f}x\n"
                                "  Poise Damage: {:.2f} -> {:.2f}"),
                     a_target->GetName(), attackerLevel, targetLevel, levelDifference, levelMult, beforeDamage,
                     a_poiseDamage);
    }
    return a_poiseDamage;
}
float PoiseAV::CheckImpact(RE::Actor* a_target, RE::Actor* a_aggressor, float a_poiseDamage, AVManager* avManager) {
    if (!a_target || !avManager || a_poiseDamage <= 0.0f) {
        logger::info("[CPR GRAPH DIAG] CheckImpact skipped target={} avManager={} poiseDamage={}", a_target != nullptr,
                     avManager != nullptr, a_poiseDamage);
        return 0.0f;
    }
    // Each new hit invalidates both previous selectors before classification.
    const bool tierCleared = a_target->SetGraphVariableInt("StaggerTierCPR", 0);
    const bool directionCleared = a_target->SetGraphVariableInt("StaggerDirectionCPR", 0);
    logger::info("[CPR GRAPH DIAG] CheckImpact actor={:08X} poiseDamage={:.3f} tierClearOK={} directionClearOK={}",
                 a_target->GetFormID(), a_poiseDamage, tierCleared, directionCleared);
    auto* settings = Settings::GetSingleton();
    const int staggerMode = ResolveStaggerMode(a_target);
    const bool soulsLike = staggerMode == 2;
    float poiseDamagePercent = 0.0f;
    if (soulsLike) {
        // Souls-like impact thresholds use fixed poise-damage values.
        poiseDamagePercent = std::clamp(a_poiseDamage / 100.0f, 0.0f, 1.0f);
    } else {
        // Normal mode thresholds use a fraction of the defender's maximum poise.
        float maxPoise;
        {
            std::lock_guard<std::shared_mutex> lk(avManager->mtx);
            maxPoise = avManager->GetActorValueMax(g_avName, a_target);
        }
        if (maxPoise > 0.0f) {
            poiseDamagePercent = a_poiseDamage / maxPoise;
        }
    }
    // Compare *unclamped* damage in Souls-like mode, preserving the original
    // threshold behavior even when the normalized return value is capped at 1.
    const float impactStrength = soulsLike ? a_poiseDamage : poiseDamagePercent;
    const float thresholdScale = soulsLike ? 100.0f : 1.0f;
    std::int32_t impactTier = 0;
    std::uint32_t breakColor = settings->TrueHUD.SpecialBarDepletedColor;
    if (impactStrength >= settings->Impact.Massive * thresholdScale) {
        impactTier = 3;
        breakColor = settings->TrueHUD.PoiseBreakMassiveColor;
        // Direction must be available before the graph receives the tier.
        SetDirectionalStagger(a_aggressor, a_target);
    } else if (impactStrength >= settings->Impact.Large * thresholdScale) {
        impactTier = 2;
        breakColor = settings->TrueHUD.PoiseBreakLargeColor;
        SetDirectionalStagger(a_aggressor, a_target);
    } else if (impactStrength >= settings->Impact.Normal * thresholdScale) {
        impactTier = 1;
        breakColor = settings->TrueHUD.PoiseBreakNormalColor;
    }
    logger::info(
        "[CPR GRAPH DIAG] Classification actor={:08X} mode={} impactStrength={:.3f} "
        "normalThreshold={:.3f} largeThreshold={:.3f} massiveThreshold={:.3f} tier={}",
        a_target->GetFormID(), staggerMode, impactStrength, settings->Impact.Normal * thresholdScale,
        settings->Impact.Large * thresholdScale, settings->Impact.Massive * thresholdScale, impactTier);
    poiseBreakColors[a_target->GetFormID()] = breakColor;
    SetImpactGraphTier(a_target, impactTier);
    return poiseDamagePercent;
}
void PoiseAV::SetDirectionalStagger(RE::Actor* attacker, RE::Actor* target) {
    if (!target) {
        return;
    }
    std::int32_t attackDirection = 0;
    const bool attackerReadOK = attacker && attacker->GetGraphVariableInt("AttackDirectionFHB", attackDirection);
    if (attackDirection < 1 || attackDirection > 3) {
        attackDirection = 0;
    }
    const bool directionWriteOK = target->SetGraphVariableInt("StaggerDirectionCPR", attackDirection);
    std::int32_t directionReadback = -1;
    const bool directionReadOK = target->GetGraphVariableInt("StaggerDirectionCPR", directionReadback);
    logger::info(
        "[CPR GRAPH DIAG] Massive direction target={:08X} attacker={} "
        "attackerReadOK={} direction={} writeOK={} readOK={} actual={}",
        target->GetFormID(), attacker ? attacker->GetFormID() : 0, attackerReadOK, attackDirection, directionWriteOK,
        directionReadOK, directionReadback);
}
void PoiseAV::HandlePoiseBreak(RE::Actor* a_target, RE::Actor* a_aggressor, float a_impactPercent) {
    if (!a_target) {
        return;
    }
    if (GetBoolVariable(a_target, "bKaputt_IsInKillMove")) {
        return;
    }
    auto settings = Settings::GetSingleton();
    a_target->AddToFaction(ForceFullBodyStagger, 0);
    float staggerMagnitude = std::clamp(0.5f + a_impactPercent, 0.5f, 2.0f);
    if (settings->Debug.LogStaggerCalcs) {
        logger::info(FMT_STRING("[Poise Break] {}\n"
                                "  Poise Depleted: Yes\n"
                                "  Impact Strength: {:.1f}%\n"
                                "  Stagger Strength: {:.2f}"),
                     a_target->GetName(), a_impactPercent * 100.0f, staggerMagnitude);
    }
    // Souls-like light actors do not deplete their Poise AV,
    // so give them their own TrueHUD impact flash.
    if (ResolveStaggerMode(a_target) == 2 &&
        a_target->AsActorValueOwner()->GetBaseActorValue(RE::ActorValue::kMass) <= 1.0f &&
        PoiseAVHUD::trueHUDInterface && settings->TrueHUD.SpecialBar) {
        auto colorIt = poiseBreakColors.find(a_target->GetFormID());
        if (colorIt != poiseBreakColors.end()) {
            // Souls-like light actors do not empty their bar. Keep the native
            // one-shot flash, but assign its actual FlashColor (not BarColor).
            PoiseAVHUD::trueHUDInterface->OverrideSpecialBarColor(
                a_target->GetHandle(), TRUEHUD_API::BarColorType::FlashColor, colorIt->second);
        }
        PoiseAVHUD::trueHUDInterface->FlashActorSpecialBar(SKSE::GetPluginHandle(), a_target->GetHandle(), true);
    }
    ApplyCreatureStaggerDamage(a_target);
    staggerRetryDelays[a_target->GetFormID()] = kStaggerRetryInterval;
    TryStagger(a_target, staggerMagnitude, a_aggressor);
}
void PoiseAV::DamageAndCheckPoise(RE::Actor* a_target, RE::Actor* a_aggressor, float a_poiseDamage,
                                  RE::HitData* a_hitData) {
    if (!a_target || a_target->IsDead() || !std::isfinite(a_poiseDamage) ||
        (processingSmallMagicTick ? a_poiseDamage <= 0.0f : std::abs(a_poiseDamage) <= 0.001f)) {
        logger::info("[CPR GRAPH DIAG] DamageAndCheckPoise rejected target={} dead={} inputDamage={}",
                     a_target != nullptr, a_target ? a_target->IsDead() : false, a_poiseDamage);
        return;
    }
    if (a_target->IsPlayerRef()) {
        auto* player = RE::PlayerCharacter::GetSingleton();
        if (player && player->IsGodMode()) {
            return;
        }
    }
    if (!CanDamageActor(a_target)) {
        logger::info("[CPR GRAPH DIAG] CanDamageActor rejected actor={:08X}", a_target->GetFormID());
        return;
    }
    auto settings = Settings::GetSingleton();
    auto avManager = AVManager::GetSingleton();
    float poiseDamagePercent = 0.0f;
    float initialPoiseDamage = a_poiseDamage;
    if (settings->Debug.LogStaggerCalcs && a_poiseDamage > 1.0f) {
        logger::info(FMT_STRING("[Poise Damage Start]\n"
                                "  Target: {}\n"
                                "  Attacker: {}\n"
                                "  Starting Poise Damage: {:.2f}"),
                     a_target->GetName(), a_aggressor ? a_aggressor->GetName() : "Unknown", a_poiseDamage);
    }
    // Attack of Opportunity
    a_poiseDamage = ApplyAttackOfOpportunityMult(a_target, a_poiseDamage);
    float afterAoO = a_poiseDamage;
    float wardReduction = GetWardPoiseReduction(a_target);
    if (wardReduction > 0.0f) {
        float beforeWard = a_poiseDamage;
        a_poiseDamage *= (1.0f - wardReduction);
        if (settings->Debug.LogMagicEffectCalcs) {
            logger::info(
                "[Ward Poise Reduction] {}\n"
                "  Poise Damage Reduced By: {:.1f}%\n"
                "  Poise Damage: {:.2f} -> {:.2f}",
                a_target->GetName(), wardReduction * 100.0f, beforeWard, a_poiseDamage);
        }
    }
    const float afterWard = a_poiseDamage;
    // Level difference scaling
    if (a_poiseDamage > 0.0f && a_aggressor && a_target != a_aggressor) {
        a_poiseDamage = ApplyLevelDifferenceScaling(a_target, a_aggressor, a_poiseDamage);
    }
    float afterLevelScaling = a_poiseDamage;
    // Your custom difficulty scaling
    if (a_poiseDamage > 0.0f && a_aggressor && a_target != a_aggressor) {
        a_poiseDamage = ApplyDifficultyScaling(a_target, a_aggressor, a_poiseDamage);
    }
    float afterDifficulty = a_poiseDamage;
    // Global PC/NPC damage multiplier
    a_poiseDamage = ApplyDamageModifiers(a_target, a_poiseDamage);
    float afterDamageModifiers = a_poiseDamage;
    // External poise integrations
    a_poiseDamage = ApplyExternalDamageCallbacks(a_aggressor, a_target, a_poiseDamage);
    // Vanilla stagger perks remain the last damage modifier.
    if (a_poiseDamage > 0.0f && a_aggressor && a_target != a_aggressor) {
        a_poiseDamage = ApplyVanillaStaggerPerks(a_target, a_aggressor, a_poiseDamage, settings->Debug.LogPerkCalcs);
    }
    // Apply final calculated poise damage.
    a_poiseDamage = std::max(a_poiseDamage, 0.0f);
    if (a_poiseDamage <= 0.0f) {
        logger::info("[CPR GRAPH DIAG] Damage reduced to zero actor={:08X}", a_target->GetFormID());
        return;
    }
    // Spell/effect callbacks have no physical HitData. Projectiles have a
    // source reference but no meaningful melee attack direction.
    auto* source = a_hitData ? a_hitData->sourceRef.get().get() : nullptr;
    auto* directionAttacker = (a_hitData && !(source && source->AsProjectile())) ? a_aggressor : nullptr;
    if (!processingSmallMagicTick) {
        poiseDamagePercent = CheckImpact(a_target, directionAttacker, a_poiseDamage, avManager);
    }
    if (settings->Debug.LogStaggerCalcs && a_poiseDamage > 1.0f) {
        logger::info(FMT_STRING("[Poise Damage Stages] {}\n"
                                "  Starting Poise Damage: {:.2f}\n"
                                "  After Attack of Opportunity: {:.2f}\n"
                                "  After Ward Reduction: {:.2f}\n"
                                "  After Level Scaling: {:.2f}\n"
                                "  After Difficulty Scaling: {:.2f}\n"
                                "  After PC/NPC Modifier: {:.2f}\n"
                                "  Final Poise Damage: {:.2f}"),
                     a_target->GetName(), initialPoiseDamage, afterAoO, afterWard, afterLevelScaling, afterDifficulty,
                     afterDamageModifiers, a_poiseDamage);
    }
    float mass = a_target->AsActorValueOwner()->GetBaseActorValue(RE::ActorValue::kMass);
    const bool soulsLikeLightActor = ResolveStaggerMode(a_target) == 2 && mass <= 1.0f;
    if (!soulsLikeLightActor) {
        std::lock_guard<std::shared_mutex> lk(avManager->mtx);
        avManager->DamageActorValue(g_avName, a_target, a_poiseDamage);
        if (a_poiseDamage > 0.0f) {
            regenDelays[a_target->GetFormID()] = settings->Health.RegenDelay;
        }
    }
    float poise;
    {
        std::lock_guard<std::shared_mutex> lk(avManager->mtx);
        poise = avManager->GetActorValue(g_avName, a_target);
    }
    // Souls-like mode: light actors stagger on every valid hit.
    if (soulsLikeLightActor) {
        HandlePoiseBreak(a_target, a_aggressor, poiseDamagePercent);
    } else if (poise <= 0.0f) {
        HandlePoiseBreak(a_target, a_aggressor, poiseDamagePercent);
    }
    if (settings->Debug.LogStaggerCalcs && a_poiseDamage > 1.0f) {
        float currentPoise;
        float maxPoise;
        {
            std::lock_guard<std::shared_mutex> lk(avManager->mtx);
            currentPoise = avManager->GetActorValue(g_avName, a_target);
            maxPoise = avManager->GetActorValueMax(g_avName, a_target);
        }
        logger::info(FMT_STRING("[Poise Damage Applied] {}\n"
                                "  Poise Damage Taken: {:.2f}\n"
                                "  Remaining Poise: {:.2f} / {:.2f}"),
                     a_target->GetName(), a_poiseDamage, currentPoise, maxPoise);
    }
}
// Run the ordinary poise-damage pipeline without writing impact selectors.
// No buildup counters or timers are used for small magic hits.
namespace SmallMagicTick {
    void Damage(RE::Actor* target, RE::Actor* aggressor, float poiseDamage) {
        const bool previous = processingSmallMagicTick;
        processingSmallMagicTick = true;
        struct ResetFlag {
            bool previous;
            ~ResetFlag() { processingSmallMagicTick = previous; }
        } reset{previous};
        PoiseAV::GetSingleton()->DamageAndCheckPoise(target, aggressor, poiseDamage);
    }
}
void PoiseAV::Update(RE::Actor* a_actor, float a_delta) {
    auto settings = Settings::GetSingleton();
    if (!a_actor) {
        return;
    }
    // Expire impact direction and intensity via the existing actor update.
    // Retry the reset after a temporary 3D unload rather than abandoning it.
    if (auto it = impactGraphResetDelays.find(a_actor->GetFormID()); it != impactGraphResetDelays.end()) {
        if (std::isfinite(a_delta) && a_delta > 0.0f) it->second -= a_delta;
        if (it->second <= 0.0f && a_actor->Is3DLoaded()) {
            const bool tierResetOK = a_actor->SetGraphVariableInt("StaggerTierCPR", 0);
            const bool directionResetOK = a_actor->SetGraphVariableInt("StaggerDirectionCPR", 0);
            logger::info("[CPR GRAPH DIAG] 250ms reset actor={:08X} tierResetOK={} directionResetOK={}",
                         a_actor->GetFormID(), tierResetOK, directionResetOK);
            impactGraphResetDelays.erase(it);
        }
    }
    auto& runtime = a_actor->GetActorRuntimeData();
    if (settings->Debug.LogActorCalcs &&
        (!runtime.currentProcess || !runtime.currentProcess->InHighProcess() || !a_actor->Is3DLoaded())) {
        logger::info(FMT_STRING("[Poise Update Skipped] {}\n"
                                "  Process Available: {}\n"
                                "  High Process: {}\n"
                                "  3D Loaded: {}"),
                     a_actor->GetName(), runtime.currentProcess != nullptr,
                     runtime.currentProcess ? runtime.currentProcess->InHighProcess() : false, a_actor->Is3DLoaded());
    }
    if (!runtime.currentProcess || !runtime.currentProcess->InHighProcess() || !a_actor->Is3DLoaded()) {
        return;
    }
    auto* avManager = AVManager::GetSingleton();
    if (PoiseAVHUD::trueHUDInterface && settings->TrueHUD.SpecialBar) {
        auto actorState = a_actor->AsActorState();
        const bool isStaggered = actorState && actorState->actorState2.staggered;
        auto colorIt = poiseBreakColors.find(a_actor->GetFormID());
        if (isStaggered && colorIt != poiseBreakColors.end()) {
            PoiseAVHUD::trueHUDInterface->OverrideSpecialBarColor(a_actor->GetHandle(),
                                                                  TRUEHUD_API::BarColorType::BarColor, colorIt->second);
        } else if (!CanDamageActor(a_actor)) {
            PoiseAVHUD::trueHUDInterface->OverrideSpecialBarColor(
                a_actor->GetHandle(), TRUEHUD_API::BarColorType::BarColor, settings->TrueHUD.SpecialBarDepletedColor);
        } else {
            PoiseAVHUD::trueHUDInterface->OverrideSpecialBarColor(
                a_actor->GetHandle(), TRUEHUD_API::BarColorType::BarColor, settings->TrueHUD.SpecialBarNormalColor);
        }
    }
    float currentPoise;
    {
        std::lock_guard<std::shared_mutex> lk(avManager->mtx);
        currentPoise = avManager->GetActorValue(g_avName, a_actor);
    }
    if (currentPoise <= 0.0f) {
        const auto actorID = a_actor->GetFormID();
        auto actorState = a_actor->AsActorState();
        const bool isStaggered = actorState && actorState->actorState2.staggered;

        if (isStaggered) {
            // The bar stays empty for the full stagger, not just its first frame.
            staggerRetryDelays.erase(actorID);
            auto [it, inserted] = staggerFlashTimers.try_emplace(actorID, 0.0f);
            (void)inserted;
            if (std::isfinite(a_delta) && a_delta > 0.0f) {
                it->second -= a_delta;
            }
            if (it->second <= 0.0f) {
                if (PoiseAVHUD::trueHUDInterface && settings->TrueHUD.SpecialBar) {
                    const auto colorIt = poiseBreakColors.find(actorID);
                    const auto color = colorIt != poiseBreakColors.end()
                                           ? colorIt->second : settings->TrueHUD.SpecialBarDepletedColor;
                    // TrueHUD uses FlashColor for its special-bar flash, not
                    // BarColor or BackgroundColor. Leave the resource empty.
                    PoiseAVHUD::trueHUDInterface->OverrideSpecialBarColor(
                        a_actor->GetHandle(), TRUEHUD_API::BarColorType::FlashColor, color);
                    // A short flash finishes sooner if poise refills mid-animation.
                    // There is no public TrueHUD API to cancel an in-flight flash.
                    PoiseAVHUD::trueHUDInterface->FlashActorSpecialBar(
                        SKSE::GetPluginHandle(), a_actor->GetHandle(), false);
                }
                it->second = kPoiseBreakFlashInterval;
            }
        } else if (staggerFlashTimers.erase(actorID) > 0) {
            // Stop scheduling flashes as soon as the stagger ends; restore the
            // default color before the poise resource refills.
            if (PoiseAVHUD::trueHUDInterface && settings->TrueHUD.SpecialBar) {
                PoiseAVHUD::trueHUDInterface->RevertSpecialBarColor(
                    a_actor->GetHandle(), TRUEHUD_API::BarColorType::FlashColor);
            }
            {
                std::lock_guard<std::shared_mutex> lk(avManager->mtx);
                avManager->RestoreActorValueToMax(g_avName, a_actor);
            }
            RemoveFromFaction(a_actor, ForceFullBodyStagger);
        } else if (actorState && !GetBoolVariable(a_actor, "bKaputt_IsInKillMove")) {
            // The stagger has not started yet; retain existing retry behavior.
            float& retryDelay = staggerRetryDelays[actorID];
            if (std::isfinite(a_delta) && a_delta > 0.0f) {
                retryDelay -= a_delta;
            }
            if (retryDelay <= 0.0f) {
                retryDelay = kStaggerRetryInterval;
                TryStagger(a_actor, 0.5f, nullptr);
            }
        }
    } else {
        auto formID = a_actor->GetFormID();
        staggerRetryDelays.erase(formID);
        // This also handles poise restored by another system before the
        // native stagger flag clears: no more flash events after refill.
        if (staggerFlashTimers.erase(formID) > 0 &&
            PoiseAVHUD::trueHUDInterface && settings->TrueHUD.SpecialBar) {
            PoiseAVHUD::trueHUDInterface->RevertSpecialBarColor(
                a_actor->GetHandle(), TRUEHUD_API::BarColorType::FlashColor);
        }
        auto it = regenDelays.find(formID);
        if (it != regenDelays.end()) {
            it->second -= a_delta;
            if (it->second > 0.0f) {
                return;
            }
            regenDelays.erase(it);
        }
        float maxPoise;
        {
            std::lock_guard<std::shared_mutex> lk(avManager->mtx);
            maxPoise = avManager->GetActorValueMax(g_avName, a_actor);
        }
        float regenAmount = maxPoise * settings->Health.RegenRate * a_delta;
        {
            std::lock_guard<std::shared_mutex> lk(avManager->mtx);
            avManager->RestoreActorValue(g_avName, a_actor, regenAmount);
        }
    }
}
void PoiseAV::GarbageCollection() {
    auto* avManager = AVManager::GetSingleton();
    // The AV mutex protects only AV storage; the independent transient maps do
    // not require holding it across their actor lookups and erasures.
    {
        std::lock_guard<std::shared_mutex> lk(avManager->mtx);
        for (auto it = avManager->avStorage.begin(); it != avManager->avStorage.end();) {
            try {
                const auto formID = static_cast<RE::FormID>(std::stoul(it.key()));
                if (HasActive3DActor(formID)) {
                    ++it;
                } else {
                    it = avManager->avStorage.erase(it);
                }
            } catch (const std::invalid_argument&) {
                logger::error("Bad input: invalid FormID in AV storage");
                it = avManager->avStorage.erase(it);
            } catch (const std::out_of_range&) {
                logger::error("FormID out of range in AV storage");
                it = avManager->avStorage.erase(it);
            }
        }
    }
    PruneInactiveEntries(regenDelays);
    PruneInactiveEntries(poiseBreakColors);
    PruneInactiveEntries(staggerRetryDelays);
    PruneInactiveEntries(staggerFlashTimers);
    // Reset timers deliberately have a different retention rule: keep them
    // for any actor with 3D, even if that actor is not in high process.
    for (auto it = impactGraphResetDelays.begin(); it != impactGraphResetDelays.end();) {
        auto* form = RE::TESForm::LookupByID(it->first);
        auto* actor = form ? form->As<RE::Actor>() : nullptr;
        if (actor && actor->Is3DLoaded()) {
            ++it;
        } else {
            it = impactGraphResetDelays.erase(it);
        }
    }
}
void PoiseAV::ApplyCreatureStaggerDamage(RE::Actor* a_target) {
    if (!a_target) {
        return;
    }
    auto settings = Settings::GetSingleton();
    float mass = a_target->AsActorValueOwner()->GetBaseActorValue(RE::ActorValue::kMass);
    if (mass < settings->Creature.StaggerDamageMassThreshold) {
        return;
    }
    float damagePercent =
        (mass - settings->Creature.StaggerDamageMassThreshold) * settings->Creature.StaggerDamagePerMass;
    damagePercent = std::clamp(damagePercent, 0.0f, settings->Creature.StaggerDamageCap);
    if (damagePercent <= 0.0f) {
        return;
    }
    float maxHealth = a_target->AsActorValueOwner()->GetPermanentActorValue(RE::ActorValue::kHealth);
    if (maxHealth <= 0.0f) {
        return;
    }
    float healthDamage = maxHealth * damagePercent;
    // CommonLibSSE-NG has no ActorValueOwner::DamageActorValue; damage is a negative restore.
    a_target->AsActorValueOwner()->RestoreActorValue(RE::ACTOR_VALUE_MODIFIER::kDamage, RE::ActorValue::kHealth,
                                                     -healthDamage);
    if (settings->Debug.LogStaggerCalcs) {
        logger::info(FMT_STRING("[Creature Stagger Damage] {}\n"
                                "  Mass: {:.2f}\n"
                                "  Damage Percent: {:.1f}%\n"
                                "  Health Damage: {:.1f}"),
                     a_target->GetName(), mass, damagePercent * 100.0f, healthDamage);
    }
}
//（注：内容由AI生成）
