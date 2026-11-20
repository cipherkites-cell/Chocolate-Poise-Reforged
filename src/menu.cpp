#include "menu.h"

#include <SKSE/SKSE.h>
#include <SKSEMenuFramework.h>

#include <cmath>

#include "HitEventHandler.h"
#include "PoiseAPI.h"
#include "Settings.h"

namespace {
    namespace ui = ImGuiMCP;

    constexpr auto kSection = "Chocolate Poise Reforged";

    constexpr auto kHealthPage = "Health and Stagger Mode";
    constexpr auto kArmorWeaponPage = "Armor & Weapons";
    constexpr auto kUnarmedShieldPage = "Unarmed & Shields";
    constexpr auto kAttackBlockingPage = "Attacks & Blocking";
    constexpr auto kMagicGlobalPage = "Magic & Global";
    constexpr auto kScalingPage = "Scaling";
    constexpr auto kCreaturePage = "Creature Damage";
    constexpr auto kImpactPage = "Impact & HUD";

    constexpr auto kDebugPage = "Debug";

    void SaveReset() {
        auto* settings = Settings::GetSingleton();

        if (ui::Button("Save Settings")) {
            settings->Save();
        }

        ui::SameLine();

        if (ui::Button("Reset to Defaults")) {
            settings->ResetToDefaults();
        }
    }

    void RenderHealthSettings() {
        auto* settings = Settings::GetSingleton();

        ui::Text("Poise Health");
        ui::Separator();

        ui::SliderFloat("Base Poise", &settings->Health.BaseHealth, 1.0f, 500.0f, "%.0f");
        if (ui::IsItemDeactivatedAfterEdit()) {
            settings->Health.BaseHealth = std::round(settings->Health.BaseHealth);
        }
        ui::SliderFloat("Mass Multiplier", &settings->Health.MassMult, 0.0f, 5.0f, "%.2f");
        ui::SliderFloat("Regeneration Rate", &settings->Health.RegenRate, 0.0f, 2.0f, "%.2f");
        ui::SliderFloat("Regeneration Delay", &settings->Health.RegenDelay, 0.0f, 10.0f, "%.1f s");

        ui::Separator();

        ui::Text("Base Poise = %.0f", settings->Health.BaseHealth);

        ui::Separator();

        ui::Text("Stagger Mode");
        ui::Separator();

        constexpr const char* staggerModes[] = {"Allow damage at any time", "Disable damage when already staggered",
                                                "Souls-like (stagger every hit)"};

        int staggerMode = settings->Modes.StaggerMode;

        if (ui::Combo("Stagger Mode", &staggerMode, staggerModes, static_cast<int>(std::size(staggerModes)))) {
            settings->Modes.StaggerMode = staggerMode;
        }

        SaveReset();
    }

    void RenderArmorWeaponSettings() {
        auto* settings = Settings::GetSingleton();

        ui::Text("Armor");
        ui::Separator();

        ui::SliderFloat("Armor Multiplier", &settings->Armor.ArmorMult, 0.0f, 3.0f, "%.2f");
        ui::SliderFloat("Armor Weight Contribution", &settings->Armor.WeightContribution, 0.0f, 0.02f, "%.4f");

        ui::Separator();

        ui::Text("Weapons");

        ui::SliderFloat("Melee Multiplier", &settings->Weapon.MeleeMult, 0.0f, 3.0f, "%.2f");
        ui::SliderFloat("Weapon Damage Contribution", &settings->Weapon.DamageContribution, 0.0f, 3.0f, "%.2f");
        ui::SliderFloat("Weapon Weight Contribution", &settings->Weapon.WeightContribution, 0.0f, 0.05f, "%.4f");
        ui::SliderFloat("Bow Draw Speed Multiplier", &settings->Weapon.BowDrawSpeedMult, 0.0f, 3.0f, "%.2f");
        ui::SliderFloat("Arrow Damage Multiplier", &settings->Weapon.ArrowDamageMult, 0.0f, 3.0f, "%.2f");
        ui::SliderFloat("Bow Damage Multiplier", &settings->Weapon.BowDamageMult, 0.0f, 3.0f, "%.2f");
        ui::SliderFloat("Crossbow Damage Multiplier", &settings->Weapon.CrossbowMult, 0.0f, 3.0f, "%.2f");

        ui::Separator();

        ui::Text("Armor Calculations");

        ui::Separator();

        if (auto* player = RE::PlayerCharacter::GetSingleton()) {
            const auto formID = player->GetFormID();

            const float armorReduction = Poise_GetArmorReducedStagger(formID, 100.0f);

            ui::Text("Armor Reduction: %.1f%%", armorReduction);
        } else {
            ui::Text("Player unavailable");
        }

        ui::Separator();

        if (auto* player = RE::PlayerCharacter::GetSingleton()) {
            const auto formID = player->GetFormID();

            const float rightHandDamage = Poise_GetHandDamage(formID, false);
            const float leftHandDamage = Poise_GetHandDamage(formID, true);

            ui::Text("Right Hand Poise Damage: %.2f", rightHandDamage);
            ui::Text("Left Hand Poise Damage: %.2f", leftHandDamage);
        } else {
            ui::Text("Player unavailable");
        }

        ui::Separator();

        ui::Text("Weapon Type Multipliers");
        ui::Separator();

        ui::SliderFloat("Dagger", &settings->WeaponTypes.Dagger, 0.5f, 1.5f, "%.2f");
        ui::SliderFloat("Sword", &settings->WeaponTypes.Sword, 0.5f, 1.5f, "%.2f");
        ui::SliderFloat("Greatsword", &settings->WeaponTypes.Greatsword, 0.5f, 1.5f, "%.2f");
        ui::SliderFloat("War Axe", &settings->WeaponTypes.WarAxe, 0.5f, 1.5f, "%.2f");
        ui::SliderFloat("Battleaxe", &settings->WeaponTypes.Battleaxe, 0.5f, 1.5f, "%.2f");
        ui::SliderFloat("Mace", &settings->WeaponTypes.Mace, 0.5f, 1.5f, "%.2f");
        ui::SliderFloat("Warhammer", &settings->WeaponTypes.Warhammer, 0.5f, 1.5f, "%.2f");
        ui::SliderFloat("Bow", &settings->WeaponTypes.Bow, 0.5f, 1.5f, "%.2f");
        ui::SliderFloat("Crossbow", &settings->WeaponTypes.Crossbow, 0.5f, 1.5f, "%.2f");
        ui::SliderFloat("Claw", &settings->WeaponTypes.Claw, 0.5f, 1.5f, "%.2f");
        ui::SliderFloat("Halberd", &settings->WeaponTypes.Halberd, 0.5f, 1.5f, "%.2f");
        ui::SliderFloat("Katana", &settings->WeaponTypes.Katana, 0.5f, 1.5f, "%.2f");
        ui::SliderFloat("Pike", &settings->WeaponTypes.Pike, 0.5f, 1.5f, "%.2f");
        ui::SliderFloat("Spear", &settings->WeaponTypes.Spear, 0.5f, 1.5f, "%.2f");
        ui::SliderFloat("Quarterstaff", &settings->WeaponTypes.QtrStaff, 0.5f, 1.5f, "%.2f");
        ui::SliderFloat("Rapier", &settings->WeaponTypes.Rapier, 0.5f, 1.5f, "%.2f");
        ui::SliderFloat("Javelin", &settings->WeaponTypes.Javelin, 0.5f, 1.5f, "%.2f");
        ui::SliderFloat("Lance", &settings->WeaponTypes.Lance, 0.5f, 1.5f, "%.2f");
        ui::SliderFloat("Light Greatsword", &settings->WeaponTypes.LightGreatSword, 0.5f, 1.5f, "%.2f");
        ui::SliderFloat("Claymore", &settings->WeaponTypes.Claymore, 0.5f, 1.5f, "%.2f");
        ui::SliderFloat("Whip", &settings->WeaponTypes.Whip, 0.5f, 1.5f, "%.2f");
        ui::SliderFloat("Shield", &settings->WeaponTypes.Shield, 0.5f, 1.5f, "%.2f");
        ui::SliderFloat("Misc", &settings->WeaponTypes.Misc, 0.5f, 1.5f, "%.2f");

        ui::Text("Armor Calculations");

        ui::Separator();

        if (auto* player = RE::PlayerCharacter::GetSingleton()) {
            const auto formID = player->GetFormID();

            const float armorReduction = Poise_GetArmorReducedStagger(formID, 100.0f);

            ui::Text("Armor Reduction: %.1f%%", armorReduction);
        } else {
            ui::Text("Player unavailable");
        }

        ui::Separator();

        ui::Text("Weapon Calculations");
        ui::Separator();

        if (auto* player = RE::PlayerCharacter::GetSingleton()) {
            const auto formID = player->GetFormID();

            const float rightHandDamage = Poise_GetHandDamage(formID, false);
            const float leftHandDamage = Poise_GetHandDamage(formID, true);

            ui::Text("Right Hand Poise Damage: %.2f", rightHandDamage);
            ui::Text("Left Hand Poise Damage: %.2f", leftHandDamage);
        } else {
            ui::Text("Player unavailable");
        }

        ui::Separator();

        SaveReset();
    }

    void RenderUnarmedShieldSettings() {
        auto* settings = Settings::GetSingleton();

        ui::Text("Unarmed");
        ui::Separator();

        ui::SliderFloat("Damage Multiplier", &settings->Unarmed.DamageMultiplier, 0.0f, 3.0f, "%.2f");
        ui::SliderFloat("Armor Contribution", &settings->Unarmed.ArmorContribution, 0.0f, 3.0f, "%.2f");
        ui::SliderFloat("Weight Contribution", &settings->Unarmed.WeightContribution, 0.0f, 1.0f, "%.2f");
        ui::SliderFloat("Skill Contribution", &settings->Unarmed.SkillContribution, 0.0f, 2.0f, "%.2f");
        ui::SliderFloat("Heavy Gauntlet Contribution", &settings->Unarmed.HeavyGauntletContribution, 0.0f, 3.0f,
                        "%.2f");
        ui::SliderFloat("Light Gauntlet Contribution", &settings->Unarmed.LightGauntletContribution, 0.0f, 3.0f,
                        "%.2f");

        ui::Separator();

        ui::Text("Skill Type");

        constexpr const char* skillNames[] = {"None",        "One-Handed",  "Two-Handed", "Archery",     "Block",
                                              "Heavy Armor", "Light Armor", "Pickpocket", "Lockpicking", "Sneak",
                                              "Alchemy",     "Speech",      "Alteration", "Conjuration", "Destruction",
                                              "Illusion",    "Restoration", "Enchanting", "Smithing"};

        int skillType = settings->Unarmed.SkillType;

        if (ui::Combo("Scaling Skill", &skillType, skillNames, static_cast<int>(std::size(skillNames)))) {
            settings->Unarmed.SkillType = skillType;
        }

        ui::Separator();

        ui::Text("Shield");
        ui::Separator();

        ui::SliderFloat("Shield Armor Contribution", &settings->Shield.ArmorContribution, 0.0f, 3.0f, "%.2f");
        ui::SliderFloat("Shield Weight Contribution", &settings->Shield.WeightContribution, 0.0f, 1.0f, "%.2f");

        ui::Separator();

        ui::Text("Current Hand Poise Damage");
        ui::Separator();

        if (auto* player = RE::PlayerCharacter::GetSingleton()) {
            const auto formID = player->GetFormID();

            const float rightHandDamage = Poise_GetHandDamage(formID, false);
            const float leftHandDamage = Poise_GetHandDamage(formID, true);

            ui::Text("Right Hand Poise Damage: %.2f", rightHandDamage);
            ui::Text("Left Hand Poise Damage: %.2f", leftHandDamage);
        } else {
            ui::Text("Player unavailable");
        }

        SaveReset();
    }

    void RenderAttackBlockingSettings() {
        auto* settings = Settings::GetSingleton();

        ui::Text("Attack Damage");
        ui::Separator();

        ui::SliderFloat("Normal Attack Multiplier", &settings->Attack.NormalAttackMult, 0.0f, 5.0f, "%.2f");
        ui::SliderFloat("Power Attack Multiplier", &settings->Attack.PowerAttackMult, 0.0f, 5.0f, "%.2f");
        ui::SliderFloat("Attack of Opportunity Multiplier", &settings->Attack.AttackOfOpportunityMult, 0.0f, 5.0f,
                        "%.2f");

        ui::Separator();

        ui::Text("Blocking");
        ui::Separator();

        ui::SliderFloat("Bash Multiplier", &settings->Blocking.BashMult, 0.0f, 3.0f, "%.2f");
        ui::SliderFloat("Power Bash Multiplier", &settings->Blocking.PowerBashMult, 0.0f, 5.0f, "%.2f");
        ui::SliderFloat("Blocking Multiplier", &settings->Blocking.BlockingMult, 0.0f, 3.0f, "%.2f");
        ui::SliderFloat("Power Attack Blocking Multiplier", &settings->Blocking.PowerAttackBlockingMult, 0.0f, 3.0f,
                        "%.2f");

        SaveReset();
    }

    void RenderMagicGlobalSettings() {
        auto* settings = Settings::GetSingleton();

        ui::Text("Magic");
        ui::Separator();

        ui::Checkbox("Use native magic damage (experimental)", &settings->Magic.UseNativeDamage);
        ui::Text("Skips CPR's extra resistance calculation; verify hook input with debug logs.");
        if (!settings->Magic.UseNativeDamage) {
            ui::SliderFloat("Legacy Magic Resistance Multiplier", &settings->Magic.ResistanceMult, 0.0f, 3.0f, "%.2f");
        }
        ui::SliderFloat("Magic Damage Multiplier", &settings->Magic.DamageMult, 0.0f, 3.0f, "%.2f");
        ui::SliderFloat("Small Magic Hit Multiplier (<5)", &settings->Magic.SmallHitDamageMult,
                        0.0f, 3.0f, "%.2f");
        ui::Text("Applies to incoming magic damage below 5 per hit; no impact-tier graph selection.");

        ui::Separator();

        ui::Text("Magic Calculations");
        ui::Separator();

        if (auto* player = RE::PlayerCharacter::GetSingleton()) {
            const auto formID = player->GetFormID();

            const float rightHandDamage = Poise_GetHandDamage(formID, false);
            const float leftHandDamage = Poise_GetHandDamage(formID, true);

            if (settings->Magic.UseNativeDamage) {
                ui::Text("Magic resistance: game-resolved input (custom reduction disabled)");
            } else {
                const float magicResistance = Poise_GetEffectiveMagicResistance(player);
                ui::Text("Legacy estimated Magic Poise Reduction: %.1f%%", magicResistance);
            }
            ui::Text("Right Hand Poise Damage: %.2f", rightHandDamage);
            ui::Text("Left Hand Poise Damage: %.2f", leftHandDamage);
        } else {
            ui::Text("Player unavailable");
        }

        ui::Separator();

        ui::Text("Global");
        ui::Separator();

        ui::SliderFloat("Player Damage Multiplier", &settings->Global.ToNPCMult, 0.0f, 3.0f, "%.2f");
        ui::SliderFloat("NPC Damage Multiplier", &settings->Global.ToPCMult, 0.0f, 3.0f, "%.2f");

        SaveReset();
    }

    void RenderScalingSettings() {
        auto* settings = Settings::GetSingleton();

        ui::Text("Scaling");
        ui::Separator();

        ui::SliderFloat("Difficulty Scaling", &settings->Global.DifficultyScaling, 0.0f, 1.0f, "%.2f");

        ui::SliderFloat("Weapon Scaling Curve", &settings->Global.WeaponScalingCurve, 0.1f, 5.0f, "%.2f");

        ui::SliderFloat("Armor Scaling Curve", &settings->Global.ArmorScalingCurve, 0.1f, 5.0f, "%.2f");

        ui::SliderFloat("Equipment Reference Multiplier", &settings->Global.EquipmentReferenceMultiplier, 0.1f, 10.0f,
                        "%.2f");

        ui::Separator();

        auto* handler = HitEventHandler::GetSingleton();

        ui::Text("Weapon Damage Cap: %.1f", handler->GetWeaponReferenceCap());
        ui::Text("Gauntlet Armor Cap: %.1f", handler->GetGauntletReferenceCap());
        ui::Text("Shield Armor Cap: %.1f", handler->GetShieldReferenceCap());

        ui::Separator();

        if (auto* player = RE::PlayerCharacter::GetSingleton()) {
            const auto formID = player->GetFormID();

            const float rightHandDamage = Poise_GetHandDamage(formID, false);
            const float leftHandDamage = Poise_GetHandDamage(formID, true);
            const float armorReduction = Poise_GetArmorReducedStagger(formID, 100.0f);

            ui::Text("Right Hand Poise Damage: %.2f", rightHandDamage);
            ui::Text("Left Hand Poise Damage: %.2f", leftHandDamage);
            ui::Text("Armor Damage Reduction: %.1f%%", armorReduction);
        } else {
            ui::Text("Player unavailable");
        }

        ui::Separator();

        ui::SliderFloat("Level Difference Multiplier", &settings->Global.LevelDifferenceMult, 0.0f, 0.1f, "%.3f");

        ui::Separator();

        ui::Text("Minimum and Maximum Poise Damage");
        ui::SliderFloat("Minimum Poise Damage", &settings->Global.MinPoise, 1.0f, settings->Global.MaxPoise, "%.0f");
        ui::SliderFloat("Maximum Poise Damage", &settings->Global.MaxPoise, settings->Global.MinPoise, 200.0f, "%.0f");

        settings->Global.MinPoise = std::round(settings->Global.MinPoise);
        settings->Global.MaxPoise = std::round(settings->Global.MaxPoise);

        if (settings->Global.MinPoise > settings->Global.MaxPoise) {
            settings->Global.MinPoise = settings->Global.MaxPoise;
        }

        if (settings->Global.MaxPoise < settings->Global.MinPoise) {
            settings->Global.MaxPoise = settings->Global.MinPoise;
        }

        SaveReset();
    }

    void RenderCreatureSettings() {
        auto* settings = Settings::GetSingleton();

        ui::Text("Creature Damage");
        ui::Separator();

        ui::SliderFloat("Damage Multiplier", &settings->Creature.DamageMultiplier, 0.0f, 5.0f, "%.2f");

        ui::SliderFloat("Mass Scaling Curve", &settings->Creature.ScalingCurve, 0.1f, 10.0f, "%.2f");
        ui::Text("Higher values make mass scaling more aggressive.");

        ui::Separator();

        ui::Text("Large Creature Stagger Break Damage");

        ui::Separator();

        ui::SliderFloat("Mass Threshold", &settings->Creature.StaggerDamageMassThreshold, 0.0f, 10.0f, "%.2f");

        ui::SliderFloat("Damage Per Mass", &settings->Creature.StaggerDamagePerMass, 0.0f, 0.10f, "%.3f");

        ui::SliderFloat("Maximum Health Damage", &settings->Creature.StaggerDamageCap, 0.0f, 0.50f, "%.2f");

        ui::Separator();

        ui::Text("Current Player Mass");

        if (auto* player = RE::PlayerCharacter::GetSingleton()) {
            const float mass = player->AsActorValueOwner()->GetBaseActorValue(RE::ActorValue::kMass);

            ui::Text("Mass: %.2f", mass);
        } else {
            ui::Text("Player unavailable");
        }

        SaveReset();
    }

    void RenderImpactHUDSettings() {
        auto* settings = Settings::GetSingleton();

        ui::Text("Impact Thresholds");
        ui::Separator();

        ui::SliderFloat("Normal Impact", &settings->Impact.Normal, 0.0f, 1.0f, "%.2f");
        ui::SliderFloat("Large Impact", &settings->Impact.Large, 0.0f, 1.0f, "%.2f");
        ui::SliderFloat("Massive Impact", &settings->Impact.Massive, 0.0f, 1.0f, "%.2f");

        ui::Separator();
        ui::Text("TrueHUD");
        ui::Separator();

        float normalColor[4] = {((settings->TrueHUD.SpecialBarNormalColor >> 16) & 0xFF) / 255.0f,
                                ((settings->TrueHUD.SpecialBarNormalColor >> 8) & 0xFF) / 255.0f,
                                (settings->TrueHUD.SpecialBarNormalColor & 0xFF) / 255.0f, 1.0f};

        float depletedColor[4] = {((settings->TrueHUD.SpecialBarDepletedColor >> 16) & 0xFF) / 255.0f,
                                  ((settings->TrueHUD.SpecialBarDepletedColor >> 8) & 0xFF) / 255.0f,
                                  (settings->TrueHUD.SpecialBarDepletedColor & 0xFF) / 255.0f, 1.0f};

        float poiseBreakNormalColor[4] = {((settings->TrueHUD.PoiseBreakNormalColor >> 16) & 0xFF) / 255.0f,
                                          ((settings->TrueHUD.PoiseBreakNormalColor >> 8) & 0xFF) / 255.0f,
                                          (settings->TrueHUD.PoiseBreakNormalColor & 0xFF) / 255.0f, 1.0f};

        float poiseBreakLargeColor[4] = {((settings->TrueHUD.PoiseBreakLargeColor >> 16) & 0xFF) / 255.0f,
                                         ((settings->TrueHUD.PoiseBreakLargeColor >> 8) & 0xFF) / 255.0f,
                                         (settings->TrueHUD.PoiseBreakLargeColor & 0xFF) / 255.0f, 1.0f};

        float poiseBreakMassiveColor[4] = {((settings->TrueHUD.PoiseBreakMassiveColor >> 16) & 0xFF) / 255.0f,
                                           ((settings->TrueHUD.PoiseBreakMassiveColor >> 8) & 0xFF) / 255.0f,
                                           (settings->TrueHUD.PoiseBreakMassiveColor & 0xFF) / 255.0f, 1.0f};

        if (ui::ColorEdit4("Normal Color", normalColor)) {
            settings->TrueHUD.SpecialBarNormalColor = (static_cast<uint32_t>(normalColor[0] * 255.0f) << 16) |
                                                      (static_cast<uint32_t>(normalColor[1] * 255.0f) << 8) |
                                                      static_cast<uint32_t>(normalColor[2] * 255.0f);
        }

        if (ui::ColorEdit4("Depleted Color", depletedColor)) {
            settings->TrueHUD.SpecialBarDepletedColor = (static_cast<uint32_t>(depletedColor[0] * 255.0f) << 16) |
                                                        (static_cast<uint32_t>(depletedColor[1] * 255.0f) << 8) |
                                                        static_cast<uint32_t>(depletedColor[2] * 255.0f);
        }

        if (ui::ColorEdit4("Poise Break - Normal", poiseBreakNormalColor)) {
            settings->TrueHUD.PoiseBreakNormalColor = (static_cast<uint32_t>(poiseBreakNormalColor[0] * 255.0f) << 16) |
                                                      (static_cast<uint32_t>(poiseBreakNormalColor[1] * 255.0f) << 8) |
                                                      static_cast<uint32_t>(poiseBreakNormalColor[2] * 255.0f);
        }

        if (ui::ColorEdit4("Poise Break - Large", poiseBreakLargeColor)) {
            settings->TrueHUD.PoiseBreakLargeColor = (static_cast<uint32_t>(poiseBreakLargeColor[0] * 255.0f) << 16) |
                                                     (static_cast<uint32_t>(poiseBreakLargeColor[1] * 255.0f) << 8) |
                                                     static_cast<uint32_t>(poiseBreakLargeColor[2] * 255.0f);
        }

        if (ui::ColorEdit4("Poise Break - Massive", poiseBreakMassiveColor)) {
            settings->TrueHUD.PoiseBreakMassiveColor =
                (static_cast<uint32_t>(poiseBreakMassiveColor[0] * 255.0f) << 16) |
                (static_cast<uint32_t>(poiseBreakMassiveColor[1] * 255.0f) << 8) |
                static_cast<uint32_t>(poiseBreakMassiveColor[2] * 255.0f);
        }

        SaveReset();
    }

    void RenderDebugSettings() {
        auto* settings = Settings::GetSingleton();

        ui::Text("Debug Logging");
        ui::Separator();

        ui::Checkbox("Weapon Calculations", &settings->Debug.LogWeaponCalcs);
        ui::Checkbox("Unarmed Calculations", &settings->Debug.LogUnarmedCalcs);
        ui::Checkbox("Armor Calculations", &settings->Debug.LogArmorCalcs);
        ui::Checkbox("Magic Effect Calculations", &settings->Debug.LogMagicEffectCalcs);
        ui::Checkbox("Stagger Calculations", &settings->Debug.LogStaggerCalcs);
        ui::Checkbox("Actor Calculations", &settings->Debug.LogActorCalcs);
        ui::Checkbox("Perk Calculations", &settings->Debug.LogPerkCalcs);

        ui::Separator();

        SaveReset();
    }
}

namespace Menu {
    void Install() {
        if (!SKSEMenuFramework::IsInstalled()) {
            SKSE::log::info("[menu] SKSE Menu Framework not loaded, settings page unavailable");
            return;
        }

        SKSEMenuFramework::SetSection(kSection);

        SKSEMenuFramework::AddSectionItem(kHealthPage, RenderHealthSettings);
        SKSEMenuFramework::AddSectionItem(kArmorWeaponPage, RenderArmorWeaponSettings);
        SKSEMenuFramework::AddSectionItem(kUnarmedShieldPage, RenderUnarmedShieldSettings);
        SKSEMenuFramework::AddSectionItem(kAttackBlockingPage, RenderAttackBlockingSettings);
        SKSEMenuFramework::AddSectionItem(kMagicGlobalPage, RenderMagicGlobalSettings);
        SKSEMenuFramework::AddSectionItem(kScalingPage, RenderScalingSettings);
        SKSEMenuFramework::AddSectionItem(kCreaturePage, RenderCreatureSettings);
        SKSEMenuFramework::AddSectionItem(kImpactPage, RenderImpactHUDSettings);
        SKSEMenuFramework::AddSectionItem(kDebugPage, RenderDebugSettings);

        SKSE::log::info("[menu] Registered Chocolate Poise Reforged settings");
    }
}