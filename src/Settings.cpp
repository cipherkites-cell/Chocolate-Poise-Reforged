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



    auto getFloat = [&](const char* section, const char* key, float defaultVal) -> float {

        return static_cast<float>(ini.GetDoubleValue(section, key, defaultVal));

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
    Modes.PlayerStaggerMode =
        static_cast<int>(ini.GetLongValue("Modes", "PlayerStaggerMode", Modes.PlayerStaggerMode));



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



    // Weapon Type Multipliers

    WeaponTypes.Dagger = getFloat("Weapon Types", "Dagger", WeaponTypes.Dagger);

    WeaponTypes.Sword = getFloat("Weapon Types", "Sword", WeaponTypes.Sword);

    WeaponTypes.Greatsword = getFloat("Weapon Types", "Greatsword", WeaponTypes.Greatsword);

    WeaponTypes.WarAxe = getFloat("Weapon Types", "WarAxe", WeaponTypes.WarAxe);

    WeaponTypes.Battleaxe = getFloat("Weapon Types", "Battleaxe", WeaponTypes.Battleaxe);

    WeaponTypes.Mace = getFloat("Weapon Types", "Mace", WeaponTypes.Mace);

    WeaponTypes.Warhammer = getFloat("Weapon Types", "Warhammer", WeaponTypes.Warhammer);

    WeaponTypes.Bow = getFloat("Weapon Types", "Bow", WeaponTypes.Bow);

    WeaponTypes.Crossbow = getFloat("Weapon Types", "Crossbow", WeaponTypes.Crossbow);

    WeaponTypes.Claw = getFloat("Weapon Types", "Claw", WeaponTypes.Claw);

    WeaponTypes.Halberd = getFloat("Weapon Types", "Halberd", WeaponTypes.Halberd);

    WeaponTypes.Katana = getFloat("Weapon Types", "Katana", WeaponTypes.Katana);

    WeaponTypes.Pike = getFloat("Weapon Types", "Pike", WeaponTypes.Pike);

    WeaponTypes.Spear = getFloat("Weapon Types", "Spear", WeaponTypes.Spear);

    WeaponTypes.QtrStaff = getFloat("Weapon Types", "QtrStaff", WeaponTypes.QtrStaff);

    WeaponTypes.Rapier = getFloat("Weapon Types", "Rapier", WeaponTypes.Rapier);

    WeaponTypes.Javelin = getFloat("Weapon Types", "Javelin", WeaponTypes.Javelin);

    WeaponTypes.Lance = getFloat("Weapon Types", "Lance", WeaponTypes.Lance);

    WeaponTypes.LightGreatSword = getFloat("Weapon Types", "LightGreatSword", WeaponTypes.LightGreatSword);

    WeaponTypes.Claymore = getFloat("Weapon Types", "Claymore", WeaponTypes.Claymore);

    WeaponTypes.Whip = getFloat("Weapon Types", "Whip", WeaponTypes.Whip);

    WeaponTypes.Shield = getFloat("Weapon Types", "Shield", WeaponTypes.Shield);

    WeaponTypes.Misc = getFloat("Weapon Types", "Misc", WeaponTypes.Misc);



    // Unarmed Damage

    Unarmed.DamageMultiplier = getFloatVal("Unarmed", "DamageMultiplier", "Unarmed Damage Settings",

                                           "Damage Multiplier", Unarmed.DamageMultiplier);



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



    Creature.StaggerDamageMassThreshold =

        getFloatVal("Creature", "StaggerDamageMassThreshold", "Creature Damage", "Stagger Damage Mass Threshold",

                    Creature.StaggerDamageMassThreshold);



    Creature.StaggerDamagePerMass = getFloatVal("Creature", "StaggerDamagePerMass", "Creature Damage",

                                                "Stagger Damage Per Mass", Creature.StaggerDamagePerMass);



    Creature.StaggerDamageCap =

        getFloatVal("Creature", "StaggerDamageCap", "Creature Damage", "Stagger Damage Cap", Creature.StaggerDamageCap);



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

        getFloatVal("Attack", "PowerAttackMult", "Damage Settings", "Power Attack Mult", 1.0f);

    Attack.AttackOfOpportunityMult = getFloatVal("Attack", "AttackOfOpportunityMult", "Damage",

                                                 "AttackOfOpportunityMult", Attack.AttackOfOpportunityMult);



    // Magic Damage

    Magic.ResistanceMult = getFloatVal("Magic", "ResistanceMult", "General Damage Settings",

                                       "Magic Resistance Multiplier", Magic.ResistanceMult);



    Magic.DamageMult =

        getFloatVal("Magic", "DamageMult", "General Damage Settings", "Magic Damage Multiplier", Magic.DamageMult);

    Magic.SmallHitDamageMult = getFloat("Magic", "SmallHitDamageMult", Magic.SmallHitDamageMult);

    Magic.UseNativeDamage = ini.GetBoolValue("Magic", "UseNativeDamage", Magic.UseNativeDamage);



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

    // min / max poise damage

    Global.MinPoise = getFloatVal("Global", "MinPoise", "General Damage Settings", "Minimum Poise", Global.MinPoise);



    Global.MaxPoise = getFloatVal("Global", "MaxPoise", "General Damage Settings", "Maximum Poise", Global.MaxPoise);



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

    if (auto normalImpactColor = ini.GetValue("TrueHUD", "PoiseBreakNormalColor", nullptr)) {

        TrueHUD.PoiseBreakNormalColor = std::stoul(normalImpactColor, nullptr, 16);

    }



    if (auto largeImpactColor = ini.GetValue("TrueHUD", "PoiseBreakLargeColor", nullptr)) {

        TrueHUD.PoiseBreakLargeColor = std::stoul(largeImpactColor, nullptr, 16);

    }



    if (auto massiveImpactColor = ini.GetValue("TrueHUD", "PoiseBreakMassiveColor", nullptr)) {

        TrueHUD.PoiseBreakMassiveColor = std::stoul(massiveImpactColor, nullptr, 16);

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

    logger::info(FMT_STRING("  [Modes] StaggerMode={} PlayerStaggerMode={}"), Modes.StaggerMode,
                 Modes.PlayerStaggerMode);

    logger::info(FMT_STRING("  [Health] BaseHealth={} MassMult={} RegenRate={} RegenDelay={}"), Health.BaseHealth,

                 Health.MassMult, Health.RegenRate, Health.RegenDelay);

    logger::info(FMT_STRING("  [Armor] ArmorMult={} WeightContribution={}"), Armor.ArmorMult, Armor.WeightContribution);

    logger::info(FMT_STRING("  [Weapon] MeleeMult={} DamageContribution={} "

                            "WeightContribution={} BowDamageMult={} "

                            "BowDrawSpeedMult={} ArrowDamageMult={} CrossbowMult={}"),

                 Weapon.MeleeMult, Weapon.DamageContribution, Weapon.WeightContribution, Weapon.BowDamageMult,

                 Weapon.BowDrawSpeedMult, Weapon.ArrowDamageMult, Weapon.CrossbowMult);

    logger::info(FMT_STRING("  [Unarmed] DamageMultiplier={} ArmorContribution={} "

                            "WeightContribution={} SkillContribution={} "

                            "HeavyGauntletContribution={} LightGauntletContribution={} SkillType={}"),

                 Unarmed.DamageMultiplier, Unarmed.ArmorContribution, Unarmed.WeightContribution,

                 Unarmed.SkillContribution, Unarmed.HeavyGauntletContribution, Unarmed.LightGauntletContribution,

                 Unarmed.SkillType);



    logger::info(FMT_STRING("  [Creature] DamageMultiplier={} ScalingCurve={} "

                            "StaggerDamageMassThreshold={} StaggerDamagePerMass={} StaggerDamageCap={}"),

                 Creature.DamageMultiplier, Creature.ScalingCurve, Creature.StaggerDamageMassThreshold,

                 Creature.StaggerDamagePerMass, Creature.StaggerDamageCap);



    logger::info(FMT_STRING("  [Blocking] BashMult={} PowerBashMult={} BlockingMult={} PowerAttackBlockingMult={}"),

                 Blocking.BashMult, Blocking.PowerBashMult, Blocking.BlockingMult, Blocking.PowerAttackBlockingMult);



    logger::info(FMT_STRING("  [Shield] ArmorContribution={} WeightContribution={}"), Shield.ArmorContribution,

                 Shield.WeightContribution);



    logger::info(FMT_STRING("  [Attack] NormalAttackMult={} PowerAttackMult={} AttackOfOpportunityMult={}"),

                 Attack.NormalAttackMult, Attack.PowerAttackMult, Attack.AttackOfOpportunityMult);



    logger::info(FMT_STRING("  [Magic] ResistanceMult={}"), Magic.ResistanceMult);



    logger::info(FMT_STRING("  [Magic] DamageMult={} SmallHitDamageMult={} UseNativeDamage={} (experimental)"),

                 Magic.DamageMult, Magic.SmallHitDamageMult, Magic.UseNativeDamage);



    logger::info(FMT_STRING("  [Global] ToPCMult={} ToNPCMult={} DifficultyScaling={} WeaponScalingCurve={} "

                            "ArmorScalingCurve={} EquipmentReferenceMultiplier={} LevelDifferenceMult={} "

                            "MinPoise={} MaxPoise={}"),

                 Global.ToPCMult, Global.ToNPCMult, Global.DifficultyScaling, Global.WeaponScalingCurve,

                 Global.ArmorScalingCurve, Global.EquipmentReferenceMultiplier, Global.LevelDifferenceMult,

                 Global.MinPoise, Global.MaxPoise);



    logger::info(FMT_STRING("  [Impact] Normal={} Large={} Massive={}"), Impact.Normal, Impact.Large, Impact.Massive);



    logger::info(FMT_STRING("  [TrueHUD] SpecialBar={} (IgnoreValhalla={})"), TrueHUD.SpecialBar,

                 TrueHUD.IgnoreValhallaCombat);



    logger::info(FMT_STRING("  [TrueHUD Colors] Normal=0x{:X} Depleted=0x{:X} PoiseBreakNormal=0x{:X} "

                            "PoiseBreakLarge=0x{:X} PoiseBreakMassive=0x{:X}"),

                 TrueHUD.SpecialBarNormalColor, TrueHUD.SpecialBarDepletedColor, TrueHUD.PoiseBreakNormalColor,

                 TrueHUD.PoiseBreakLargeColor, TrueHUD.PoiseBreakMassiveColor);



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

    // Default to the animation-defined power attack stagger offset (1.0x).
    // An explicit INI value can still override this setting.
    Attack.PowerAttackMult = 1.0f;

    LoadINI(L"Data/SKSE/Plugins/ChocolatePoiseReforged.ini");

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

    constexpr const wchar_t* kConfigPath = L"Data/SKSE/Plugins/ChocolatePoiseReforged.ini";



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
    writeInt("Modes", "PlayerStaggerMode", Modes.PlayerStaggerMode);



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



    // Weapon Type Multipliers

    writeFloat("Weapon Types", "Dagger", WeaponTypes.Dagger);

    writeFloat("Weapon Types", "Sword", WeaponTypes.Sword);

    writeFloat("Weapon Types", "Greatsword", WeaponTypes.Greatsword);

    writeFloat("Weapon Types", "WarAxe", WeaponTypes.WarAxe);

    writeFloat("Weapon Types", "Battleaxe", WeaponTypes.Battleaxe);

    writeFloat("Weapon Types", "Mace", WeaponTypes.Mace);

    writeFloat("Weapon Types", "Warhammer", WeaponTypes.Warhammer);

    writeFloat("Weapon Types", "Bow", WeaponTypes.Bow);

    writeFloat("Weapon Types", "Crossbow", WeaponTypes.Crossbow);

    writeFloat("Weapon Types", "Claw", WeaponTypes.Claw);

    writeFloat("Weapon Types", "Halberd", WeaponTypes.Halberd);

    writeFloat("Weapon Types", "Katana", WeaponTypes.Katana);

    writeFloat("Weapon Types", "Pike", WeaponTypes.Pike);

    writeFloat("Weapon Types", "Spear", WeaponTypes.Spear);

    writeFloat("Weapon Types", "QtrStaff", WeaponTypes.QtrStaff);

    writeFloat("Weapon Types", "Rapier", WeaponTypes.Rapier);

    writeFloat("Weapon Types", "Javelin", WeaponTypes.Javelin);

    writeFloat("Weapon Types", "Lance", WeaponTypes.Lance);

    writeFloat("Weapon Types", "LightGreatSword", WeaponTypes.LightGreatSword);

    writeFloat("Weapon Types", "Claymore", WeaponTypes.Claymore);

    writeFloat("Weapon Types", "Whip", WeaponTypes.Whip);

    writeFloat("Weapon Types", "Shield", WeaponTypes.Shield);

    writeFloat("Weapon Types", "Misc", WeaponTypes.Misc);



    // Unarmed

    writeFloat("Unarmed", "DamageMultiplier", Unarmed.DamageMultiplier);

    writeFloat("Unarmed", "ArmorContribution", Unarmed.ArmorContribution);

    writeFloat("Unarmed", "WeightContribution", Unarmed.WeightContribution);

    writeFloat("Unarmed", "SkillContribution", Unarmed.SkillContribution);

    writeFloat("Unarmed", "HeavyGauntletContribution", Unarmed.HeavyGauntletContribution);

    writeFloat("Unarmed", "LightGauntletContribution", Unarmed.LightGauntletContribution);

    writeInt("Unarmed", "SkillType", Unarmed.SkillType);



    // Creature

    writeFloat("Creature", "DamageMultiplier", Creature.DamageMultiplier);

    writeFloat("Creature", "ScalingCurve", Creature.ScalingCurve);

    writeFloat("Creature", "StaggerDamageMassThreshold", Creature.StaggerDamageMassThreshold);

    writeFloat("Creature", "StaggerDamagePerMass", Creature.StaggerDamagePerMass);

    writeFloat("Creature", "StaggerDamageCap", Creature.StaggerDamageCap);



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

    writeFloat("Magic", "SmallHitDamageMult", Magic.SmallHitDamageMult);

    writeBool("Magic", "UseNativeDamage", Magic.UseNativeDamage);



    // Global

    writeFloat("Global", "ToPCMult", Global.ToPCMult);

    writeFloat("Global", "ToNPCMult", Global.ToNPCMult);

    writeFloat("Global", "DifficultyScaling", Global.DifficultyScaling);

    writeFloat("Global", "WeaponScalingCurve", Global.WeaponScalingCurve);

    writeFloat("Global", "ArmorScalingCurve", Global.ArmorScalingCurve);

    writeFloat("Global", "EquipmentReferenceMultiplier", Global.EquipmentReferenceMultiplier);

    writeFloat("Global", "LevelDifferenceMult", Global.LevelDifferenceMult);

    writeFloat("Global", "MinPoise", Global.MinPoise);

    writeFloat("Global", "MaxPoise", Global.MaxPoise);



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



    {

        char buffer[32]{};

        std::snprintf(buffer, sizeof(buffer), "%06X", TrueHUD.PoiseBreakNormalColor);

        ini.SetValue("TrueHUD", "PoiseBreakNormalColor", buffer);

    }



    {

        char buffer[32]{};

        std::snprintf(buffer, sizeof(buffer), "%06X", TrueHUD.PoiseBreakLargeColor);

        ini.SetValue("TrueHUD", "PoiseBreakLargeColor", buffer);

    }



    {

        char buffer[32]{};

        std::snprintf(buffer, sizeof(buffer), "%06X", TrueHUD.PoiseBreakMassiveColor);

        ini.SetValue("TrueHUD", "PoiseBreakMassiveColor", buffer);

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

        logger::error("Failed to save ChocolatePoiseReforged.ini");

        return;

    }



    logger::info("ChocolatePoiseReforged.ini saved successfully");

}



void Settings::ResetToDefaults() {

    Modes = {};

    Health = {};

    Armor = {};

    Weapon = {};

    WeaponTypes = {};

    Unarmed = {};

    Creature = {};

    Blocking = {};

    Shield = {};

    Attack = {};
    Attack.PowerAttackMult = 1.0f;

    Magic = {};

    Global = {};

    Impact = {};

    TrueHUD = {};

    Debug = {};



    logger::info("Chocolate Poise settings reset to defaults");

}
