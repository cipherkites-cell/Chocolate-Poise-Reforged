#include "HitEventHandler.h"

#include <algorithm>
#include <cmath>
#include <optional>
#include <string>

#include "ActiveEffectHandler.h"
#include "Integrations.h"
#include "PoiseAV.h"
#include "Settings.h"
#undef min
#undef max
#include <limits>

namespace {
    // Damage preview only. Healing/recovery is handled by ActiveEffectHandler.
    // Read-only lookups must not create keys in JSONSettings.
    std::optional<float> FindMagicPreviewDamageMultiplier(const std::string& avName) {
        const auto& config = Settings::GetSingleton()->JSONSettings;
        if (!config.is_object()) return std::nullopt;

        const auto magic = config.find("Magic Effects");
        if (magic == config.end() || !magic->is_object()) return std::nullopt;

        const auto actorValues = magic->find("Actor Values");
        if (actorValues == magic->end() || !actorValues->is_object()) return std::nullopt;

        const auto damage = actorValues->find("Damage");
        if (damage == actorValues->end() || !damage->is_object()) return std::nullopt;

        const auto value = damage->find(avName);
        if (value == damage->end() || !value->is_number()) return std::nullopt;

        const float multiplier = value->get<float>();
        return std::isfinite(multiplier) ? std::optional<float>{ multiplier } : std::nullopt;
    }

    // Match the diminishing-returns formula used for actual magic hits
    // in ActiveEffectHandler::ProcessValueModifier().
    float ScaleMagicPreviewPoiseDamage(float poiseDamage) {
        if (poiseDamage > 25.0f) {
            const float excess = poiseDamage - 25.0f;
            poiseDamage = 25.0f + (excess / (1.0f + (excess / 100.0f)));
        }
        return poiseDamage;
    }

    // Used by both projectile-hit calculations and the character-sheet preview.
    // Only the weapon/ammo source differs; the poise formula remains identical.
    struct ProjectilePoiseTerms {
        float weaponFactor = 1.0f;
        float drawFactor = 1.0f;
        float arrowDamage = 0.0f;
        float bowBonus = 0.0f;
        float stagger = 0.0f;
    };

    ProjectilePoiseTerms CalculateProjectilePoiseTerms(
        RE::Actor* aggressor, RE::TESObjectWEAP* weapon, RE::TESAmmo* ammo, float weaponDamage)
    {
        const auto* settings = Settings::GetSingleton();
        ProjectilePoiseTerms terms;

        if (weapon->weaponData.animationType == RE::WEAPON_TYPE::kCrossbow) {
            terms.weaponFactor = settings->Weapon.CrossbowMult;
        } else {
            terms.weaponFactor = settings->Weapon.BowDamageMult;

            const float bowSpeed = weapon->GetSpeed();
            if (bowSpeed > 0.0f) {
                terms.drawFactor = 1.0f + ((1.0f / bowSpeed) - 1.0f) * settings->Weapon.BowDrawSpeedMult;
            }
        }

        if (ammo) {
            terms.arrowDamage = ammo->GetRuntimeData().data.damage;
        }

        terms.stagger = (weaponDamage * terms.drawFactor * terms.weaponFactor) +
                        (terms.arrowDamage * settings->Weapon.ArrowDamageMult);

        if (aggressor && aggressor->AsActorValueOwner()) {
            terms.bowBonus = aggressor->AsActorValueOwner()->GetActorValue(RE::ActorValue::kBowStaggerBonus);
        }

        terms.stagger *= 1.0f + terms.bowBonus;
        return terms;
    }
}

float HitEventHandler::GetWeaponDamage(RE::TESObjectWEAP* a_weapon, bool ignoreWeight) {
    if (!a_weapon || !_minWeapon || !_maxWeapon) {
        return 0.0f;
    }

    auto settings = Settings::GetSingleton();
    float weaponMult = 1.0f;

    // Weapon type calculation
    std::string weaponType = "Misc";

    for (int index = a_weapon->numKeywords - 1; index >= 0; index--) {
        if (!a_weapon->keywords[index]) {
            continue;
        }

        std::string keyword = a_weapon->keywords[index]->formEditorID.c_str();

        auto pos = keyword.find("WeapType");
        if (pos != 0) {
            continue;
        }

        weaponType = keyword.substr(pos + 8);

        if (weaponType == "Bow" && a_weapon->weaponData.animationType == RE::WEAPON_TYPE::kCrossbow) {
            weaponType = "Crossbow";
        }

        break;
    }

    if (weaponType == "Dagger") {
        weaponMult = settings->WeaponTypes.Dagger;
    } else if (weaponType == "Sword") {
        weaponMult = settings->WeaponTypes.Sword;
    } else if (weaponType == "Greatsword") {
        weaponMult = settings->WeaponTypes.Greatsword;
    } else if (weaponType == "WarAxe") {
        weaponMult = settings->WeaponTypes.WarAxe;
    } else if (weaponType == "Battleaxe") {
        weaponMult = settings->WeaponTypes.Battleaxe;
    } else if (weaponType == "Mace") {
        weaponMult = settings->WeaponTypes.Mace;
    } else if (weaponType == "Warhammer") {
        weaponMult = settings->WeaponTypes.Warhammer;
    } else if (weaponType == "Bow") {
        weaponMult = settings->WeaponTypes.Bow;
    } else if (weaponType == "Crossbow") {
        weaponMult = settings->WeaponTypes.Crossbow;
    } else if (weaponType == "Claw") {
        weaponMult = settings->WeaponTypes.Claw;
    } else if (weaponType == "Halberd") {
        weaponMult = settings->WeaponTypes.Halberd;
    } else if (weaponType == "Katana") {
        weaponMult = settings->WeaponTypes.Katana;
    } else if (weaponType == "Pike") {
        weaponMult = settings->WeaponTypes.Pike;
    } else if (weaponType == "Spear") {
        weaponMult = settings->WeaponTypes.Spear;
    } else if (weaponType == "QtrStaff") {
        weaponMult = settings->WeaponTypes.QtrStaff;
    } else if (weaponType == "Rapier") {
        weaponMult = settings->WeaponTypes.Rapier;
    } else if (weaponType == "Javelin") {
        weaponMult = settings->WeaponTypes.Javelin;
    } else if (weaponType == "Lance") {
        weaponMult = settings->WeaponTypes.Lance;
    } else if (weaponType == "LightGreatSword") {
        weaponMult = settings->WeaponTypes.LightGreatSword;
    } else if (weaponType == "Claymore") {
        weaponMult = settings->WeaponTypes.Claymore;
    } else if (weaponType == "Whip") {
        weaponMult = settings->WeaponTypes.Whip;
    } else if (weaponType == "Shield") {
        weaponMult = settings->WeaponTypes.Shield;
    } else {
        weaponMult = settings->WeaponTypes.Misc;
    }

    float weightContrib = settings->Weapon.WeightContribution;

    // 2. Get base attack damage stats from the cached baseline weapons
    float minDamage = _minWeapon->GetAttackDamage();
    float maxDamage = _maxWeapon->GetAttackDamage() * settings->Global.EquipmentReferenceMultiplier;
    float currentDamage = a_weapon->GetAttackDamage();

    // 3. Prevent division by zero
    float damageRange = maxDamage - minDamage;
    if (damageRange <= 0.0f) {
        return std::clamp(settings->Global.MinPoise * weaponMult, 0.0f, 200.0f);
    }
    // 4. Apply the rescaled damage curve
    float normalizedDamage = std::clamp((currentDamage - minDamage) / damageRange, 0.0f, 1.0f);

    // Controls how strongly each point of weapon damage
    // contributes to the weapon's poise value.
    float damageContribution = settings->Weapon.DamageContribution;

    normalizedDamage *= damageContribution;

    normalizedDamage = std::clamp(normalizedDamage, 0.0f, 1.0f);

    float r1 = normalizedDamage * settings->Global.WeaponScalingCurve;

    float r2 = r1 / (1.0f + r1);

    // 5. Weight modifies the effectiveness of the weapon's damage
    float weightMultiplier = 1.0f;

    if (!ignoreWeight) {
        weightMultiplier += a_weapon->weight * weightContrib;
    }

    float basePoiseFactor = std::clamp(r2 * weightMultiplier, 0.0f, 1.0f);

    // 6. Map the final curve output to the target poise range
    float minPoise = settings->Global.MinPoise;
    float maxPoise = settings->Global.MaxPoise;
    // Assuming r2 naturally spans from 0.0 to a theoretical ceiling,
    // we can lerp or scale it directly across your target poise bounds:
    float finalValue = std::lerp(minPoise, maxPoise, basePoiseFactor);

    if (settings->Debug.LogWeaponCalcs) {
        logger::info(FMT_STRING("[Weapon Poise] {}\n"
                                "  Damage: {:.0f}\n"
                                "  Weight: {:.1f}\n"
                                "  Damage Scaling: {:.1f}%\n"
                                "  Weight Bonus: +{:.1f}%\n"
                                "  Weapon Type Bonus: +{:.1f}%\n"
                                "  Poise Damage: {:.2f}"),
                     a_weapon->GetName(), currentDamage, a_weapon->weight, normalizedDamage * 100.0f,
                     (weightMultiplier - 1.0f) * 100.0f, (weaponMult - 1.0f) * 100.0f, finalValue * weaponMult);
    }
    return std::clamp(finalValue * weaponMult, 0.0f, 200.0f);
}

float HitEventHandler::CalculateWeaponStagger(RE::Actor* aggressor, RE::TESObjectWEAP* weapon) {
    auto settings = Settings::GetSingleton();

    if (!weapon) {
        return 0.0f;
    }

    // Unarmed attacks already return their fully calculated poise damage
    if (weapon->IsHandToHandMelee()) {
        return GetUnarmedDamage(aggressor);
    }

    float weaponDamage = GetWeaponDamage(weapon);

    return weaponDamage * settings->Weapon.MeleeMult;
}

float HitEventHandler::CalculateProjectileStagger(RE::Actor* aggressor, RE::Projectile* projectile) {
    auto settings = Settings::GetSingleton();

    auto& data = projectile->GetProjectileRuntimeData();

    if (!data.weaponSource) {
        return 0.0f;
    }

    bool isCrossbow = data.weaponSource->weaponData.animationType == RE::WEAPON_TYPE::kCrossbow;

    float weaponDamage = GetWeaponDamage(data.weaponSource);

    const auto terms = CalculateProjectilePoiseTerms(aggressor, data.weaponSource, data.ammoSource, weaponDamage);
    const float stagger = terms.stagger;

    if (settings->Debug.LogWeaponCalcs) {
        logger::info(FMT_STRING("[Projectile Poise] {}\n"
                                "  Type: {}\n"
                                "  Ammunition: {}\n"
                                "  Weapon Damage: {:.0f}\n"
                                "  Weapon Multiplier: {:.2f}x\n"
                                "  Draw Strength Multiplier: {:.2f}x\n"
                                "  Ammunition Damage: {:.0f}\n"
                                "  Ammunition Contribution: {:.1f}%\n"
                                "  Bow Stagger Bonus: {:.1f}%\n"
                                "  Poise Damage: {:.2f}"),
                     data.weaponSource->GetName(), isCrossbow ? "Crossbow" : "Bow",
                     data.ammoSource ? data.ammoSource->GetName() : "None", weaponDamage, terms.weaponFactor, terms.drawFactor,
                     terms.arrowDamage, settings->Weapon.ArrowDamageMult * 100.0f, terms.bowBonus * 100.0f, stagger);
    }

    return stagger;
}

bool HitEventHandler::IsShieldStrike(RE::Actor* actor, RE::HitData* hitData) {
    if (!actor || !hitData) {
        return false;
    }

    if (hitData->skill != RE::ActorValue::kNone) {
        return false;
    }

    auto leftHand = actor->GetEquippedObject(true);

    auto shield = leftHand ? leftHand->As<RE::TESObjectARMO>() : nullptr;

    if (!shield || !shield->IsShield()) {
        return false;
    }

    const auto flags = hitData->flags.underlying();

    if (flags != 196608 && flags != 196609) {
        return false;
    }

    return true;
}

float HitEventHandler::GetShieldDamage(RE::Actor* a_actor) {
    auto settings = Settings::GetSingleton();

    if (!a_actor || !_minShield || !_maxShield) {
        return 0.0f;
    }

    auto leftHand = a_actor->GetEquippedObject(true);
    auto shield = leftHand ? leftHand->As<RE::TESObjectARMO>() : nullptr;

    if (!shield || !shield->IsShield()) {
        return 0.0f;
    }

    // ==========================
    // Shield Armor Scaling
    // ==========================

    float minArmor = _minShield->GetArmorRating();

    float maxArmor = _maxShield->GetArmorRating() * settings->Global.EquipmentReferenceMultiplier;

    float minWeight = _minShield->GetWeight();
    float maxWeight = _maxShield->GetWeight();

    float armorRange = maxArmor - minArmor;

    if (armorRange <= 0.0f) {
        armorRange = 1.0f;
    }

    float weightRange = maxWeight - minWeight;

    if (weightRange <= 0.0f) {
        weightRange = 1.0f;
    }

    float normalizedArmor = std::clamp((shield->GetArmorRating() - minArmor) / armorRange, 0.0f, 1.0f);

    float normalizedWeight = std::clamp((shield->GetWeight() - minWeight) / weightRange, 0.0f, 1.0f);

    // Same ARR curve as weapons/gauntlets

    float armorR1 = normalizedArmor * settings->Global.ArmorScalingCurve;

    float armorR2 = armorR1 / (1.0f + armorR1);

    float weightMultiplier = 1.0f + (normalizedWeight * settings->Shield.WeightContribution);

    float baseFactor = std::clamp(armorR2 * settings->Shield.ArmorContribution * weightMultiplier, 0.0f, 1.0f);

    // Shield impact range
    // Hide -> Daedric

    float poiseDamage = std::lerp(settings->Global.MinPoise, settings->Global.MaxPoise, baseFactor);

    // ==========================
    // Block Skill Scaling
    // ==========================

    auto avOwner = a_actor->AsActorValueOwner();

    float blockSkill = avOwner ? avOwner->GetActorValue(RE::ActorValue::kBlock) : 0.0f;

    float blockMultiplier = std::clamp(0.75f + (blockSkill / 100.0f) * 0.5f, 0.75f, 1.25f);

    poiseDamage *= blockMultiplier;

    if (settings->Debug.LogWeaponCalcs) {
        logger::info(FMT_STRING("[Shield Poise] {}\n"
                                "  Armor Rating: {:.0f}\n"
                                "  Weight: {:.1f}\n"
                                "  Armor Scaling: {:.1f}%\n"
                                "  Weight Scaling: {:.1f}%\n"
                                "  Block Skill: {:.0f}\n"
                                "  Block Skill Bonus: +{:.1f}%\n"
                                "  Poise Damage: {:.2f}"),
                     shield->GetName(), shield->GetArmorRating(), shield->GetWeight(), normalizedArmor * 100.0f,
                     normalizedWeight * 100.0f, blockSkill, (blockMultiplier - 1.0f) * 100.0f, poiseDamage);
    }
    return std::clamp(poiseDamage, 0.0f, 200.0f);
}

float HitEventHandler::GetUnarmedDamage(RE::Actor* a_actor) {
    auto settings = Settings::GetSingleton();

    if (!a_actor || !_minWeapon || !_maxWeapon) {
        return 0.0f;
    }
    // Base Skyrim unarmed damage
    auto* actorValueOwner = a_actor->AsActorValueOwner();
    if (!actorValueOwner) {
        return 0.0f;
    }

    float unarmedDamage = actorValueOwner->GetActorValue(RE::ActorValue::kUnarmedDamage);

    if (unarmedDamage <= 0.0f) {
        return 0.0f;
    }

    // Same normalization curve as weapons
    float minDamage = _minWeapon->GetAttackDamage();
    float maxDamage = _maxWeapon->GetAttackDamage() * settings->Global.EquipmentReferenceMultiplier;

    float damageRange = maxDamage - minDamage;

    // Invalid reference range: retain normal gauntlet, skill and H2H scaling.
    float normalizedDamage = damageRange > 0.0f
        ? std::clamp((unarmedDamage - minDamage) / damageRange, 0.0f, 1.0f)
        : 0.0f;

    float r1 = normalizedDamage * settings->Global.WeaponScalingCurve;
    float r2 = r1 / (1.0f + r1);

    float poiseDamage = std::lerp(settings->Global.MinPoise, settings->Global.MaxPoise, r2);

    // ==========================
    // Gauntlet Armor Scaling
    // ==========================

    auto gauntlet = a_actor->GetWornArmor(RE::BGSBipedObjectForm::BipedObjectSlot::kHands);

    if (gauntlet && _minGauntlet && _maxGauntlet) {
        float minArmor = _minGauntlet->GetArmorRating();
        float maxArmor = _maxGauntlet->GetArmorRating() * settings->Global.EquipmentReferenceMultiplier;

        float minWeight = _minGauntlet->GetWeight();
        float maxWeight = _maxGauntlet->GetWeight();

        float armorRange = maxArmor - minArmor;
        if (armorRange <= 0.0f) armorRange = 1.0f;

        float weightRange = maxWeight - minWeight;
        if (weightRange <= 0.0f) weightRange = 1.0f;

        // Normalize armor and weight independently
        float normalizedArmor = std::clamp((gauntlet->GetArmorRating() - minArmor) / armorRange, 0.0f, 1.0f);

        float normalizedWeight = std::clamp((gauntlet->GetWeight() - minWeight) / weightRange, 0.0f, 1.0f);

        // Same rescale curve used by weapons
        float armorR1 = normalizedArmor * settings->Global.ArmorScalingCurve;

        float armorR2 = armorR1 / (1.0f + armorR1);

        // Armor and weight each have their own INI contribution
        float weightMultiplier = 1.0f + (normalizedWeight * settings->Unarmed.WeightContribution);

        float baseFactor = std::clamp(armorR2 * settings->Unarmed.ArmorContribution * weightMultiplier, 0.0f, 1.0f);

        // Convert into poise value
        float gauntletBonus = std::lerp(0.0f, 25.0f, baseFactor);

        // Heavy/Light specific scaling
        float armorTypeContribution = gauntlet->IsHeavyArmor() ? settings->Unarmed.HeavyGauntletContribution
                                                               : settings->Unarmed.LightGauntletContribution;

        poiseDamage += gauntletBonus * armorTypeContribution;

        if (settings->Debug.LogWeaponCalcs) {
            logger::info(FMT_STRING("[Gauntlet Poise] {}\n"
                                    "  Armor Type: {}\n"
                                    "  Armor Rating: {:.0f}\n"
                                    "  Weight: {:.1f}\n"
                                    "  Armor Scaling: {:.1f}%\n"
                                    "  Weight Scaling: {:.1f}%\n"
                                    "  Armor Type Multiplier: {:.2f}x\n"
                                    "  Poise Bonus: +{:.2f}"),
                         gauntlet->GetName(), gauntlet->IsHeavyArmor() ? "Heavy" : "Light", gauntlet->GetArmorRating(),
                         gauntlet->GetWeight(), normalizedArmor * 100.0f, normalizedWeight * 100.0f,
                         armorTypeContribution, gauntletBonus * armorTypeContribution);
        }
    }

    // ==========================
    // Skill Scaling
    // ==========================
    float skillValue = 0.0f;

    if (actorValueOwner) {
        switch (settings->Unarmed.SkillType) {
            case 0:  // None
                break;

            case 1:  // One-Handed
                skillValue = actorValueOwner->GetActorValue(RE::ActorValue::kOneHanded);
                break;

            case 2:  // Two-Handed
                skillValue = actorValueOwner->GetActorValue(RE::ActorValue::kTwoHanded);
                break;

            case 3:  // Archery
                skillValue = actorValueOwner->GetActorValue(RE::ActorValue::kArchery);
                break;

            case 4:  // Block
                skillValue = actorValueOwner->GetActorValue(RE::ActorValue::kBlock);
                break;

            case 5:  // Heavy Armor
                skillValue = actorValueOwner->GetActorValue(RE::ActorValue::kHeavyArmor);
                break;

            case 6:  // Light Armor
                skillValue = actorValueOwner->GetActorValue(RE::ActorValue::kLightArmor);
                break;

            case 7:  // Pickpocket
                skillValue = actorValueOwner->GetActorValue(RE::ActorValue::kPickpocket);
                break;

            case 8:  // Lockpicking
                skillValue = actorValueOwner->GetActorValue(RE::ActorValue::kLockpicking);
                break;

            case 9:  // Sneak
                skillValue = actorValueOwner->GetActorValue(RE::ActorValue::kSneak);
                break;

            case 10:  // Alchemy
                skillValue = actorValueOwner->GetActorValue(RE::ActorValue::kAlchemy);
                break;

            case 11:  // Speech
                skillValue = actorValueOwner->GetActorValue(RE::ActorValue::kSpeech);
                break;

            case 12:  // Alteration
                skillValue = actorValueOwner->GetActorValue(RE::ActorValue::kAlteration);
                break;

            case 13:  // Conjuration
                skillValue = actorValueOwner->GetActorValue(RE::ActorValue::kConjuration);
                break;

            case 14:  // Destruction
                skillValue = actorValueOwner->GetActorValue(RE::ActorValue::kDestruction);
                break;

            case 15:  // Illusion
                skillValue = actorValueOwner->GetActorValue(RE::ActorValue::kIllusion);
                break;

            case 16:  // Restoration
                skillValue = actorValueOwner->GetActorValue(RE::ActorValue::kRestoration);
                break;

            case 17:  // Enchanting
                skillValue = actorValueOwner->GetActorValue(RE::ActorValue::kEnchanting);
                break;

            case 18:  // Smithing
                skillValue = actorValueOwner->GetActorValue(RE::ActorValue::kSmithing);
                break;

            default:
                break;
        }
    }

    float skillMultiplier = 1.0f + (skillValue / 100.0f) * settings->Unarmed.SkillContribution;

    poiseDamage *= skillMultiplier;

    // ==========================
    // Final H2H multiplier
    // ==========================
    float multiplier = settings->Unarmed.DamageMultiplier;

    poiseDamage *= multiplier;

    if (settings->Debug.LogWeaponCalcs) {
        const char* skillName = "None";

        constexpr const char* skillNames[] = {"None",        "One-Handed",  "Two-Handed", "Archery",     "Block",
                                              "Heavy Armor", "Light Armor", "Pickpocket", "Lockpicking", "Sneak",
                                              "Alchemy",     "Speech",      "Alteration", "Conjuration", "Destruction",
                                              "Illusion",    "Restoration", "Enchanting", "Smithing"};

        if (settings->Unarmed.SkillType >= 0 && settings->Unarmed.SkillType <= 18) {
            skillName = skillNames[settings->Unarmed.SkillType];
        }

        logger::info(FMT_STRING("[Unarmed Poise] {}\n"
                                "  Unarmed Damage: {:.0f}\n"
                                "  Skill: {} ({:.0f})\n"
                                "  Skill Bonus: +{:.1f}%\n"
                                "  Gauntlets: {}\n"
                                "  Hand-to-Hand Multiplier: {:.2f}x\n"
                                "  Poise Damage: {:.2f}"),
                     a_actor->GetName(), unarmedDamage, skillName, skillValue, (skillMultiplier - 1.0f) * 100.0f,
                     gauntlet ? gauntlet->GetName() : "None", multiplier, poiseDamage);
    }

    return std::clamp(poiseDamage, 0.0f, 200.0f);
}

float HitEventHandler::GetBashDamage(RE::TESObjectARMO* a_bashingItem) {
    if (!a_bashingItem) {
        return 0.0f;
    }

    return a_bashingItem->weight * Settings::GetSingleton()->WeaponTypes.Shield;
}

float HitEventHandler::GetMiscDamage() { return 5.0f * Settings::GetSingleton()->WeaponTypes.Misc; }

float HitEventHandler::GetStaffDamage(RE::Actor* a_actor, RE::TESObjectWEAP* a_staff) {
    if (!a_actor || !a_staff) {
        return 0.0f;
    }

    auto* enchantment = a_staff->formEnchanting;

    if (!enchantment) {
        return 0.0f;
    }

    auto settings = Settings::GetSingleton();

    float totalDamage = 0.0f;

    for (const auto& effect : enchantment->effects) {
        if (!effect || !effect->baseEffect || !effect->baseEffect->IsDetrimental()) {
            continue;
        }

        const auto actorValue = effect->baseEffect->data.primaryAV;

        const float magnitude = effect->effectItem.magnitude;

        std::string avName{magic_enum::enum_name(actorValue)};

        if (avName.empty()) {
            continue;
        }

        // Remove k prefix
        // kHealth -> Health
        avName.erase(0, 1);

        const auto damageMultiplier = FindMagicPreviewDamageMultiplier(avName);

        if (!damageMultiplier) {
            continue;
        }

        float poiseDamage = *damageMultiplier * magnitude;

        if (poiseDamage <= 0.0f) {
            continue;
        }

        // ====================================================
        // Attacker perk modifiers
        // ====================================================

        float baseMult = 1.0f;

        PoiseAV::ApplyPerkEntryPoint(34, a_actor->As<RE::Character>(), a_actor->As<RE::Character>(), &baseMult);

        poiseDamage *= baseMult;

        // ====================================================
        // Attacker damage multiplier
        // ====================================================

        poiseDamage *= settings->GetDamageMultiplier(a_actor, a_actor);

        // ====================================================
        // Magic damage multiplier
        // ====================================================

        poiseDamage *= settings->Magic.DamageMult;

        // ====================================================
        // Magic scaling
        // ====================================================

        poiseDamage = ScaleMagicPreviewPoiseDamage(poiseDamage);

        totalDamage += poiseDamage;

        if (settings->Debug.LogMagicEffectCalcs) {
            logger::info(FMT_STRING("[Staff Poise] {}\n"
                                    "  Staff: {}\n"
                                    "  Effect: {}\n"
                                    "  Magnitude: {:.1f}\n"
                                    "  Effect Poise Damage: {:.2f}\n"
                                    "  Total Poise Damage: {:.2f}"),
                         a_actor->GetName(), a_staff->GetName(), avName, magnitude, poiseDamage, totalDamage);
        }
    }

    return std::clamp(totalDamage, 0.0f, 200.0f);
}

bool HitEventHandler::IsCreature(RE::Actor* actor) {
    if (!actor) {
        return false;
    }

    auto race = actor->GetRace();
    if (!race) {
        return false;
    }

    static auto creatureKeyword = RE::TESForm::LookupByID<RE::BGSKeyword>(0x13795);  // ActorTypeCreature

    static auto animalKeyword = RE::TESForm::LookupByID<RE::BGSKeyword>(0x13798);  // ActorTypeAnimal

    static auto dwarvenKeyword = RE::TESForm::LookupByID<RE::BGSKeyword>(0x1397A);  // ActorTypeDwarven

    bool hasCreature = creatureKeyword && race->HasKeyword(creatureKeyword);

    bool hasAnimal = animalKeyword && race->HasKeyword(animalKeyword);

    bool hasDwarven = dwarvenKeyword && race->HasKeyword(dwarvenKeyword);

    bool result = hasCreature || hasAnimal || hasDwarven;

    return result;
}

float HitEventHandler::ApplyAttackMultiplier(RE::HitData* hitData, float stagger) {
    auto settings = Settings::GetSingleton();

    if (!hitData) {
        return stagger;
    }

    const float staggerOffset = hitData->attackData ? hitData->attackData->data.staggerOffset : 0.0f;
    const bool isPowerAttack = hitData->flags.any(RE::HitData::Flag::kPowerAttack);

    // Original Chocolate Poise stagger scaling.
    const float staggerMult = 1.0f + staggerOffset;

    // Apply configurable attack multiplier on top.
    const float attackMult = isPowerAttack ? settings->Attack.PowerAttackMult : settings->Attack.NormalAttackMult;

    const float totalMult = staggerMult * attackMult;
    const float result = stagger * totalMult;

    if (settings->Debug.LogStaggerCalcs) {
        logger::info(FMT_STRING("[Attack Poise] {}\n"
                                "  Starting Poise: {:.2f}\n"
                                "  Stagger Offset: {:.2f}\n"
                                "  Original Stagger Multiplier: {:.2f}x\n"
                                "  Configured Attack Multiplier: {:.2f}x\n"
                                "  Total Multiplier: {:.2f}x\n"
                                "  Poise After Attack Bonus: {:.2f}"),
                     isPowerAttack ? "Power Attack" : "Normal Attack", stagger, staggerOffset, staggerMult, attackMult,
                     totalMult, result);
    }

    return result;
}

float HitEventHandler::CalculateBashStagger(RE::Actor* aggressor, RE::HitData* hitData) {
    if (!aggressor) {
        return 0.0f;
    }

    auto settings = Settings::GetSingleton();
    float bashMultiplier = settings->Blocking.BashMult;

    if (hitData && hitData->flags.any(RE::HitData::Flag::kPowerAttack)) {
        bashMultiplier *= settings->Blocking.PowerBashMult;
    }

    auto leftHand = aggressor->GetEquippedObject(true);
    auto rightHand = aggressor->GetEquippedObject(false);

    if (leftHand && leftHand->formType == RE::FormType::Armor) {
        if (auto* armor = leftHand->As<RE::TESObjectARMO>()) {
            // Shield bashes and shield strikes use the same base poise formula.
            // Preserve the existing bash multiplier and non-shield fallback.
            const float baseDamage = armor->IsShield() ? GetShieldDamage(aggressor) : GetBashDamage(armor);
            return baseDamage * bashMultiplier;
        }
        return GetMiscDamage() * bashMultiplier;
    }

    if (rightHand && rightHand->formType == RE::FormType::Weapon) {
        if (auto* weapon = rightHand->As<RE::TESObjectWEAP>()) {
            return GetWeaponDamage(weapon) * bashMultiplier;
        }

        return GetMiscDamage() * bashMultiplier;
    }

    return GetMiscDamage() * bashMultiplier;
}

float HitEventHandler::ApplyArmorReduction(RE::Actor* target, float stagger) {
    if (!target || stagger <= 0.0f) {
        return stagger;
    }

    auto settings = Settings::GetSingleton();

    // ============================================================
    // Armor Constants
    // ============================================================

    constexpr float kArmorCap = 1000.0f;
    constexpr float kMaxReduction = 0.60f;
    constexpr float kMaxArmorWeight = 100.0f;

    // ============================================================
    // Armor Rating
    // ============================================================

    float totalArmor = (std::max)(0.0f, static_cast<float>(target->GetActorRuntimeData().armorRating));

    // ============================================================
    // Armor Effectiveness
    // ============================================================

    float armorEffectiveness = settings->Armor.ArmorMult;

    // Normalize armor against a fixed 1000 AR cap.
    //
    // 0 AR    = 0.0
    // 500 AR  = 0.5
    // 1000 AR = 1.0
    // 1000+   = 1.0
    float armorRatio = std::clamp((totalArmor * armorEffectiveness) / kArmorCap, 0.0f, 1.0f);

    // ============================================================
    // Armor Weight
    // ============================================================
    //
    // Weight acts as a secondary multiplier rather than an
    // independent source of armor effectiveness.
    //
    // Weight is capped at 100 total worn armor weight.
    //
    // WeightMultiplier =
    //     1.0 + (CappedArmorWeight * WeightContribution)
    //
    // With WeightContribution = 0.0025:
    //
    // 0 weight   = 1.00x
    // 25 weight  = 1.0625x
    // 50 weight  = 1.125x
    // 75 weight  = 1.1875x
    // 100 weight = 1.25x
    // 100+       = 1.25x

    float totalArmorWeight = 0.0f;

    auto inventory = target->GetInventory();

    for (const auto& [item, entry] : inventory) {
        if (!item || !entry.second) {
            continue;
        }

        auto armor = item->As<RE::TESObjectARMO>();

        if (!armor || !entry.second->IsWorn()) {
            continue;
        }

        totalArmorWeight += armor->GetWeight();
    }

    // 100 weight is the maximum considered.
    totalArmorWeight = std::clamp(totalArmorWeight, 0.0f, kMaxArmorWeight);

    float weightContribution = settings->Armor.WeightContribution;

    float weightMultiplier = 1.0f + (totalArmorWeight * weightContribution);

    // Prevent invalid negative multipliers.
    weightMultiplier = (std::max)(0.0f, weightMultiplier);

    // ============================================================
    // Combine Armor Rating + Weight
    // ============================================================
    //
    // Armor Rating remains the primary source of mitigation.
    // Weight modifies the effectiveness of the existing armor.
    //
    // Example:
    //
    // 800 AR + 0 weight
    //     -> armorRatio * 1.00
    //
    // 800 AR + 100 weight
    //     -> armorRatio * 1.25

    float baseArmorFactor = std::clamp(armorRatio * weightMultiplier, 0.0f, 1.0f);

    // ============================================================
    // Hyperbolic Scaling
    // ============================================================

    float curveStrength = settings->Global.ArmorScalingCurve;

    float r1 = baseArmorFactor * curveStrength;

    float curvedArmor = r1 / (1.0f + r1);

    // ============================================================
    // Curve Normalization
    // ============================================================
    //
    // Normalize against the theoretical maximum curve value.
    // This preserves the 60% maximum reduction.

    float maxCurve = curveStrength / (1.0f + curveStrength);

    float normalizedCurve = maxCurve > 0.0f ? curvedArmor / maxCurve : 0.0f;

    normalizedCurve = std::clamp(normalizedCurve, 0.0f, 1.0f);

    // ============================================================
    // Final Armor Reduction
    // ============================================================

    float armorReduction = normalizedCurve * kMaxReduction;

    float armorMultiplier = 1.0f - armorReduction;

    float preArmorStagger = stagger;

    stagger *= armorMultiplier;

    // ============================================================
    // Debug
    // ============================================================

    if (settings->Debug.LogArmorCalcs) {
        logger::info(FMT_STRING("[Armor Poise] {}\n"
                                "  Armor Rating: {:.0f}\n"
                                "  Armor Effectiveness: {:.0f}%\n"
                                "  Armor Weight: {:.1f}\n"
                                "  Weight Bonus: +{:.1f}%\n"
                                "  Poise Reduction: {:.1f}%\n"
                                "  Poise Damage: {:.2f} -> {:.2f}"),
                     target->GetName(), totalArmor, armorEffectiveness * 100.0f, totalArmorWeight,
                     (weightMultiplier - 1.0f) * 100.0f, armorReduction * 100.0f, preArmorStagger, stagger);
    }

    return stagger;
}

float HitEventHandler::ApplyBlockingMultiplier(RE::HitData* hitData, RE::Actor* target, float stagger) {
    if (!hitData || !target || hitData->percentBlocked <= 0.0f) {
        return stagger;
    }

    auto settings = Settings::GetSingleton();

    float blockAmount = hitData->percentBlocked;

    // Power attacks use a separate blocking multiplier.
    bool isPowerAttack = hitData->flags.any(RE::HitData::Flag::kPowerAttack);

    if (isPowerAttack) {
        blockAmount *= settings->Blocking.PowerAttackBlockingMult;
    }

    float blockMult = 1.0f - (blockAmount * settings->Blocking.BlockingMult);

    blockMult = std::clamp(blockMult, 0.0f, 1.0f);

    if (settings->Debug.LogArmorCalcs) {
        logger::info(FMT_STRING("[Block Poise] {}\n"
                                "  Attack Blocked: {:.0f}%\n"
                                "  Block Effectiveness: {:.0f}%\n"
                                "  Poise Damage: {:.2f} -> {:.2f}"),
                     isPowerAttack ? "Power Attack" : "Normal Attack", hitData->percentBlocked * 100.0f,
                     blockAmount * 100.0f, stagger, stagger * blockMult);
    }

    return stagger * blockMult;
}

float HitEventHandler::RecalculateStagger(RE::Actor* target, RE::Actor* aggressor, RE::HitData* hitData) {
    auto settings = Settings::GetSingleton();

    float stagger = 0.0f;

    auto sourceRef = hitData->sourceRef.get().get();

    bool isCreature = aggressor && IsCreature(aggressor);

    // ==========================
    // Bash Attacks
    // ==========================
    if (hitData->skill == RE::ActorValue::kBlock) {
        stagger = CalculateBashStagger(aggressor, hitData);
    }

    // ==========================
    // Bow / Projectile Attacks
    // ==========================
    else if (auto projectile = sourceRef ? sourceRef->AsProjectile() : nullptr) {
        stagger = CalculateProjectileStagger(aggressor, projectile);
    }
    // ==========================
    // Weapon / Unarmed Attacks
    // ==========================
    else if (hitData->weapon && (!aggressor || !isCreature)) {
        // Shield strikes can carry a weapon pointer.
        if (hitData->skill == RE::ActorValue::kNone && IsShieldStrike(aggressor, hitData)) {
            stagger = GetShieldDamage(aggressor);
        } else {
            auto weapon = hitData->weapon->As<RE::TESObjectWEAP>();

            if (!weapon) {
                return 0.0f;
            }

            if (weapon->IsHandToHandMelee()) {
                if (!aggressor) {
                    return 0.0f;
                }

                stagger = GetUnarmedDamage(aggressor);
            } else {
                stagger = CalculateWeaponStagger(aggressor, weapon);
            }
        }
    }
    // ==========================
    // Creature Attacks
    // ==========================
    else if (isCreature) {
        float baseStagger = 0.0f;

        RE::TESRace* race = aggressor->GetRace();

        float attackMult = 1.0f;

        // ==========================
        // Base Creature Damage
        // ==========================

        float unarmedDamage = 0.0f;

        if (race) {
            unarmedDamage = race->data.unarmedDamage;
        }

        // Clamp raw unarmed damage before weight scaling
        unarmedDamage = std::clamp(unarmedDamage, settings->Global.MinPoise, settings->Global.MaxPoise);

        // Find attack-specific damage multiplier from ATKD
        if (hitData->attackData) {
            attackMult = hitData->attackData->data.damageMult;
        }

        // ==========================
        // Creature Weight Scaling
        // ==========================

        float creatureWeight = 1.0f;

        if (race) {
            auto it = settings->RaceWeightCache.find(race->GetFormEditorID());

            if (it != settings->RaceWeightCache.end()) {
                creatureWeight = it->second;
            }
        }
        // Normalize creature weight:
        // 0.5 = minimum (1.0x)
        // 4.0 = maximum (2.5x)
        float normalizedWeight = std::clamp((creatureWeight - 0.5f) / (4.0f - 0.5f), 0.0f, 1.0f);

        // Apply weight scaling curve
        float curvedWeight = std::pow(normalizedWeight, settings->Creature.ScalingCurve);

        // Convert normalized weight into damage multiplier
        float creatureMultiplier = std::lerp(1.0f, 2.5f, curvedWeight);

        // Apply creature weight to base unarmed damage
        baseStagger = unarmedDamage * creatureMultiplier;

        // Clamp weighted base stagger before attack multiplier
        baseStagger = std::clamp(baseStagger, settings->Global.MinPoise, settings->Global.MaxPoise);

        // Apply attack-specific multiplier AFTER the clamp
        baseStagger *= attackMult;

        // Apply global creature damage multiplier
        stagger = baseStagger * settings->Creature.DamageMultiplier;

        if (settings->Debug.LogWeaponCalcs) {
            logger::info(FMT_STRING("[Creature Poise] {}\n"
                                    "  Race: {}\n"
                                    "  Creature Base Damage: {:.0f}\n"
                                    "  Creature Weight: {:.2f}\n"
                                    "  Weight Multiplier: {:.2f}x\n"
                                    "  Attack Multiplier: {:.2f}x\n"
                                    "  Creature Damage Multiplier: {:.2f}x\n"
                                    "  Poise Damage: {:.2f}"),
                         aggressor->GetName(), race ? race->GetName() : "Unknown", unarmedDamage, creatureWeight,
                         creatureMultiplier, attackMult, settings->Creature.DamageMultiplier, stagger);
        }
    }

    // ==========================
    // No Skill / Physical Damage
    // ==========================
    else if (hitData->skill == RE::ActorValue::kNone) {
        if (aggressor) {
            stagger = GetUnarmedDamage(aggressor);
        }
    }
    // ==========================
    // Poise Mitigation Calcs
    // ==========================
    stagger = ApplyAttackMultiplier(hitData, stagger);

    stagger = ApplyArmorReduction(target, stagger);

    stagger = ApplyBlockingMultiplier(hitData, target, stagger);

    if (settings->Debug.LogStaggerCalcs) {
        logger::info(FMT_STRING("[Poise Result] {} -> {}\n"
                                "  Final Poise Damage: {:.2f}"),
                     aggressor ? aggressor->GetName() : "Environment", target ? target->GetName() : "Unknown", stagger);
    }
    return stagger;
}

void HitEventHandler::PreProcessHit(RE::Actor* target, RE::HitData* hitData) {
    if (!target || !hitData) {
        return;
    }
    // Disable vanilla stagger even if the target cannot receive poise damage.
    hitData->stagger = 0.0f;

    auto poiseAV = PoiseAV::GetSingleton();

    auto aggressor = hitData->aggressor ? hitData->aggressor.get().get() : nullptr;

    // Actor cannot receive poise damage
    if (!poiseAV->CanDamageActor(target)) {
        return;
    }

    auto poiseDamage = RecalculateStagger(target, aggressor, hitData);

    if (poiseDamage > 0.0f) {
        poiseAV->DamageAndCheckPoise(target, aggressor, poiseDamage, hitData);
    }

}

// API CALLS

// Character Sheet
float HitEventHandler::GetHandDamage(RE::Actor* a_actor, bool a_leftHand) {
    if (!a_actor) {
        return 0.0f;
    }

    auto* equippedObject = a_actor->GetEquippedObject(a_leftHand);

    // ============================================================
    // Two-Handed Weapon
    // ============================================================
    //
    // Two-handed weapons occupy both hand slots, so both left
    // and right hand API requests should return the same damage.
    //
    {
        auto* rightObject = a_actor->GetEquippedObject(false);

        if (auto* weapon = rightObject ? rightObject->As<RE::TESObjectWEAP>() : nullptr) {
            const bool isTwoHanded =
                weapon->IsTwoHandedSword() || weapon->IsTwoHandedAxe() || weapon->IsBow() || weapon->IsCrossbow();

            if (isTwoHanded) {
                if (weapon->IsHandToHandMelee()) {
                    return GetUnarmedDamage(a_actor);
                }

                // ====================================================
                // Bow / Crossbow
                // ====================================================
                if (weapon->IsBow() || weapon->IsCrossbow()) {
                    return CalculateProjectilePoiseTerms(
                        a_actor, weapon, a_actor->GetCurrentAmmo(), GetWeaponDamage(weapon)).stagger;
                }

                // ====================================================
                // Normal two-handed weapon
                // ====================================================
                return GetWeaponDamage(weapon);
            }
        }
    }

    // ============================================================
    // No Equipped Object
    // ============================================================
    if (!equippedObject) {
        return GetUnarmedDamage(a_actor);
    }

    // ============================================================
    // Weapon
    // ============================================================
    if (auto* weapon = equippedObject->As<RE::TESObjectWEAP>()) {
        if (weapon->IsHandToHandMelee()) {
            return GetUnarmedDamage(a_actor);
        }
        // ============================================================
        // Staff
        // ============================================================
        if (weapon->IsStaff()) {
            return GetStaffDamage(a_actor, weapon);
        }
        // ========================================================
        // Bow / Crossbow
        // ========================================================
        if (weapon->IsBow() || weapon->IsCrossbow()) {
            return CalculateProjectilePoiseTerms(
                a_actor, weapon, a_actor->GetCurrentAmmo(), GetWeaponDamage(weapon)).stagger;
        }

        return GetWeaponDamage(weapon);
    }

    // ============================================================
    // Armor / Shield
    // ============================================================
    if (auto* armor = equippedObject->As<RE::TESObjectARMO>()) {
        if (armor->IsShield()) {
            return GetShieldDamage(a_actor);
        }

        return 0.0f;
    }

    // ============================================================
    // Spell
    // ============================================================
    if (auto* spell = equippedObject->As<RE::SpellItem>()) {
        auto settings = Settings::GetSingleton();

        float totalDamage = 0.0f;

        for (const auto& effect : spell->effects) {
            if (!effect || !effect->baseEffect || !effect->baseEffect->IsDetrimental()) {
                continue;
            }

            const auto actorValue = effect->baseEffect->data.primaryAV;

            const float magnitude = effect->effectItem.magnitude;

            std::string avName{magic_enum::enum_name(actorValue)};

            if (avName.empty()) {
                continue;
            }

            // Remove k prefix
            // kHealth -> Health
            avName.erase(0, 1);

            const auto damageMultiplier = FindMagicPreviewDamageMultiplier(avName);

            if (!damageMultiplier) {
                continue;
            }

            float poiseDamage = *damageMultiplier * magnitude;

            if (poiseDamage <= 0.0f) {
                continue;
            }

            // ====================================================
            // Attacker perk modifiers
            // ====================================================

            float baseMult = 1.0f;

            PoiseAV::ApplyPerkEntryPoint(34, a_actor->As<RE::Character>(), a_actor->As<RE::Character>(), &baseMult);

            poiseDamage *= baseMult;

            // ====================================================
            // Attacker damage multiplier
            // ====================================================

            poiseDamage *= settings->GetDamageMultiplier(a_actor, a_actor);

            // ====================================================
            // Magic damage multiplier
            // ====================================================

            poiseDamage *= settings->Magic.DamageMult;

            // ====================================================
            // Magic scaling
            // ====================================================

            poiseDamage = ScaleMagicPreviewPoiseDamage(poiseDamage);

            totalDamage += poiseDamage;

            if (settings->Debug.LogMagicEffectCalcs) {
                logger::info(FMT_STRING("[Magic Poise] {}\n"
                                        "  Hand: {}\n"
                                        "  Spell: {}\n"
                                        "  Effect: {}\n"
                                        "  Magnitude: {:.1f}\n"
                                        "  Poise Damage: {:.2f}\n"
                                        "  Total Poise Damage: {:.2f}"),
                             a_actor->GetName(), a_leftHand ? "Left" : "Right", spell->GetName(), avName, magnitude,
                             poiseDamage, totalDamage);
            }
        }

        return std::clamp(totalDamage, 0.0f, 200.0f);
    }

    return 0.0f;
}

// For gear scaling / menu
float HitEventHandler::GetWeaponReferenceCap() const {
    const auto* settings = Settings::GetSingleton();

    return _maxWeapon ? _maxWeapon->GetAttackDamage() * settings->Global.EquipmentReferenceMultiplier : 0.0f;
}

float HitEventHandler::GetGauntletReferenceCap() const {
    const auto* settings = Settings::GetSingleton();

    return _maxGauntlet ? _maxGauntlet->GetArmorRating() * settings->Global.EquipmentReferenceMultiplier : 0.0f;
}

float HitEventHandler::GetShieldReferenceCap() const {
    const auto* settings = Settings::GetSingleton();

    return _maxShield ? _maxShield->GetArmorRating() * settings->Global.EquipmentReferenceMultiplier : 0.0f;
}
