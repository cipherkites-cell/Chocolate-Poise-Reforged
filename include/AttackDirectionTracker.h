#pragma once

#include "RE/Skyrim.h"

#include <chrono>
#include <cstdint>
#include <mutex>
#include <unordered_map>

// Independent event-driven attack-position tracker, based on AttackPosition.
// Direction is 0 = unknown, 1 = top, 2 = right, 3 = left.
// No HUD, stagger/reaction logic, or update hook.
// Writes AttackDirectionFHB on the attacker only while For Honor is absent.
// Deactivates completely when ForHonorBlocking.dll / ForHonorCombat.dll is loaded.
class AttackDirectionTracker final :
    public RE::BSTEventSink<RE::TESCombatEvent>,
    public RE::BSTEventSink<RE::TESObjectLoadedEvent>,
    public RE::BSTEventSink<RE::BSAnimationGraphEvent> {
public:
    static AttackDirectionTracker* GetSingleton();

    // Call from the existing SKSE lifecycle. If For Honor is loaded, no
    // animation/combat/load sinks are installed by this tracker.
    void Initialize();     // SKSE kDataLoaded
    void OnGameLoaded();   // SKSE kPostLoadGame / kNewGame
    [[nodiscard]] bool IsEnabled() const noexcept { return initialized_ && !disabled_; }

    // Classify relative to the actual defender and, when enabled, write the
    // resulting AttackDirectionFHB value to the attacker graph.
    [[nodiscard]] std::int32_t GetDirection(RE::Actor* attacker, RE::Actor* defender);

    // Equivalent to AttackTrackingMode options. Defaults use hand tracking.
    void Configure(bool useWeaponTip, float topHeadHeightOffset, float topCenterHalfWidth);

    RE::BSEventNotifyControl ProcessEvent(
        const RE::TESCombatEvent* event, RE::BSTEventSource<RE::TESCombatEvent>*) override;
    RE::BSEventNotifyControl ProcessEvent(
        const RE::TESObjectLoadedEvent* event, RE::BSTEventSource<RE::TESObjectLoadedEvent>*) override;
    RE::BSEventNotifyControl ProcessEvent(
        const RE::BSAnimationGraphEvent* event, RE::BSTEventSource<RE::BSAnimationGraphEvent>*) override;

private:
    struct AttackSample {
        RE::ActorHandle attacker;
        RE::NiPoint3 worldPosition{};
        std::chrono::steady_clock::time_point takenAt{};
        bool leftHand{false};
        bool swingStarted{false};
        bool graphDirectionAssigned{false};
    };

    void RegisterSink(RE::Actor* actor);
    void UnregisterSink(RE::Actor* actor);
    void RegisterExistingCombatants();
    void ResetSinks();
    void ResolveAttackDirection(RE::Actor* actor, bool leftHand);
    void ResetAttackDirection(RE::Actor* actor);
    void WriteAttackDirection(RE::Actor* actor, std::int32_t direction);

    bool initialized_{false};
    bool disabled_{false};
    bool useWeaponTip_{false};
    float topHeadHeightOffset_{0.0f};
    float topCenterHalfWidth_{15.0f};

    std::mutex mutex_;
    std::unordered_map<RE::FormID, RE::ActorHandle> registered_;
    std::unordered_map<RE::FormID, AttackSample> samples_;
};
