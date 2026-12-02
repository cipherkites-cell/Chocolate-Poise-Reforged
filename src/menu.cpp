#include "menu.h"
#include <SKSE/SKSE.h>
#include <SKSEMenuFramework.h>
#include <algorithm>
#include <cmath>
#include <string>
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
    // Slider for quick adjustment, plus a typed float field for exact values.
    // Both use the same bounds as the original slider.
    bool SliderWithInput(const char* label, float& value, float minimum, float maximum,
                         const char* sliderFormat = "%.2f") {
        bool changed = ui::SliderFloat(label, &value, minimum, maximum, sliderFormat);

        ui::SameLine();
        ui::SetNextItemWidth(92.0f);
        const std::string inputID = std::string("##Exact_") + label;
        // Numeric input has no additional step buttons; typed values are clamped below.
        const char* inputFormat = "%.2f";
        if (ui::InputFloat(inputID.c_str(), &value, 0.0f, 0.0f, inputFormat)) {
            changed = true;
        }
        if (changed) {
            value = std::isfinite(value) ? std::clamp(value, minimum, maximum) : minimum;
        }
        return changed;
    }

    // One hoverable help icon for each settings section.
    void SectionTitle(const char* title, const char* description) {
        ui::Text("%s", title);
        ui::SameLine();
        ui::TextDisabled("(?)");
        if (ui::IsItemHovered()) {
            ui::SetTooltip("%s", description);
        }
    }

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
        SectionTitle("Poise Health",
                     "Base Poise sets starting poise health; Mass Multiplier scales it with actor mass.\n"
                              "Regeneration Rate restores poise after the Regeneration Delay.");
        ui::Separator();
        SliderWithInput("Base Poise", settings->Health.BaseHealth, 1.0f, 500.0f, "%.0f");
        if (ui::IsItemDeactivatedAfterEdit()) {
            settings->Health.BaseHealth = std::round(settings->Health.BaseHealth);
        }
        SliderWithInput("Mass Multiplier", settings->Health.MassMult, 0.0f, 5.0f, "%.2f");
        SliderWithInput("Regeneration Rate", settings->Health.RegenRate, 0.0f, 2.0f, "%.2f");
        SliderWithInput("Regeneration Delay", settings->Health.RegenDelay, 0.0f, 10.0f, "%.1f s");
        ui::Separator();
        ui::Text("Base Poise = %.0f", settings->Health.BaseHealth);
        ui::Separator();
        SectionTitle("Stagger Mode",
                     "Controls stagger handling: allow damage during an existing stagger,\n"
                              "ignore new poise damage while staggered, or stagger on every hit.\n"
                              "Player Stagger Mode can override this for the player only.");
        ui::Separator();
        constexpr const char* staggerModes[] = {"Allow damage at any time", "Disable damage when already staggered",
                                                "Souls-like (stagger every hit)"};
        int staggerMode = settings->Modes.StaggerMode;
        if (ui::Combo("Stagger Mode", &staggerMode, staggerModes, static_cast<int>(std::size(staggerModes)))) {
            settings->Modes.StaggerMode = staggerMode;
        }
        constexpr const char* playerStaggerModes[] = {"Use Global Mode", "Allow damage at any time",
                                                      "Disable damage when already staggered",
                                                      "Souls-like (stagger every hit)"};
        int playerStaggerMode = std::clamp(settings->Modes.PlayerStaggerMode + 1, 0, 3);
        if (ui::Combo("Player Stagger Mode", &playerStaggerMode, playerStaggerModes,
                      static_cast<int>(std::size(playerStaggerModes)))) {
            settings->Modes.PlayerStaggerMode = playerStaggerMode - 1;
        }
        SaveReset();
    }
    void RenderArmorWeaponSettings() {
        auto* settings = Settings::GetSingleton();
        SectionTitle("Armor",
                     "Armor Multiplier adjusts armor's protection against poise damage.\n"
                              "Armor Weight Contribution controls how much armor weight matters.");
        ui::Separator();
        SliderWithInput("Armor Multiplier", settings->Armor.ArmorMult, 0.0f, 3.0f, "%.2f");
        SliderWithInput("Armor Weight Contribution", settings->Armor.WeightContribution, 0.0f, 0.02f, "%.4f");
        ui::Separator();
        SectionTitle("Weapons",
                     "Adjust melee poise damage and the contributions from weapon damage and weight.\n"
                              "Bow Draw Speed, Arrow, Bow, and Crossbow multipliers tune ranged hits.");
        SliderWithInput("Melee Multiplier", settings->Weapon.MeleeMult, 0.0f, 3.0f, "%.2f");
        SliderWithInput("Weapon Damage Contribution", settings->Weapon.DamageContribution, 0.0f, 3.0f, "%.2f");
        SliderWithInput("Weapon Weight Contribution", settings->Weapon.WeightContribution, 0.0f, 0.05f, "%.4f");
        SliderWithInput("Bow Draw Speed Multiplier", settings->Weapon.BowDrawSpeedMult, 0.0f, 3.0f, "%.2f");
        SliderWithInput("Arrow Damage Multiplier", settings->Weapon.ArrowDamageMult, 0.0f, 3.0f, "%.2f");
        SliderWithInput("Bow Damage Multiplier", settings->Weapon.BowDamageMult, 0.0f, 3.0f, "%.2f");
        SliderWithInput("Crossbow Damage Multiplier", settings->Weapon.CrossbowMult, 0.0f, 3.0f, "%.2f");
        ui::Separator();
        SectionTitle("Armor Calculations",
                     "Live preview of the player's armor-based poise damage reduction\n"
                              "using a reference hit of 100 poise damage.");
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
        SectionTitle("Weapon Type Multipliers",
                     "Additional poise-damage multipliers by weapon category.\n"
                              "1.00x is neutral; lower values reduce damage and higher values increase it.");
        ui::Separator();
        SliderWithInput("Dagger", settings->WeaponTypes.Dagger, 0.5f, 1.5f, "%.2f");
        SliderWithInput("Sword", settings->WeaponTypes.Sword, 0.5f, 1.5f, "%.2f");
        SliderWithInput("Greatsword", settings->WeaponTypes.Greatsword, 0.5f, 1.5f, "%.2f");
        SliderWithInput("War Axe", settings->WeaponTypes.WarAxe, 0.5f, 1.5f, "%.2f");
        SliderWithInput("Battleaxe", settings->WeaponTypes.Battleaxe, 0.5f, 1.5f, "%.2f");
        SliderWithInput("Mace", settings->WeaponTypes.Mace, 0.5f, 1.5f, "%.2f");
        SliderWithInput("Warhammer", settings->WeaponTypes.Warhammer, 0.5f, 1.5f, "%.2f");
        SliderWithInput("Bow", settings->WeaponTypes.Bow, 0.5f, 1.5f, "%.2f");
        SliderWithInput("Crossbow", settings->WeaponTypes.Crossbow, 0.5f, 1.5f, "%.2f");
        SliderWithInput("Claw", settings->WeaponTypes.Claw, 0.5f, 1.5f, "%.2f");
        SliderWithInput("Halberd", settings->WeaponTypes.Halberd, 0.5f, 1.5f, "%.2f");
        SliderWithInput("Katana", settings->WeaponTypes.Katana, 0.5f, 1.5f, "%.2f");
        SliderWithInput("Pike", settings->WeaponTypes.Pike, 0.5f, 1.5f, "%.2f");
        SliderWithInput("Spear", settings->WeaponTypes.Spear, 0.5f, 1.5f, "%.2f");
        SliderWithInput("Quarterstaff", settings->WeaponTypes.QtrStaff, 0.5f, 1.5f, "%.2f");
        SliderWithInput("Rapier", settings->WeaponTypes.Rapier, 0.5f, 1.5f, "%.2f");
        SliderWithInput("Javelin", settings->WeaponTypes.Javelin, 0.5f, 1.5f, "%.2f");
        SliderWithInput("Lance", settings->WeaponTypes.Lance, 0.5f, 1.5f, "%.2f");
        SliderWithInput("Light Greatsword", settings->WeaponTypes.LightGreatSword, 0.5f, 1.5f, "%.2f");
        SliderWithInput("Claymore", settings->WeaponTypes.Claymore, 0.5f, 1.5f, "%.2f");
        SliderWithInput("Whip", settings->WeaponTypes.Whip, 0.5f, 1.5f, "%.2f");
        SliderWithInput("Shield", settings->WeaponTypes.Shield, 0.5f, 1.5f, "%.2f");
        SliderWithInput("Misc", settings->WeaponTypes.Misc, 0.5f, 1.5f, "%.2f");
        SectionTitle("Armor Calculations",
                     "Live preview of the player's armor-based poise damage reduction\n"
                              "using a reference hit of 100 poise damage.");
        ui::Separator();
        if (auto* player = RE::PlayerCharacter::GetSingleton()) {
            const auto formID = player->GetFormID();
            const float armorReduction = Poise_GetArmorReducedStagger(formID, 100.0f);
            ui::Text("Armor Reduction: %.1f%%", armorReduction);
        } else {
            ui::Text("Player unavailable");
        }
        ui::Separator();
        SectionTitle("Weapon Calculations",
                     "Live preview of the player's current right- and left-hand poise damage.");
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
        SectionTitle("Unarmed",
                     "Configure unarmed poise damage from base damage, armor, weight, and skill.\n"
                              "Gauntlet contributions can be tuned separately for heavy and light armor.");
        ui::Separator();
        SliderWithInput("Damage Multiplier", settings->Unarmed.DamageMultiplier, 0.0f, 3.0f, "%.2f");
        SliderWithInput("Armor Contribution", settings->Unarmed.ArmorContribution, 0.0f, 3.0f, "%.2f");
        SliderWithInput("Weight Contribution", settings->Unarmed.WeightContribution, 0.0f, 1.0f, "%.2f");
        SliderWithInput("Skill Contribution", settings->Unarmed.SkillContribution, 0.0f, 2.0f, "%.2f");
        SliderWithInput("Heavy Gauntlet Contribution", settings->Unarmed.HeavyGauntletContribution, 0.0f, 3.0f,
                        "%.2f");
        SliderWithInput("Light Gauntlet Contribution", settings->Unarmed.LightGauntletContribution, 0.0f, 3.0f,
                        "%.2f");
        ui::Separator();
        SectionTitle("Skill Type",
                     "Choose the actor skill used by the Unarmed Skill Contribution setting.");
        constexpr const char* skillNames[] = {"None",        "One-Handed",  "Two-Handed", "Archery",     "Block",
                                              "Heavy Armor", "Light Armor", "Pickpocket", "Lockpicking", "Sneak",
                                              "Alchemy",     "Speech",      "Alteration", "Conjuration", "Destruction",
                                              "Illusion",    "Restoration", "Enchanting", "Smithing"};
        int skillType = settings->Unarmed.SkillType;
        if (ui::Combo("Scaling Skill", &skillType, skillNames, static_cast<int>(std::size(skillNames)))) {
            settings->Unarmed.SkillType = skillType;
        }
        ui::Separator();
        SectionTitle("Shield",
                     "Controls how shield armor and weight contribute to shield-attack poise damage.");
        ui::Separator();
        SliderWithInput("Shield Armor Contribution", settings->Shield.ArmorContribution, 0.0f, 3.0f, "%.2f");
        SliderWithInput("Shield Weight Contribution", settings->Shield.WeightContribution, 0.0f, 1.0f, "%.2f");
        ui::Separator();
        SectionTitle("Current Hand Poise Damage",
                     "Live preview of the player's current right- and left-hand poise damage.");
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
        SectionTitle("Attack Damage",
                     "Tune poise damage for normal attacks, power attacks, and\n"
                              "attacks of opportunity. Higher multipliers increase impact.");
        ui::Separator();
        SliderWithInput("Normal Attack Multiplier", settings->Attack.NormalAttackMult, 0.0f, 5.0f, "%.2f");
        SliderWithInput("Power Attack Multiplier", settings->Attack.PowerAttackMult, 0.0f, 5.0f, "%.2f");
        SliderWithInput("Attack of Opportunity Multiplier", settings->Attack.AttackOfOpportunityMult, 0.0f, 5.0f,
                        "%.2f");
        ui::Separator();
        SectionTitle("Blocking",
                     "Bash and Power Bash adjust bash poise damage.\n"
                              "Blocking multipliers affect poise damage taken while guarding,\n"
                              "including a separate modifier for incoming power attacks.");
        ui::Separator();
        SliderWithInput("Bash Multiplier", settings->Blocking.BashMult, 0.0f, 3.0f, "%.2f");
        SliderWithInput("Power Bash Multiplier", settings->Blocking.PowerBashMult, 0.0f, 5.0f, "%.2f");
        SliderWithInput("Blocking Multiplier", settings->Blocking.BlockingMult, 0.0f, 3.0f, "%.2f");
        SliderWithInput("Power Attack Blocking Multiplier", settings->Blocking.PowerAttackBlockingMult, 0.0f, 3.0f,
                        "%.2f");
        SaveReset();
    }
    void RenderMagicGlobalSettings() {
        auto* settings = Settings::GetSingleton();

        SectionTitle("Magic Poise Damage",
                     "Uses Skyrim's native, resistance-adjusted magic damage.\n"
                     "Magic Poise Damage Multiplier scales poise damage from magic effects.\n"
                     "Damage Over Time Effects Multiplier scales small individual magic damage ticks below 5.\n"
                     "Small hits are classified by damage amount, not by whether the spell is actually a DoT.\n"
                     "Damage-over-time ticks use the small-magic-hit handler rather than normal impact-tier selection.");
        ui::Separator();
        SliderWithInput("Magic Poise Damage Multiplier", settings->Magic.DamageMult, 0.0f, 3.0f, "%.2f");
        SliderWithInput("Damage Over Time Effects Multiplier", settings->Magic.SmallHitDamageMult,
                        0.0f, 3.0f, "%.2f");

        ui::Separator();
        SectionTitle("Global",
                     "Player Damage Multiplier scales poise damage dealt to NPCs.\n"
                     "NPC Damage Multiplier scales poise damage dealt to the player.");
        ui::Separator();
        SliderWithInput("Player Damage Multiplier", settings->Global.ToNPCMult, 0.0f, 3.0f, "%.2f");
        SliderWithInput("NPC Damage Multiplier", settings->Global.ToPCMult, 0.0f, 3.0f, "%.2f");
        SaveReset();
    }

    void RenderScalingSettings() {
        auto* settings = Settings::GetSingleton();
        SectionTitle("Scaling",
                     "Difficulty Scaling controls the influence of game difficulty.\n"
                              "Weapon and Armor Scaling Curves shape equipment-based scaling.\n"
                              "Equipment Reference Multiplier adjusts the reference equipment caps.\n"
                              "Level Difference Multiplier changes the influence of level differences.");
        ui::Separator();
        SliderWithInput("Difficulty Scaling", settings->Global.DifficultyScaling, 0.0f, 1.0f, "%.2f");
        SliderWithInput("Weapon Scaling Curve", settings->Global.WeaponScalingCurve, 0.1f, 5.0f, "%.2f");
        SliderWithInput("Armor Scaling Curve", settings->Global.ArmorScalingCurve, 0.1f, 5.0f, "%.2f");
        SliderWithInput("Equipment Reference Multiplier", settings->Global.EquipmentReferenceMultiplier, 0.1f, 10.0f,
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
        SliderWithInput("Level Difference Multiplier", settings->Global.LevelDifferenceMult, 0.0f, 0.1f, "%.3f");
        ui::Separator();
        SectionTitle("Minimum and Maximum Poise Damage",
                     "Clamp the final poise damage into the configured range.\n"
                              "Minimum cannot exceed Maximum; values are kept as whole numbers.");
        SliderWithInput("Minimum Poise Damage", settings->Global.MinPoise, 1.0f, settings->Global.MaxPoise, "%.0f");
        SliderWithInput("Maximum Poise Damage", settings->Global.MaxPoise, settings->Global.MinPoise, 200.0f, "%.0f");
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
        SectionTitle("Creature Damage",
                     "Creature Damage Multiplier scales creature poise damage.\n"
                              "Mass Scaling Curve controls how strongly creature mass affects it.");
        ui::Separator();
        SliderWithInput("Damage Multiplier", settings->Creature.DamageMultiplier, 0.0f, 5.0f, "%.2f");
        SliderWithInput("Mass Scaling Curve", settings->Creature.ScalingCurve, 0.1f, 10.0f, "%.2f");
        ui::Text("Higher values make mass scaling more aggressive.");
        ui::Separator();
        SectionTitle("Large Creature Stagger Break Damage",
                     "Configure additional health damage on stagger breaks against large creatures.\n"
                              "Mass Threshold determines when it applies; Damage Per Mass sets strength;\n"
                              "Maximum Health Damage caps the result.");
        ui::Separator();
        SliderWithInput("Mass Threshold", settings->Creature.StaggerDamageMassThreshold, 0.0f, 10.0f, "%.2f");
        SliderWithInput("Damage Per Mass", settings->Creature.StaggerDamagePerMass, 0.0f, 0.10f, "%.3f");
        SliderWithInput("Maximum Health Damage", settings->Creature.StaggerDamageCap, 0.0f, 0.50f, "%.2f");
        ui::Separator();
        SectionTitle("Current Player Mass",
                     "Read-only display of the player's current base Mass actor value.");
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
        SectionTitle("Impact Thresholds",
                     "These thresholds classify hits as Normal, Large, or Massive impacts.\n"
                              "Lower thresholds make stronger stagger reactions easier to trigger.");
        ui::Separator();
        SliderWithInput("Normal Impact", settings->Impact.Normal, 0.0f, 1.0f, "%.2f");
        SliderWithInput("Large Impact", settings->Impact.Large, 0.0f, 1.0f, "%.2f");
        SliderWithInput("Massive Impact", settings->Impact.Massive, 0.0f, 1.0f, "%.2f");
        ui::Separator();
        SectionTitle("TrueHUD",
                     "Configure the poise bar's normal and depleted colors,\n"
                              "plus the colors shown for Normal, Large, and Massive poise breaks.");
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
        SectionTitle("Debug Logging",
                     "Enable diagnostic logs for each calculation category.\n"
                              "Use these when troubleshooting; disable for ordinary gameplay.");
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
