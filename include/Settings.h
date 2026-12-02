#pragma once

#include <SimpleIni.h>

#include <nlohmann/json.hpp>
#include <unordered_map>

using json = nlohmann::json;
namespace RE {
    enum class DIFFICULTY : std::int32_t {
        kNovice = 0,
        kApprentice = 1,
        kAdept = 2,
        kExpert = 3,
        kMaster = 4,
        kLegendary = 5
    };
}

class Settings {
public:
    std::unordered_map<std::string, float> RaceWeightCache;
    float MinRaceWeight{0.0f};
    float MaxRaceWeight{0.0f};
    [[nodiscard]] static Settings* GetSingleton() {
        static Settings singleton;
        return std::addressof(singleton);
    }

    // ==========================
    // Difficulty
    // ==========================
    float fDiffMultHPByPCVE;
    float fDiffMultHPByPCE;
    float fDiffMultHPByPCN;
    float fDiffMultHPByPCH;
    float fDiffMultHPByPCVH;
    float fDiffMultHPByPCL;

    float fDiffMultHPToPCVE;
    float fDiffMultHPToPCE;
    float fDiffMultHPToPCN;
    float fDiffMultHPToPCH;
    float fDiffMultHPToPCVH;
    float fDiffMultHPToPCL;

    struct {
        int StaggerMode{1};
        // Optional per-target override for the player only.
        // -1 = inherit StaggerMode, 0/1/2 = player uses that mode.
        int PlayerStaggerMode{-1};

    } Modes;

    // ==========================
    // Poise Health
    // ==========================
    struct {
        float BaseHealth{100.0f};

        float MassMult{1.0f};

        float RegenRate{0.045f};

        float RegenDelay{4.0f};

    } Health;

    // ==========================
    // Armor Calculations
    // ==========================
    struct {
        float ArmorMult{1.0f};

        float WeightContribution{0.005f};

    } Armor;

    // ==========================
    // Weapon Damage
    // ==========================
    struct {
        float MeleeMult{1.0f};

        float DamageContribution{1.0f};

        float WeightContribution{0.005f};

        float BowDrawSpeedMult{1.0f};

        float ArrowDamageMult{0.25f};

        float CrossbowMult{1.15f};

        float BowDamageMult{1.0f};

    } Weapon;

    // ==========================
    // Weapon Type Multipliers
    // ==========================
    struct {
        float Dagger{0.95f};
        float Sword{1.00f};
        float Greatsword{1.03f};
        float WarAxe{1.02f};
        float Battleaxe{1.04f};
        float Mace{1.02f};
        float Warhammer{1.05f};
        float Bow{1.00f};
        float Crossbow{1.05f};
        float Claw{0.95f};
        float Halberd{1.03f};
        float Katana{1.00f};
        float Pike{1.01f};
        float Spear{1.01f};
        float QtrStaff{1.01f};
        float Rapier{0.97f};
        float Javelin{1.01f};
        float Lance{1.03f};
        float LightGreatSword{1.01f};
        float Claymore{1.04f};
        float Whip{0.95f};
        float Shield{1.00f};
        float Misc{1.00f};
    } WeaponTypes;

    // ==========================
    // Unarmed Damage
    // ==========================
    struct {
        // Damage multiplier applied to unarmed attacks
        float DamageMultiplier{1.0f};

        // How much gauntlet armor rating contributes to poise
        float ArmorContribution{1.0f};

        // How much gauntlet weight contributes to poise
        float WeightContribution{0.2f};

        // How much the selected skill contributes (0.40 = +40% at skill 100)
        float SkillContribution{0.25f};

        // Additional multiplier applied when wearing Heavy Armor gauntlets
        float HeavyGauntletContribution{1.0f};

        // Additional multiplier applied when wearing Light Armor gauntlets
        float LightGauntletContribution{1.0f};

        // Skill used for scaling
        // 0=None, 1=OneHanded, 2=TwoHanded, ...
        int SkillType{8};

    } Unarmed;

    // ==========================
    // Creature Damage
    // ==========================
    struct {
        float DamageMultiplier{1.0f};
        float ScalingCurve{3.0f};
        float StaggerDamageMassThreshold{1.0f};
        float StaggerDamagePerMass{0.05f};
        float StaggerDamageCap{0.15f};
    } Creature;

    // ==========================
    // Bash / Blocking
    // ==========================
    struct {
        float BashMult{1.0f};

        float PowerBashMult{2.0f};

        float BlockingMult{1.0f};

        float PowerAttackBlockingMult{0.75f};

    } Blocking;

    // ==========================
    // Shield Damage
    // ==========================
    struct {
        // How much shield armor rating contributes to poise damage
        float ArmorContribution{1.0f};

        // How much shield weight contributes to poise damage
        float WeightContribution{0.15f};

    } Shield;

    // ==========================
    // Attack Modifiers
    // ==========================
    struct {
        float NormalAttackMult{1.0f};

        float PowerAttackMult{2.0f};

        float AttackOfOpportunityMult{1.5f};

    } Attack;

    // ==========================
    // Magic Damage
    // ==========================
    struct {
        float ResistanceMult{1.0f};

        float DamageMult{1.0f};

        // Additional multiplier for an individual magic damage delta below 5.
        float SmallHitDamageMult{0.25f};

        // Temporary A/B switch: skip our custom resistance estimate and use
        // the magnitude received from the engine hook as already resolved.
        // Off until its stage in the native pipeline is verified in-game.
        bool UseNativeDamage{false};

    } Magic;

    // ==========================
    // NPC / Player Multipliers
    // ==========================
    struct {
        float ToPCMult{1.0f};

        float ToNPCMult{1.0f};

        float DifficultyScaling{0.25f};

        float WeaponScalingCurve{1.5f};

        float ArmorScalingCurve{1.5f};

        float EquipmentReferenceMultiplier{4.0f};

        float LevelDifferenceMult{0.01f};

        float MinPoise{25.0f};

        float MaxPoise{80.0f};

    } Global;

    // ==========================
    // Impact Thresholds
    // ==========================
    struct {
        float Normal{0.25f};

        float Large{0.50f};

        float Massive{0.75f};

    } Impact;

    struct {
        bool SpecialBar{true};

        bool IgnoreValhallaCombat{true};

        uint32_t SpecialBarNormalColor{0xFFFF00};

        uint32_t SpecialBarDepletedColor{0x808080};
        uint32_t PoiseBreakNormalColor{0xFFFF00};
        uint32_t PoiseBreakLargeColor{0xFFA500};
        uint32_t PoiseBreakMassiveColor{0xFF0000};

    } TrueHUD;

    struct DebugSettings {
        bool LogWeaponCalcs{false};

        bool LogUnarmedCalcs{false};

        bool LogArmorCalcs{false};

        bool LogMagicEffectCalcs{false};

        bool LogStaggerCalcs{false};

        bool LogActorCalcs{false};

        bool LogPerkCalcs{false};

    } Debug;

    json JSONSettings;

    float GetDamageMultiplier(RE::Actor* a_aggressor, RE::Actor* a_target);

    void LoadGameSettings();

    void LoadINI(const wchar_t* a_path);

    void LoadJSON(const wchar_t* a_path);

    void LoadSettings();

    void Save();

    void ResetToDefaults();

private:
    Settings() = default;

    Settings(const Settings&) = delete;
    Settings(Settings&&) = delete;

    ~Settings() = default;

    Settings& operator=(const Settings&) = delete;
    Settings& operator=(Settings&&) = delete;
};
