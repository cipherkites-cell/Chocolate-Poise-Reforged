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

    bool result = false;

    if (a_actor && a_actor->GetActorRuntimeData().currentProcess && !a_actor->IsChild()) {
        switch (settings->Modes.StaggerMode) {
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
                     a_actor ? a_actor->GetName() : "NULL", settings->Modes.StaggerMode);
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
    if (settings->Modes.StaggerMode == 2) {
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

float PoiseAV::GetActorValueMax(RE::Actor* a_actor)

{
    return GetBaseActorValue(a_actor);
}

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

        if (spell->effects.empty() || !spell->effects[0]) {
            return 0.0f;
        }

        float magnitude = spell->effects[0]->effectItem.magnitude;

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
        return 0.0f;
    }

    auto* settings = Settings::GetSingleton();

    // Souls-like mode: thresholds are fixed poise-damage values.
    if (settings->Modes.StaggerMode == 2) {
        const float normalThreshold = settings->Impact.Normal * 100.0f;
        const float largeThreshold = settings->Impact.Large * 100.0f;
        const float massiveThreshold = settings->Impact.Massive * 100.0f;

        uint32_t breakColor = settings->TrueHUD.SpecialBarDepletedColor;

        if (a_poiseDamage >= massiveThreshold) {
            breakColor = settings->TrueHUD.PoiseBreakMassiveColor;
            SetDirectionalStagger(a_aggressor, a_target);
            Cast_Spell(a_target, "BHR_Seismic_Impact", 0.0f);
        } else if (a_poiseDamage >= largeThreshold) {
            breakColor = settings->TrueHUD.PoiseBreakLargeColor;
            SetDirectionalStagger(a_aggressor, a_target);
            Cast_Spell(a_target, "BHR_Powerful_Impact", 0.0f);
        } else if (a_poiseDamage >= normalThreshold) {
            breakColor = settings->TrueHUD.PoiseBreakNormalColor;
            Cast_Spell(a_target, "BHR_Normal_Impact", 0.0f);
        }

        poiseBreakColors[a_target->GetFormID()] = breakColor;

        // Keep the return value normalized for the existing stagger logic.
        return std::clamp(a_poiseDamage / 100.0f, 0.0f, 1.0f);
    }

    // Normal mode: thresholds are percentages of maximum poise.

    float maxPoise;

    {
        std::lock_guard<std::shared_mutex> lk(avManager->mtx);
        maxPoise = avManager->GetActorValueMax(g_avName, a_target);
    }

    float poiseDamagePercent = 0.0f;

    if (maxPoise > 0.0f) {
        poiseDamagePercent = a_poiseDamage / maxPoise;
    }

    uint32_t breakColor = settings->TrueHUD.SpecialBarDepletedColor;

    if (poiseDamagePercent >= settings->Impact.Massive) {
        breakColor = settings->TrueHUD.PoiseBreakMassiveColor;
        SetDirectionalStagger(a_aggressor, a_target);
        Cast_Spell(a_target, "BHR_Seismic_Impact", 0.0f);
    } else if (poiseDamagePercent >= settings->Impact.Large) {
        breakColor = settings->TrueHUD.PoiseBreakLargeColor;
        SetDirectionalStagger(a_aggressor, a_target);
        Cast_Spell(a_target, "BHR_Powerful_Impact", 0.0f);
    } else if (poiseDamagePercent >= settings->Impact.Normal) {
        breakColor = settings->TrueHUD.PoiseBreakNormalColor;
        Cast_Spell(a_target, "BHR_Normal_Impact", 0.0f);
    }

    poiseBreakColors[a_target->GetFormID()] = breakColor;

    return poiseDamagePercent;
}

void PoiseAV::SetDirectionalStagger(RE::Actor* attacker, RE::Actor* target) {
    if (!target) {
        return;
    }

    std::int32_t attackDirection = 0;

    if (attacker) {
        attacker->GetGraphVariableInt("AttackDirectionFHB", attackDirection);
    }

    if (attackDirection < 1 || attackDirection > 3) {
        attackDirection = 0;
    }

    target->SetGraphVariableInt("StaggerDirectionFHB", attackDirection);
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
    if (settings->Modes.StaggerMode == 2 &&
        a_target->AsActorValueOwner()->GetBaseActorValue(RE::ActorValue::kMass) <= 1.0f &&
        PoiseAVHUD::trueHUDInterface && settings->TrueHUD.SpecialBar) {
        auto colorIt = poiseBreakColors.find(a_target->GetFormID());

        if (colorIt != poiseBreakColors.end()) {
            PoiseAVHUD::trueHUDInterface->OverrideSpecialBarColor(a_target->GetHandle(),
                                                                  TRUEHUD_API::BarColorType::BarColor, colorIt->second);
        }

        PoiseAVHUD::trueHUDInterface->FlashActorSpecialBar(SKSE::GetPluginHandle(), a_target->GetHandle(), true);
    }
    ApplyCreatureStaggerDamage(a_target);
    TryStagger(a_target, staggerMagnitude, a_aggressor);
}

void PoiseAV::DamageAndCheckPoise(RE::Actor* a_target, RE::Actor* a_aggressor, float a_poiseDamage,
                                  [[maybe_unused]] RE::HitData* a_hitData) {
    if (!a_target || a_target->IsDead() || std::abs(a_poiseDamage) <= 0.001f) {
        return;
    }

    if (a_target->IsPlayerRef()) {
        auto* player = RE::PlayerCharacter::GetSingleton();
        if (player && player->IsGodMode()) {
            return;
        }
    }

    if (!CanDamageActor(a_target)) {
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

    float afterWard = a_poiseDamage;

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

    // Vanilla stagger perks should be LAST
    if (a_poiseDamage > 0.0f && a_aggressor && a_target != a_aggressor) {
        auto logStaggerPerks = [](RE::Actor* actor, RE::BGSEntryPointPerkEntry::EntryPoint entryPoint,
                                  const char* label) {
            if (!actor) {
                return;
            }

            class StaggerPerkVisitor : public RE::PerkEntryVisitor {
            public:
                StaggerPerkVisitor(RE::Actor* a_actor, const char* a_label) : actor(a_actor), label(a_label) {}

                RE::BSContainer::ForEachResult Visit(RE::BGSPerkEntry* a_entry) override {
                    auto perkEntry = skyrim_cast<RE::BGSEntryPointPerkEntry*>(a_entry);

                    if (!perkEntry) {
                        return RE::BSContainer::ForEachResult::kContinue;
                    }

                    auto perk = perkEntry->perk;

                    logger::info(FMT_STRING("[{}] Actor={} Perk={} EntryPoint={}"), label, actor->GetName(),
                                 perk ? perk->GetName() : "NULL",
                                 static_cast<int>(perkEntry->entryData.entryPoint.underlying()));

                    return RE::BSContainer::ForEachResult::kContinue;
                }

                RE::Actor* actor;
                const char* label;
            };
            StaggerPerkVisitor visitor(actor, label);
            actor->ForEachPerkEntry(entryPoint, visitor);
        };

        float incomingMult = 1.0f;
        float targetMult = 1.0f;

        // Detailed perk enumeration only
        if (settings->Debug.LogPerkCalcs) {
            logStaggerPerks(a_aggressor, static_cast<RE::BGSEntryPointPerkEntry::EntryPoint>(34), "Incoming");
        }

        // Always apply vanilla incoming stagger perks
        ApplyPerkEntryPoint(34, a_aggressor->As<RE::Character>(), a_target->As<RE::Character>(), &incomingMult);

        // Detailed perk enumeration only
        if (settings->Debug.LogPerkCalcs) {
            logStaggerPerks(a_target, static_cast<RE::BGSEntryPointPerkEntry::EntryPoint>(33), "Target");
        }

        // Always apply vanilla target stagger perks
        ApplyPerkEntryPoint(33, a_target->As<RE::Character>(), a_aggressor->As<RE::Character>(), &targetMult);

        float vanillaStaggerMult = incomingMult * targetMult;

        if (settings->Debug.LogPerkCalcs && std::abs(vanillaStaggerMult - 1.0f) > 0.001f) {
            logger::info(FMT_STRING("[Vanilla Stagger Perks]\n"
                                    "  Attacker Perk Modifier: {:.2f}x\n"
                                    "  Target Perk Modifier: {:.2f}x\n"
                                    "  Combined Effect: {:.2f}x\n"
                                    "  Poise Damage: {:.2f} -> {:.2f}"),
                         incomingMult, targetMult, vanillaStaggerMult, a_poiseDamage,
                         a_poiseDamage * vanillaStaggerMult);
        }

        // Always apply final vanilla multiplier
        a_poiseDamage *= vanillaStaggerMult;
    }

    // Apply final calculated poise damage.
    a_poiseDamage = std::max(a_poiseDamage, 0.0f);
    poiseDamagePercent = CheckImpact(a_target, a_aggressor, a_poiseDamage, avManager);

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
    const bool soulsLikeLightActor = settings->Modes.StaggerMode == 2 && mass <= 1.0f;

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

void PoiseAV::Update(RE::Actor* a_actor, float a_delta) {
    auto settings = Settings::GetSingleton();
    if (!a_actor) {
        return;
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
    // auto* settings = Settings::GetSingleton();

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
        auto actorState = a_actor->AsActorState();

        if (actorState && actorState->actorState2.staggered) {
            {
                std::lock_guard<std::shared_mutex> lk(avManager->mtx);
                avManager->RestoreActorValueToMax(g_avName, a_actor);
            }

            if (PoiseAVHUD::trueHUDInterface && settings->TrueHUD.SpecialBar) {
                PoiseAVHUD::trueHUDInterface->FlashActorSpecialBar(SKSE::GetPluginHandle(), a_actor->GetHandle(), true);
            }
            RemoveFromFaction(a_actor, ForceFullBodyStagger);
        } else {
            if (!GetBoolVariable(a_actor, "bKaputt_IsInKillMove") && actorState && !actorState->actorState2.staggered) {
                TryStagger(a_actor, 0.5f, nullptr);
            }
        }
    } else {
        auto formID = a_actor->GetFormID();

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
    std::lock_guard<std::shared_mutex> lk(avManager->mtx);

    for (auto it = avManager->avStorage.begin(); it != avManager->avStorage.end();) {
        try {
            auto formID = static_cast<RE::FormID>(std::stoul(it.key()));
            auto* form = RE::TESForm::LookupByID(formID);
            auto* actor = form ? form->As<RE::Actor>() : nullptr;

            if (actor) {
                auto& runtime = actor->GetActorRuntimeData();

                if (runtime.currentProcess && runtime.currentProcess->InHighProcess() && actor->Is3DLoaded()) {
                    ++it;
                    continue;
                }
            }

            it = avManager->avStorage.erase(it);
        } catch (const std::invalid_argument&) {
            logger::error("Bad input: invalid FormID in AV storage");
            it = avManager->avStorage.erase(it);
        } catch (const std::out_of_range&) {
            logger::error("FormID out of range in AV storage");
            it = avManager->avStorage.erase(it);
        }
    }

    // Clean stale poise regeneration delay entries.
    for (auto it = regenDelays.begin(); it != regenDelays.end();) {
        auto* form = RE::TESForm::LookupByID(it->first);
        auto* actor = form ? form->As<RE::Actor>() : nullptr;

        if (actor) {
            auto& runtime = actor->GetActorRuntimeData();

            if (runtime.currentProcess && runtime.currentProcess->InHighProcess() && actor->Is3DLoaded()) {
                ++it;
                continue;
            }
        }

        it = regenDelays.erase(it);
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

    a_target->AsActorValueOwner()->DamageActorValue(RE::ActorValue::kHealth, healthDamage);

    if (settings->Debug.LogStaggerCalcs) {
        logger::info(FMT_STRING("[Creature Stagger Damage] {}\n"
                                "  Mass: {:.2f}\n"
                                "  Damage Percent: {:.1f}%\n"
                                "  Health Damage: {:.1f}"),
                     a_target->GetName(), mass, damagePercent * 100.0f, healthDamage);
    }
}