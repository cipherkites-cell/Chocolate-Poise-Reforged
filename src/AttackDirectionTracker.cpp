#include "AttackDirectionTracker.h"

#include <Windows.h>

#include <algorithm>
#include <cctype>
#include <chrono>
#include <cmath>
#include <initializer_list>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "RE/S/ScriptEventSourceHolder.h"

namespace {
    constexpr auto kSampleLifetime = std::chrono::milliseconds(2500);
    constexpr char kAttackDirectionVariable[] = "AttackDirectionFHB";

    bool ForHonorLoaded() {
        return ::GetModuleHandleW(L"ForHonorBlocking.dll") != nullptr ||
               ::GetModuleHandleW(L"ForHonorCombat.dll") != nullptr;
    }

    RE::NiAVObject* FindFirstNode(RE::NiAVObject* root, std::initializer_list<const char*> names) {
        if (!root) return nullptr;
        for (const auto* name : names) {
            if (auto* node = root->GetObjectByName(RE::BSFixedString(name))) return node;
        }
        return nullptr;
    }

    RE::NiAVObject* GetChestNode(RE::Actor* actor) {
        auto* root = actor ? actor->Get3D(false) : nullptr;
        if (!root) return nullptr;
        if (auto* chest = FindFirstNode(
                root, {"NPC Spine2 [Spn2]", "NPC Spine1 [Spn1]", "NPC Spine [Spn0]", "Bip01 Spine2", "Bip01 Spine1"})) {
            return chest;
        }
        return root;
    }

    std::optional<float> GetHeadHeightAboveChest(RE::Actor* defender) {
        auto* root = defender ? defender->Get3D(false) : nullptr;
        auto* chest = GetChestNode(defender);
        auto* head = FindFirstNode(root, {"NPC Head [Head]", "Bip01 Head", "NPC Neck [Neck]", "Bip01 Neck"});
        if (!root || !chest || !head) return std::nullopt;

        const auto inverse = root->world.Invert();
        const RE::NiPoint3 localHead = inverse * head->world.translate;
        const RE::NiPoint3 localChest = inverse * chest->world.translate;
        const float height = localHead.z - localChest.z;
        return std::isfinite(height) ? std::optional<float>{height} : std::nullopt;
    }

    bool IsCreature(RE::Actor* actor) {
        if (!actor) return false;
        static auto* creatureKeyword = RE::TESForm::LookupByID<RE::BGSKeyword>(0x13795);
        static auto* animalKeyword = RE::TESForm::LookupByID<RE::BGSKeyword>(0x13798);
        static auto* dwarvenKeyword = RE::TESForm::LookupByID<RE::BGSKeyword>(0x1397A);
        auto* race = actor->GetRace();
        return race && ((creatureKeyword && race->HasKeyword(creatureKeyword)) ||
                        (animalKeyword && race->HasKeyword(animalKeyword)) ||
                        (dwarvenKeyword && race->HasKeyword(dwarvenKeyword)));
    }

    std::optional<RE::NiPoint3> GetHandWorldPosition(RE::Actor* attacker, bool leftHand) {
        if (!attacker || !attacker->Is3DLoaded()) return std::nullopt;
        auto* root = attacker->Get3D(false);
        if (!root) return std::nullopt;

        RE::NiAVObject* hand = nullptr;
        if (IsCreature(attacker)) {
            hand = FindFirstNode(root, {"NPC Spine2 [Spn2]", "NPC Spine1 [Spn1]", "NPC Spine [Spn0]"});
            if (!hand) hand = root;
        } else {
            hand = leftHand ? FindFirstNode(root, {"NPC L Hand [LHnd]", "NPC L Forearm [LLar]"})
                            : FindFirstNode(root, {"NPC R Hand [RHnd]", "NPC R Forearm [RLar]", "WEAPON"});
        }
        if (!hand) return std::nullopt;
        return hand->world.translate;
    }

    // Same approximate visual weapon-tip selection used by the provided AttackPosition.
    std::optional<RE::NiPoint3> GetWeaponTipWorldPosition(RE::Actor* attacker, bool leftHand) {
        if (!attacker || !attacker->Is3DLoaded()) return std::nullopt;
        auto* equipped = attacker->GetEquippedObject(leftHand);
        auto* weapon = equipped ? skyrim_cast<RE::TESObjectWEAP*>(equipped) : nullptr;
        if (!weapon || weapon->IsBow() || weapon->IsCrossbow() || weapon->IsStaff()) return std::nullopt;

        auto* root = attacker->Get3D(false);
        if (!root) return std::nullopt;
        auto* attachment = root->GetObjectByName(RE::BSFixedString(leftHand ? "SHIELD" : "WEAPON"));
        auto* attachmentNode = attachment ? attachment->AsNode() : nullptr;
        if (!attachmentNode) return std::nullopt;

        const auto& children = attachmentNode->GetChildren();
        if (children.size() == 0 || !children[0]) return std::nullopt;
        auto* model = children[0].get();
        const auto& bound = model->worldBound;
        const float attachmentScale = std::fabs(attachment->world.scale);
        if (!std::isfinite(bound.radius) || bound.radius <= 0.0f || !std::isfinite(attachmentScale) ||
            attachmentScale < 0.001f)
            return std::nullopt;

        const RE::NiPoint3 center = attachment->world.Invert() * bound.center;
        const float length = std::fabs(center.y) + bound.radius / attachmentScale;
        if (!std::isfinite(center.x) || !std::isfinite(center.y) || !std::isfinite(center.z) ||
            !std::isfinite(length) || length < 2.0f || length > 500.0f)
            return std::nullopt;

        const RE::NiPoint3 tip = attachment->world * RE::NiPoint3{0.0f, length, 0.0f};
        if (!std::isfinite(tip.x) || !std::isfinite(tip.y) || !std::isfinite(tip.z)) return std::nullopt;
        return tip;
    }

    std::string ToLower(std::string_view value) {
        std::string result;
        result.reserve(value.size());
        for (unsigned char c : value) result.push_back(static_cast<char>(std::tolower(c)));
        return result;
    }
}

AttackDirectionTracker* AttackDirectionTracker::GetSingleton() {
    static AttackDirectionTracker singleton;
    return std::addressof(singleton);
}

void AttackDirectionTracker::Configure(bool useWeaponTip, float topHeadHeightOffset, float topCenterHalfWidth) {
    std::scoped_lock lock(mutex_);
    useWeaponTip_ = useWeaponTip;
    topHeadHeightOffset_ = std::clamp(topHeadHeightOffset, -100.0f, 100.0f);
    topCenterHalfWidth_ = std::clamp(topCenterHalfWidth, 0.0f, 100.0f);
}

void AttackDirectionTracker::Initialize() {
    if (initialized_ || disabled_) return;
    // At kDataLoaded, all SKSE plugin DLLs have normally been loaded already.
    // Disable before subscribing to any events to avoid duplicate tracking.
    if (ForHonorLoaded()) {
        disabled_ = true;
        SKSE::log::info("[CPR AttackDirectionTracker] For Honor DLL detected; tracker disabled");
        return;
    }
    auto* sources = RE::ScriptEventSourceHolder::GetSingleton();
    if (!sources) return;
    sources->AddEventSink(static_cast<RE::BSTEventSink<RE::TESCombatEvent>*>(this));
    sources->AddEventSink(static_cast<RE::BSTEventSink<RE::TESObjectLoadedEvent>*>(this));
    initialized_ = true;
    RegisterExistingCombatants();
    SKSE::log::info("[CPR AttackDirectionTracker] Target-relative tracker enabled");
}

void AttackDirectionTracker::RegisterSink(RE::Actor* actor) {
    if (!initialized_ || disabled_) return;
    if (!actor || !actor->Is3DLoaded() || (!actor->IsPlayerRef() && !actor->IsInCombat())) return;
    const auto id = actor->GetFormID();
    {
        std::scoped_lock lock(mutex_);
        if (registered_.contains(id)) return;
    }
    RE::BSTSmartPointer<RE::BSAnimationGraphManager> manager;
    actor->GetAnimationGraphManager(manager);
    if (!manager) return;
    if (actor->AddAnimationGraphEventSink(static_cast<RE::BSTEventSink<RE::BSAnimationGraphEvent>*>(this))) {
        std::scoped_lock lock(mutex_);
        registered_[id] = actor->GetHandle();
    }
}

void AttackDirectionTracker::UnregisterSink(RE::Actor* actor) {
    if (!actor) return;
    // A tracked attack's graph value must not survive a combat exit or unload.
    ResetAttackDirection(actor);
    bool registered = false;
    {
        std::scoped_lock lock(mutex_);
        registered = registered_.erase(actor->GetFormID()) != 0;
    }
    if (registered && actor->Is3DLoaded()) {
        actor->RemoveAnimationGraphEventSink(static_cast<RE::BSTEventSink<RE::BSAnimationGraphEvent>*>(this));
    }
}

void AttackDirectionTracker::RegisterExistingCombatants() {
    RegisterSink(RE::PlayerCharacter::GetSingleton());
    if (auto* lists = RE::ProcessLists::GetSingleton()) {
        for (auto& handle : lists->highActorHandles) {
            auto ptr = handle.get();
            auto* actor = ptr.get();
            if (actor && !actor->IsPlayerRef() && actor->IsInCombat()) RegisterSink(actor);
        }
    }
}

void AttackDirectionTracker::ResetSinks() {
    std::vector<RE::ActorHandle> oldActors;
    std::vector<RE::ActorHandle> graphOwners;
    {
        std::scoped_lock lock(mutex_);
        for (const auto& entry : registered_) oldActors.push_back(entry.second);
        for (const auto& [id, sample] : samples_) {
            if (sample.graphDirectionAssigned) graphOwners.push_back(sample.attacker);
        }
        registered_.clear();
        samples_.clear();
    }
    // Do not touch For Honor-owned graph state if its DLL appeared since initialization.
    if (!ForHonorLoaded() && !disabled_) {
        for (const auto& handle : graphOwners) {
            auto ptr = handle.get();
            auto* actor = ptr.get();
            if (actor) actor->SetGraphVariableInt(kAttackDirectionVariable, 0);
        }
    }
    for (const auto& handle : oldActors) {
        auto ptr = handle.get();
        auto* actor = ptr.get();
        if (actor && actor->Is3DLoaded()) {
            actor->RemoveAnimationGraphEventSink(static_cast<RE::BSTEventSink<RE::BSAnimationGraphEvent>*>(this));
        }
    }
}

void AttackDirectionTracker::OnGameLoaded() {
    if (disabled_ || !initialized_) return;
    if (ForHonorLoaded()) {
        // Also handle a late-loaded module before installing graph sinks.
        ResetSinks();
        disabled_ = true;
        SKSE::log::info("[CPR AttackDirectionTracker] For Honor DLL detected; tracker disabled");
        return;
    }
    ResetSinks();
    RegisterExistingCombatants();
}

void AttackDirectionTracker::WriteAttackDirection(RE::Actor* actor, std::int32_t direction) {
    if (!actor || !IsEnabled() || ForHonorLoaded() || direction < 1 || direction > 3) return;
    // Do not claim ownership unless this animation graph actually accepted the write.
    if (!actor->SetGraphVariableInt(kAttackDirectionVariable, direction)) return;
    std::scoped_lock lock(mutex_);
    if (auto it = samples_.find(actor->GetFormID()); it != samples_.end()) {
        it->second.graphDirectionAssigned = true;
    }
}

void AttackDirectionTracker::ResolveAttackDirection(RE::Actor* actor, bool leftHand) {
    if (!IsEnabled() || ForHonorLoaded() || !actor) return;
    const auto id = actor->GetFormID();
    bool hasSample = false;
    bool expired = false;
    {
        std::scoped_lock lock(mutex_);
        if (const auto it = samples_.find(id); it != samples_.end()) {
            expired = std::chrono::steady_clock::now() - it->second.takenAt > kSampleLifetime;
            hasSample = !expired;
        }
    }
    if (expired) ResetAttackDirection(actor);
    if (!hasSample) {
        bool useWeaponTip;
        {
            std::scoped_lock lock(mutex_);
            useWeaponTip = useWeaponTip_;
        }
        auto position = useWeaponTip ? GetWeaponTipWorldPosition(actor, leftHand) : std::nullopt;
        if (!position) position = GetHandWorldPosition(actor, leftHand);
        if (!position) return;
        std::scoped_lock lock(mutex_);
        samples_.try_emplace(
            id, AttackSample{actor->GetHandle(), *position, std::chrono::steady_clock::now(), leftHand, false, false});
    }

    // At indicator/swing time, the current combat target is the best available
    // defender. An untargeted player swing still keeps its sample for GetDirection()
    // to classify against the actual defender when CPR processes a hit.
    const auto targetHandle = actor->GetActorRuntimeData().currentCombatTarget.get();
    auto* target = targetHandle.get();
    if (target && target != actor && target->Is3DLoaded()) {
        (void)GetDirection(actor, target);
    }
}

void AttackDirectionTracker::ResetAttackDirection(RE::Actor* actor) {
    if (!actor) return;
    bool wroteGraphDirection = false;
    {
        std::scoped_lock lock(mutex_);
        if (auto it = samples_.find(actor->GetFormID()); it != samples_.end()) {
            wroteGraphDirection = it->second.graphDirectionAssigned;
            samples_.erase(it);
        }
    }
    // Only clear a graph direction that *this tracker* successfully assigned.
    // If For Honor was loaded later, ownership belongs to For Honor instead.
    if (wroteGraphDirection && IsEnabled() && !ForHonorLoaded()) {
        actor->SetGraphVariableInt(kAttackDirectionVariable, 0);
    }
}

std::int32_t AttackDirectionTracker::GetDirection(RE::Actor* attacker, RE::Actor* defender) {
    // With For Honor loaded, never read/write its owned variable or sample positions.
    if (!IsEnabled() || ForHonorLoaded() || !attacker || !defender || attacker == defender || !defender->Is3DLoaded())
        return 0;
    AttackSample sample;
    float heightOffset;
    float centerHalfWidth;
    bool expired = false;
    {
        std::scoped_lock lock(mutex_);
        const auto it = samples_.find(attacker->GetFormID());
        if (it == samples_.end()) return 0;
        expired = std::chrono::steady_clock::now() - it->second.takenAt > kSampleLifetime;
        if (!expired) {
            sample = it->second;
            heightOffset = topHeadHeightOffset_;
            centerHalfWidth = topCenterHalfWidth_;
        }
    }
    if (expired) {
        ResetAttackDirection(attacker);
        return 0;
    }
    auto ptr = sample.attacker.get();
    if (!ptr || ptr.get() != attacker) return 0;

    auto* root = defender->Get3D(false);
    auto* chest = GetChestNode(defender);
    if (!root || !chest) return 0;
    const auto inverse = root->world.Invert();
    const RE::NiPoint3 localPosition = inverse * sample.worldPosition;
    const RE::NiPoint3 localChest = inverse * chest->world.translate;
    const RE::NiPoint3 relativePosition{localPosition.x - localChest.x, localPosition.y - localChest.y,
                                        localPosition.z - localChest.z};
    if (!std::isfinite(relativePosition.x) || !std::isfinite(relativePosition.z)) return 0;

    std::int32_t direction = 0;
    const auto headHeight = GetHeadHeightAboveChest(defender);
    if (headHeight && relativePosition.z > *headHeight + heightOffset &&
        std::abs(relativePosition.x) <= centerHalfWidth) {
        direction = 1;
    } else if (relativePosition.x > 0.5f) {
        direction = 3;
    } else if (relativePosition.x < -0.5f) {
        direction = 2;
    } else {
        direction = sample.leftHand ? 3 : 2;
    }

    // A real hit can supply the defender even when currentCombatTarget was null.
    // Reclassifying per defender also supports swings that strike multiple actors.
    WriteAttackDirection(attacker, direction);
    return direction;
}

RE::BSEventNotifyControl AttackDirectionTracker::ProcessEvent(const RE::TESCombatEvent* event,
                                                              RE::BSTEventSource<RE::TESCombatEvent>*) {
    if (!IsEnabled() || ForHonorLoaded() || !event || !event->newState) return RE::BSEventNotifyControl::kContinue;
    auto actorRef = event->actor.get();
    auto* actor = actorRef ? actorRef->As<RE::Actor>() : nullptr;
    if (!actor || actor->IsPlayerRef()) return RE::BSEventNotifyControl::kContinue;
    if (*event->newState == RE::ACTOR_COMBAT_STATE::kCombat)
        RegisterSink(actor);
    else if (*event->newState == RE::ACTOR_COMBAT_STATE::kNone)
        UnregisterSink(actor);
    return RE::BSEventNotifyControl::kContinue;
}

RE::BSEventNotifyControl AttackDirectionTracker::ProcessEvent(const RE::TESObjectLoadedEvent* event,
                                                              RE::BSTEventSource<RE::TESObjectLoadedEvent>*) {
    if (!IsEnabled() || ForHonorLoaded() || !event) return RE::BSEventNotifyControl::kContinue;
    auto* form = RE::TESForm::LookupByID(event->formID);
    auto* actor = form ? form->As<RE::Actor>() : nullptr;
    if (!actor) return RE::BSEventNotifyControl::kContinue;
    if (event->loaded)
        RegisterSink(actor);
    else
        UnregisterSink(actor);
    return RE::BSEventNotifyControl::kContinue;
}

RE::BSEventNotifyControl AttackDirectionTracker::ProcessEvent(const RE::BSAnimationGraphEvent* event,
                                                              RE::BSTEventSource<RE::BSAnimationGraphEvent>*) {
    if (!IsEnabled() || ForHonorLoaded() || !event || !event->holder) return RE::BSEventNotifyControl::kContinue;
    // CommonLibSSE-NG exposes the holder as const; the actor itself is not actually const.
    auto* actor = const_cast<RE::Actor*>(event->holder->As<RE::Actor>());
    if (!actor) return RE::BSEventNotifyControl::kContinue;
    const std::string tag = ToLower(event->tag.c_str());
    if (tag == "leftindicatorstart") {
        ResolveAttackDirection(actor, true);
    } else if (tag == "indicatorstart") {
        ResolveAttackDirection(actor, false);
    } else if (tag.find("weaponleftswing") != std::string::npos || tag.find("weaponswing") != std::string::npos) {
        // Preserve the original rule: another swing begins a new attack sample.
        bool previousSwing = false;
        {
            std::scoped_lock lock(mutex_);
            const auto it = samples_.find(actor->GetFormID());
            if (it != samples_.end()) {
                previousSwing = it->second.swingStarted;
                it->second.swingStarted = true;
            }
        }
        if (previousSwing) {
            ResetAttackDirection(actor);
        }
        const bool leftHand = tag.find("weaponleftswing") != std::string::npos;
        ResolveAttackDirection(actor, leftHand);
        {
            std::scoped_lock lock(mutex_);
            auto it = samples_.find(actor->GetFormID());
            if (it != samples_.end()) it->second.swingStarted = true;
        }
    } else if (tag == "blockstartout" || tag == "blockstart" || tag == "mco_winopen" || tag == "mco_powerwinopen" ||
               tag == "mco_recovery" || tag == "bfco_nextwinstart" || tag == "bfco_nextpowerwinstart" ||
               tag == "bfco_diy_endloop" || tag == "bfco_diy_recovery" || tag == "scar_combostart" ||
               tag == "staggerstart" || tag == "attackstop" || tag == "sbf_staggerstart") {
        ResetAttackDirection(actor);
    }
    return RE::BSEventNotifyControl::kContinue;
}
//（注：内容由AI生成）
