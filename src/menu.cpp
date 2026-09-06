#include "Menu.h"

#include <SKSE/SKSE.h>
#include <SKSEMenuFramework.h>

#include <cmath>

#include "Settings.h"

namespace {
    namespace ui = ImGuiMCP;

    constexpr auto kSection = "Chocolate Poise Reforged";

    constexpr auto kHealthPage = "Health";
    constexpr auto kArmorWeaponPage = "Armor & Weapons";
    constexpr auto kUnarmedShieldPage = "Unarmed & Shields";
    constexpr auto kAttackBlockingPage = "Attacks & Blocking";
    constexpr auto kMagicGlobalPage = "Magic & Global";
    constexpr auto kScalingPage = "Scaling";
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
        ui::SliderFloat("Regeneration Delay", &settings->Health.RegenDelay, 0.0f, 30.0f, "%.1f s");

        ui::Separator();

        ui::Text("Base Poise = %.0f", settings->Health.BaseHealth);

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

        SaveReset();
    }

    void RenderUnarmedShieldSettings() {
        auto* settings = Settings::GetSingleton();

        ui::Text("Unarmed");
        ui::Separator();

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

        SaveReset();
    }

    void RenderAttackBlockingSettings() {
        auto* settings = Settings::GetSingleton();

        ui::Text("Attack Damage");
        ui::Separator();

        ui::SliderFloat("Normal Attack Multiplier", &settings->Attack.NormalAttackMult, 0.0f, 3.0f, "%.2f");
        ui::SliderFloat("Power Attack Multiplier", &settings->Attack.PowerAttackMult, 0.0f, 3.0f, "%.2f");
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

        ui::SliderFloat("Magic Resistance Multiplier", &settings->Magic.ResistanceMult, 0.0f, 3.0f, "%.2f");
        ui::SliderFloat("Magic Damage Multiplier", &settings->Magic.DamageMult, 0.0f, 3.0f, "%.2f");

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

        ui::SliderFloat("Level Difference Multiplier", &settings->Global.LevelDifferenceMult, 0.0f, 0.1f, "%.3f");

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
        SKSEMenuFramework::AddSectionItem(kImpactPage, RenderImpactHUDSettings);
        SKSEMenuFramework::AddSectionItem(kDebugPage, RenderDebugSettings);

        SKSE::log::info("[menu] Registered Chocolate Poise Reforged settings");
    }
}