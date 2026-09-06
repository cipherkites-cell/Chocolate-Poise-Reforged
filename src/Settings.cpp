#include "Settings.h"

#include <fstream>

#include "PoiseAVHUD.h"
#undef min
#undef max
#include <cstdio>
#include <limits>

float Settings::GetDamageMultiplier(RE::Actor* a_aggressor, RE::Actor* a_target) {
    if (a_aggressor && (a_aggressor->IsPlayerRef() || a_aggressor->IsPlayerTeammate())) {
        switch (static_cast<RE::DIFFICULTY>(RE::PlayerCharacter::GetSingleton()->GetGameStatsData().difficulty)) {
            case RE::DIFFICULTY::kNovice:
                return fDiffMultHPByPCVE;
            case RE::DIFFICULTY::kApprentice:
                return fDiffMultHPByPCE;
            case RE::DIFFICULTY::kAdept:
                return fDiffMultHPByPCN;
            case RE::DIFFICULTY::kExpert:
                return fDiffMultHPByPCH;
            case RE::DIFFICULTY::kMaster:
                return fDiffMultHPByPCVH;
            case RE::DIFFICULTY::kLegendary:
                return fDiffMultHPByPCL;
        }
    } else if (a_target && (a_target->IsPlayerRef() || a_target->IsPlayerTeammate())) {
        switch (static_cast<RE::DIFFICULTY>(RE::PlayerCharacter::GetSingleton()->GetGameStatsData().difficulty)) {
            case RE::DIFFICULTY::kNovice:
                return fDiffMultHPToPCVE;
            case RE::DIFFICULTY::kApprentice:
                return fDiffMultHPToPCE;
            case RE::DIFFICULTY::kAdept:
                return fDiffMultHPToPCN;
            case RE::DIFFICULTY::kExpert:
                return fDiffMultHPToPCH;
            case RE::DIFFICULTY::kMaster:
                return fDiffMultHPToPCVH;
            case RE::DIFFICULTY::kLegendary:
                return fDiffMultHPToPCL;
        }
    }
    return 1.0f;
}

void Settings::LoadGameSettings() {
    auto gameSettingCollection = RE::GameSettingCollection::GetSingleton();
    if (!gameSettingCollection) return;

    auto getSettingFloat = [gameSettingCollection](const char* a_name) {
        auto setting = gameSettingCollection->GetSetting(a_name);
        return setting ? setting->GetFloat() : 1.0f;
    };

    fDiffMultHPByPCVE = getSettingFloat("fDiffMultHPByPCVE");
    fDiffMultHPByPCE = getSettingFloat("fDiffMultHPByPCE");
    fDiffMultHPByPCN = getSettingFloat("fDiffMultHPByPCN");
    fDiffMultHPByPCH = getSettingFloat("fDiffMultHPByPCH");
    fDiffMultHPByPCVH = getSettingFloat("fDiffMultHPByPCVH");
    fDiffMultHPByPCL = getSettingFloat("fDiffMultHPByPCL");

    fDiffMultHPToPCVE = getSettingFloat("fDiffMultHPToPCVE");
    fDiffMultHPToPCE = getSettingFloat("fDiffMultHPToPCE");
    fDiffMultHPToPCN = getSettingFloat("fDiffMultHPToPCN");
    fDiffMultHPToPCH = getSettingFloat("fDiffMultHPToPCH");
    fDiffMultHPToPCVH = getSettingFloat("fDiffMultHPToPCVH");
    fDiffMultHPToPCL = getSettingFloat("fDiffMultHPToPCL");
}

void Settings::LoadINI(const wchar_t* a_path) {
    CSimpleIniA ini;
    ini.SetUnicode();

    if (ini.LoadFile(a_path) < 0) {
        logger::error(FMT_STRING("Failed to load INI file at path: {}"), SKSE::stl::utf16_to_utf8(a_path).value_or(""));
        return;
    }

    auto getFloatVal = [&](const char* primarySec, const char* primaryKey, const char* altSec, const char* altKey,
                           float defaultVal) -> float {
        if (ini.GetValue(primarySec, primaryKey)) {
            return static_cast<float>(ini.GetDoubleValue(primarySec, primaryKey, defaultVal));
        }
        if (ini.GetValue(altSec, altKey)) {
            return static_cast<float>(ini.GetDoubleValue(altSec, altKey, defaultVal));
        }
        return defaultVal;
    };

    auto getBoolVal = [&](const char* primarySec, const char* primaryKey, const char* altSec, const char* altKey,
                          bool defaultVal) -> bool {
        if (ini.GetValue(primarySec, primaryKey)) {
            return ini.GetBoolValue(primarySec, primaryKey, defaultVal);
        }
        if (ini.GetValue(altSec, altKey)) {
            return ini.GetBoolValue(altSec, altKey, defaultVal);
        }
        return defaultVal;
    };

    // Modes
    Modes.StaggerMode = static_cast<int>(ini.GetLongValue("Modes", "StaggerMode", Modes.StaggerMode));

    // Poise Health
    Health.BaseHealth = getFloatVal("Health", "BaseHealth", "Health Settings", "Base Health", Health.BaseHealth);
    Health.MassMult = getFloatVal("Health", "MassMult", "Health Settings", "Mass Mult", Health.MassMult);
    Health.RegenRate = getFloatVal("Health", "RegenRate", "Health Settings", "Regen Rate", Health.RegenRate);
    Health.RegenDelay = getFloatVal("Health", "RegenDelay", "Health Settings", "Regen Delay", Health.RegenDelay);

    // Armor Calculations
    Armor.ArmorMult = getFloatVal("Armor", "ArmorMult", "Armor Settings", "Armor Mult", Armor.ArmorMult);
    Armor.WeightContribution = getFloatVal("Armor", "WeightContribution", "Armor Settings", "Armor Weight Contribution",
                                           Armor.WeightContribution);

    // Weapon Damage
    Weapon.MeleeMult = getFloatVal("Weapon", "MeleeMult", "Damage Settings", "Melee Mult", Weapon.MeleeMult);
    Weapon.DamageContribution = getFloatVal("Weapon", "DamageContribution", "Damage Settings", "Damage Contribution",
                                            Weapon.DamageContribution);
    Weapon.WeightContribution = getFloatVal("Weapon", "WeightContribution", "General Damage Settings",
                                            "Weight Contribution", Weapon.WeightContribution);
    Weapon.BowDrawSpeedMult =
        getFloatVal("Weapon", "BowDrawSpeedMult", "Damage Settings", "Bow Draw Speed Mult", Weapon.BowDrawSpeedMult);
    Weapon.ArrowDamageMult =
        getFloatVal("Weapon", "ArrowDamageMult", "Damage Settings", "Arrow Damage Mult", Weapon.ArrowDamageMult);
    Weapon.CrossbowMult =
        getFloatVal("Weapon", "CrossbowMult", "Damage Settings", "Crossbow Mult", Weapon.CrossbowMult);
    Weapon.BowDamageMult =
        getFloatVal("Weapon", "BowDamageMult", "Damage Settings", "Bow Damage Mult", Weapon.BowDamageMult);

    // Unarmed Damage
    Unarmed.ArmorContribution = getFloatVal("Unarmed", "ArmorContribution", "Unarmed Damage Settings",
                                            "Armor Contribution", Unarmed.ArmorContribution);

    Unarmed.WeightContribution = getFloatVal("Unarmed", "WeightContribution", "Unarmed Damage Settings",
                                             "Weight Contribution", Unarmed.WeightContribution);

    Unarmed.SkillContribution = getFloatVal("Unarmed", "SkillContribution", "Unarmed Damage Settings",
                                            "Skill Contribution", Unarmed.SkillContribution);

    Unarmed.HeavyGauntletContribution = getFloatVal("Unarmed", "HeavyGauntletContribution", "Unarmed Damage Settings",
                                                    "Heavy Gauntlet Contribution", Unarmed.HeavyGauntletContribution);

    Unarmed.LightGauntletContribution = getFloatVal("Unarmed", "LightGauntletContribution", "Unarmed Damage Settings",
                                                    "Light Gauntlet Contribution", Unarmed.LightGauntletContribution);

    Unarmed.SkillType = static_cast<int>(ini.GetLongValue("Unarmed", "SkillType", Unarmed.SkillType));

    // Creature Damage
    Creature.DamageMultiplier = getFloatVal("Creature", "DamageMultiplier", "Damage Settings",
                                            "Creature Damage Multiplier", Creature.DamageMultiplier);

    Creature.ScalingCurve =
        getFloatVal("Creature", "ScalingCurve", "Damage Settings", "Creature Scaling Curve", Creature.ScalingCurve);

    // Bash / Blocking
    Blocking.BashMult = getFloatVal("Blocking", "BashMult", "Damage Settings", "Bash Mult", Blocking.BashMult);
    Blocking.PowerBashMult =
        getFloatVal("Blocking", "PowerBashMult", "Damage Settings", "Power Bash Mult", Blocking.PowerBashMult);
    Blocking.BlockingMult = getFloatVal("Blocking", "BlockingMult", "General Damage Settings", "Blocking Multiplier",
                                        Blocking.BlockingMult);
    Blocking.PowerAttackBlockingMult =
        getFloatVal("Blocking", "PowerAttackBlockingMult", "General Damage Settings",
                    "Power Attack Blocking Multiplier", Blocking.PowerAttackBlockingMult);

    // Shield Damage
    Shield.ArmorContribution =
        getFloatVal("Shield", "ArmorContribution", "Shield Settings", "Armor Contribution", Shield.ArmorContribution);

    Shield.WeightContribution = getFloatVal("Shield", "WeightContribution", "Shield Settings", "Weight Contribution",
                                            Shield.WeightContribution);

    // Attack Modifiers
    Attack.NormalAttackMult =
        getFloatVal("Attack", "NormalAttackMult", "Damage Settings", "Normal Attack Mult", Attack.NormalAttackMult);
    Attack.PowerAttackMult =
        getFloatVal("Attack", "PowerAttackMult", "Damage Settings", "Power Attack Mult", Attack.PowerAttackMult);
    Attack.AttackOfOpportunityMult = getFloatVal("Attack", "AttackOfOpportunityMult", "Damage",
                                                 "AttackOfOpportunityMult", Attack.AttackOfOpportunityMult);

    // Magic Damage
    Magic.ResistanceMult = getFloatVal("Magic", "ResistanceMult", "General Damage Settings",
                                       "Magic Resistance Multiplier", Magic.ResistanceMult);

    Magic.DamageMult =
        getFloatVal("Magic", "DamageMult", "General Damage Settings", "Magic Damage Multiplier", Magic.DamageMult);

    // NPC / Player Multipliers
    Global.ToPCMult =
        getFloatVal("Global", "ToPCMult", "General Damage Settings", "Player Multiplier", Global.ToPCMult);
    Global.ToNPCMult =
        getFloatVal("Global", "ToNPCMult", "General Damage Settings", "NPC Multiplier", Global.ToNPCMult);
    Global.DifficultyScaling = getFloatVal("Global", "DifficultyScaling", "General Damage Settings",
                                           "Difficulty Scaling", Global.DifficultyScaling);
    Global.WeaponScalingCurve = getFloatVal("Global", "WeaponScalingCurve", "General Damage Settings",
                                            "Weapon Scaling Curve", Global.WeaponScalingCurve);
    Global.ArmorScalingCurve = getFloatVal("Global", "ArmorScalingCurve", "General Damage Settings",
                                           "Armor Scaling Curve", Global.ArmorScalingCurve);
    Global.EquipmentReferenceMultiplier =
        getFloatVal("Global", "EquipmentReferenceMultiplier", "General Damage Settings",
                    "Equipment Reference Multiplier", Global.EquipmentReferenceMultiplier);
    Global.LevelDifferenceMult = getFloatVal("Global", "LevelDifferenceMult", "General Damage Settings",
                                             "Level Difference Mult", Global.LevelDifferenceMult);

    // Impact Thresholds
    Impact.Normal = getFloatVal("Impact Thresholds", "Normal", "Impact Thresholds", "Normal Impact", Impact.Normal);
    Impact.Large = getFloatVal("Impact Thresholds", "Large", "Impact Thresholds", "Large Impact", Impact.Large);
    Impact.Massive = getFloatVal("Impact Thresholds", "Massive", "Impact Thresholds", "Massive Impact", Impact.Massive);

    // TrueHUD Integration
    TrueHUD.SpecialBar =
        getBoolVal("TrueHUD", "SpecialBar", "True HUD integration", "TrueHUD special bar usage", TrueHUD.SpecialBar);

    TrueHUD.IgnoreValhallaCombat = getBoolVal("TrueHUD", "IgnoreValhallaCombat", "True HUD integration",
                                              "Ignore Valhalla Combat", TrueHUD.IgnoreValhallaCombat);

    if (GetModuleHandleA("valhallaCombat.dll") && !TrueHUD.IgnoreValhallaCombat) {
        TrueHUD.SpecialBar = false;
    }

    if (auto normalColor = ini.GetValue("TrueHUD", "SpecialBarNormalColor", nullptr)) {
        TrueHUD.SpecialBarNormalColor = std::stoul(normalColor, nullptr, 16);
    }
    if (auto depletedColor = ini.GetValue("TrueHUD", "SpecialBarDepletedColor", nullptr)) {
        TrueHUD.SpecialBarDepletedColor = std::stoul(depletedColor, nullptr, 16);
    }

    // Debug
    Debug.LogWeaponCalcs = ini.GetBoolValue("Debug", "LogWeaponCalcs", Debug.LogWeaponCalcs);
    Debug.LogUnarmedCalcs = ini.GetBoolValue("Debug", "LogUnarmedCalcs", Debug.LogUnarmedCalcs);
    Debug.LogArmorCalcs = ini.GetBoolValue("Debug", "LogArmorCalcs", Debug.LogArmorCalcs);
    Debug.LogMagicEffectCalcs = ini.GetBoolValue("Debug", "LogMagicEffectCalcs", Debug.LogMagicEffectCalcs);
    Debug.LogStaggerCalcs = ini.GetBoolValue("Debug", "LogStaggerCalcs", Debug.LogStaggerCalcs);
    Debug.LogActorCalcs = ini.GetBoolValue("Debug", "LogActorCalcs", Debug.LogActorCalcs);
    Debug.LogPerkCalcs = ini.GetBoolValue("Debug", "LogPerkCalcs", Debug.LogPerkCalcs);

    // Logging
    logger::info(FMT_STRING("INI Loaded Successfully:"));
    logger::info(FMT_STRING("  [Modes] StaggerMode={}"), Modes.StaggerMode);
    logger::info(FMT_STRING("  [Health] BaseHealth={} MassMult={} RegenRate={} RegenDelay={}"), Health.BaseHealth,
                 Health.MassMult, Health.RegenRate, Health.RegenDelay);
    logger::info(FMT_STRING("  [Armor] ArmorMult={} WeightContribution={}"), Armor.ArmorMult, Armor.WeightContribution);
    logger::info(FMT_STRING("  [Weapon] MeleeMult={} DamageContribution={} "
                            "WeightContribution={} BowDamageMult={} "
                            "BowDrawSpeedMult={} ArrowDamageMult={} CrossbowMult={}"),
                 Weapon.MeleeMult, Weapon.DamageContribution, Weapon.WeightContribution, Weapon.BowDamageMult,
                 Weapon.BowDrawSpeedMult, Weapon.ArrowDamageMult, Weapon.CrossbowMult);
    logger::info(FMT_STRING("  [Unarmed] ArmorContribution={} WeightContribution={} "
                            "SkillContribution={} HeavyGauntletContribution={} "
                            "LightGauntletContribution={} SkillType={}"),
                 Unarmed.ArmorContribution, Unarmed.WeightContribution, Unarmed.SkillContribution,
                 Unarmed.HeavyGauntletContribution, Unarmed.LightGauntletContribution, Unarmed.SkillType);

    logger::info(FMT_STRING("  [Creature] DamageMultiplier={} ScalingCurve={}"), Creature.DamageMultiplier,
                 Creature.ScalingCurve);

    logger::info(FMT_STRING("  [Blocking] BashMult={} PowerBashMult={} BlockingMult={} PowerAttackBlockingMult={}"),
                 Blocking.BashMult, Blocking.PowerBashMult, Blocking.BlockingMult, Blocking.PowerAttackBlockingMult);

    logger::info(FMT_STRING("  [Shield] ArmorContribution={} WeightContribution={}"), Shield.ArmorContribution,
                 Shield.WeightContribution);

    logger::info(FMT_STRING("  [Attack] NormalAttackMult={} PowerAttackMult={} AttackOfOpportunityMult={}"),
                 Attack.NormalAttackMult, Attack.PowerAttackMult, Attack.AttackOfOpportunityMult);

    logger::info(FMT_STRING("  [Magic] ResistanceMult={}"), Magic.ResistanceMult);

    logger::info(FMT_STRING("  [Magic] DamageMult={}"), Magic.DamageMult);

    logger::info(FMT_STRING("  [Global] ToPCMult={} ToNPCMult={} DifficultyScaling={} WeaponScalingCurve={} "
                            "ArmorScalingCurve={} EquipmentReferenceMultiplier={} LevelDifferenceMult={}"),
                 Global.ToPCMult, Global.ToNPCMult, Global.DifficultyScaling, Global.WeaponScalingCurve,
                 Global.ArmorScalingCurve, Global.EquipmentReferenceMultiplier, Global.LevelDifferenceMult);
    logger::info(FMT_STRING("  [Impact] Normal={} Large={} Massive={}"), Impact.Normal, Impact.Large, Impact.Massive);
    logger::info(FMT_STRING("  [TrueHUD] SpecialBar={} (IgnoreValhalla={})"), TrueHUD.SpecialBar,
                 TrueHUD.IgnoreValhallaCombat);
    logger::info(FMT_STRING("  [TrueHUD Colors] Normal=0x{:X} Depleted=0x{:X}"), TrueHUD.SpecialBarNormalColor,
                 TrueHUD.SpecialBarDepletedColor);
    logger::info(FMT_STRING("  [Debug] Weapon={} Unarmed={} Armor={} MagicEffects={} Stagger={} Perks={} Actors={}"),
                 Debug.LogWeaponCalcs, Debug.LogUnarmedCalcs, Debug.LogArmorCalcs, Debug.LogMagicEffectCalcs,
                 Debug.LogStaggerCalcs, Debug.LogPerkCalcs, Debug.LogActorCalcs);
}

void Settings::LoadJSON(const wchar_t* a_path) {
    std::ifstream i(a_path);

    if (i.is_open()) {
        try {
            i >> JSONSettings;

            RaceWeightCache.clear();

            MinRaceWeight = std::numeric_limits<float>::max();
            MaxRaceWeight = std::numeric_limits<float>::lowest();

            if (JSONSettings.contains("Races")) {
                for (auto& [raceID, value] : JSONSettings["Races"].items()) {
                    float weight = static_cast<float>(value);

                    RaceWeightCache[raceID] = weight;

                    MinRaceWeight = std::min(MinRaceWeight, weight);
                    MaxRaceWeight = std::max(MaxRaceWeight, weight);
                }
            }

            logger::info(FMT_STRING("JSON Loaded Successfully:"));
            logger::info(FMT_STRING("  [Races] Loaded {} race weights"), RaceWeightCache.size());

            for (const auto& [raceID, weight] : RaceWeightCache) {
                logger::info(FMT_STRING("    {} = {}"), raceID, weight);
            }

        } catch (const std::exception& e) {
            logger::error(FMT_STRING("Failed to parse JSON file at {}: {}"),
                          SKSE::stl::utf16_to_utf8(a_path).value_or(""), e.what());
        }
    }
}

void Settings::LoadSettings() {
    LoadGameSettings();
    LoadINI(L"Data/SKSE/Plugins/ChocolatePoise.ini");
    LoadJSON(L"Data/SKSE/Plugins/ChocolatePoise.json");

    if (PoiseAVHUD::trueHUDInterface) {
        if (PoiseAVHUD::trueHUDInterface->RequestSpecialResourceBarsControl(SKSE::GetPluginHandle()) ==
            TRUEHUD_API::APIResult::OK) {
            if (TrueHUD.SpecialBar)
                PoiseAVHUD::trueHUDInterface->RegisterSpecialResourceFunctions(
                    SKSE::GetPluginHandle(), PoiseAVHUD::GetCurrentSpecial, PoiseAVHUD::GetMaxSpecial, true);
            else
                PoiseAVHUD::trueHUDInterface->ReleaseSpecialResourceBarControl(SKSE::GetPluginHandle());
        }
    }
}

void Settings::Save() {
    constexpr const wchar_t* kConfigPath = L"Data/SKSE/Plugins/ChocolatePoise.ini";

    CSimpleIniA ini;
    ini.SetUnicode();

    // Preserve the existing INI, including comments and unknown settings.
    ini.LoadFile(kConfigPath);

    auto writeFloat = [&](const char* section, const char* key, float value) {
        ini.SetDoubleValue(section, key, static_cast<double>(value));
    };

    auto writeBool = [&](const char* section, const char* key, bool value) { ini.SetBoolValue(section, key, value); };

    auto writeInt = [&](const char* section, const char* key, int value) { ini.SetLongValue(section, key, value); };

    // Modes
    writeInt("Modes", "StaggerMode", Modes.StaggerMode);

    // Health
    writeFloat("Health", "BaseHealth", Health.BaseHealth);
    writeFloat("Health", "MassMult", Health.MassMult);
    writeFloat("Health", "RegenRate", Health.RegenRate);
    writeFloat("Health", "RegenDelay", Health.RegenDelay);

    // Armor
    writeFloat("Armor", "ArmorMult", Armor.ArmorMult);
    writeFloat("Armor", "WeightContribution", Armor.WeightContribution);

    // Weapon
    writeFloat("Weapon", "MeleeMult", Weapon.MeleeMult);
    writeFloat("Weapon", "DamageContribution", Weapon.DamageContribution);
    writeFloat("Weapon", "WeightContribution", Weapon.WeightContribution);
    writeFloat("Weapon", "BowDrawSpeedMult", Weapon.BowDrawSpeedMult);
    writeFloat("Weapon", "ArrowDamageMult", Weapon.ArrowDamageMult);
    writeFloat("Weapon", "CrossbowMult", Weapon.CrossbowMult);
    writeFloat("Weapon", "BowDamageMult", Weapon.BowDamageMult);

    // Unarmed
    writeFloat("Unarmed", "ArmorContribution", Unarmed.ArmorContribution);
    writeFloat("Unarmed", "WeightContribution", Unarmed.WeightContribution);
    writeFloat("Unarmed", "SkillContribution", Unarmed.SkillContribution);
    writeFloat("Unarmed", "HeavyGauntletContribution", Unarmed.HeavyGauntletContribution);
    writeFloat("Unarmed", "LightGauntletContribution", Unarmed.LightGauntletContribution);
    writeInt("Unarmed", "SkillType", Unarmed.SkillType);

    // Creature
    writeFloat("Creature", "DamageMultiplier", Creature.DamageMultiplier);
    writeFloat("Creature", "ScalingCurve", Creature.ScalingCurve);

    // Blocking
    writeFloat("Blocking", "BashMult", Blocking.BashMult);
    writeFloat("Blocking", "PowerBashMult", Blocking.PowerBashMult);
    writeFloat("Blocking", "BlockingMult", Blocking.BlockingMult);
    writeFloat("Blocking", "PowerAttackBlockingMult", Blocking.PowerAttackBlockingMult);

    // Shield
    writeFloat("Shield", "ArmorContribution", Shield.ArmorContribution);
    writeFloat("Shield", "WeightContribution", Shield.WeightContribution);

    // Attack
    writeFloat("Attack", "NormalAttackMult", Attack.NormalAttackMult);
    writeFloat("Attack", "PowerAttackMult", Attack.PowerAttackMult);
    writeFloat("Attack", "AttackOfOpportunityMult", Attack.AttackOfOpportunityMult);

    // Magic
    writeFloat("Magic", "ResistanceMult", Magic.ResistanceMult);
    writeFloat("Magic", "DamageMult", Magic.DamageMult);

    // Global
    writeFloat("Global", "ToPCMult", Global.ToPCMult);
    writeFloat("Global", "ToNPCMult", Global.ToNPCMult);
    writeFloat("Global", "DifficultyScaling", Global.DifficultyScaling);
    writeFloat("Global", "WeaponScalingCurve", Global.WeaponScalingCurve);
    writeFloat("Global", "ArmorScalingCurve", Global.ArmorScalingCurve);
    writeFloat("Global", "EquipmentReferenceMultiplier", Global.EquipmentReferenceMultiplier);
    writeFloat("Global", "LevelDifferenceMult", Global.LevelDifferenceMult);

    // Impact
    writeFloat("Impact Thresholds", "Normal", Impact.Normal);
    writeFloat("Impact Thresholds", "Large", Impact.Large);
    writeFloat("Impact Thresholds", "Massive", Impact.Massive);

    // TrueHUD
    writeBool("TrueHUD", "SpecialBar", TrueHUD.SpecialBar);
    writeBool("TrueHUD", "IgnoreValhallaCombat", TrueHUD.IgnoreValhallaCombat);

    {
        char buffer[32]{};
        std::snprintf(buffer, sizeof(buffer), "%06X", TrueHUD.SpecialBarNormalColor);

        ini.SetValue("TrueHUD", "SpecialBarNormalColor", buffer);
    }

    {
        char buffer[32]{};
        std::snprintf(buffer, sizeof(buffer), "%06X", TrueHUD.SpecialBarDepletedColor);

        ini.SetValue("TrueHUD", "SpecialBarDepletedColor", buffer);
    }

    // Debug
    writeBool("Debug", "LogWeaponCalcs", Debug.LogWeaponCalcs);
    writeBool("Debug", "LogUnarmedCalcs", Debug.LogUnarmedCalcs);
    writeBool("Debug", "LogArmorCalcs", Debug.LogArmorCalcs);
    writeBool("Debug", "LogMagicEffectCalcs", Debug.LogMagicEffectCalcs);
    writeBool("Debug", "LogStaggerCalcs", Debug.LogStaggerCalcs);
    writeBool("Debug", "LogActorCalcs", Debug.LogActorCalcs);
    writeBool("Debug", "LogPerkCalcs", Debug.LogPerkCalcs);

    if (ini.SaveFile(kConfigPath) < 0) {
        logger::error("Failed to save ChocolatePoise.ini");
        return;
    }

    logger::info("ChocolatePoise.ini saved successfully");
}

void Settings::ResetToDefaults() {
    Modes = {};
    Health = {};
    Armor = {};
    Weapon = {};
    Unarmed = {};
    Creature = {};
    Blocking = {};
    Shield = {};
    Attack = {};
    Magic = {};
    Global = {};
    Impact = {};
    TrueHUD = {};
    Debug = {};

    logger::info("Chocolate Poise settings reset to defaults");
}