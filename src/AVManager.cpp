#include "AVManager.h"

#include "Serialization.h"

#include <algorithm>
#include <cmath>
#include <limits>
#include <mutex>
#include <shared_mutex>

bool AVManager::SerializeSave(SKSE::SerializationInterface* a_intfc) {
    if (!Serialization::Save(a_intfc, this->avStorage)) {
        logger::error("Failed to write actor values");
        return false;
    }
    return true;
}

bool AVManager::SerializeSave(SKSE::SerializationInterface* a_intfc, uint32_t a_type, uint32_t a_version) {
    if (!a_intfc->OpenRecord(a_type, a_version)) {
        logger::error("Failed to open actor values record!");
        ;
        return false;
    }

    return SerializeSave(a_intfc);
}

bool AVManager::DeserializeLoad(SKSE::SerializationInterface* a_intfc) {
    // Load into temporary storage so malformed saved data never enters avStorage.
    // The serialization callback already holds mtx while calling this function.
    json loaded = json::object();
    if (!Serialization::Load(a_intfc, loaded)) {
        logger::info("Failed to load actor values!");
        return false;
    }

    for (const auto& [formID, actorValues] : loaded.items()) {
        if (!actorValues.is_object()) {
            logger::warn("Skipping malformed saved actor values for FormID {}", formID);
            continue;
        }

        for (const auto& [avName, values] : actorValues.items()) {
            const bool valid = values.is_array() && values.size() == 3 &&
                std::all_of(values.begin(), values.end(), [](const json& component) {
                    if (!component.is_number()) {
                        return false;
                    }
                    const double value = component.get<double>();
                    return std::isfinite(value) &&
                        std::abs(value) <= static_cast<double>(std::numeric_limits<float>::max());
                });

            if (!valid) {
                logger::warn("Skipping malformed saved actor value '{}' for FormID {}", avName, formID);
                continue;
            }

            // Merge valid entries exactly as the previous loader did, preserving
            // any actor values that were already initialized in this session.
            avStorage[formID][avName] = values;
        }
    }

    return true;
}

void AVManager::Revert() {
    std::lock_guard<std::shared_mutex> lock(mtx);
    avStorage.clear();
}

auto AVManager::ProcessEvent(const RE::TESFormDeleteEvent* a_event, RE::BSTEventSource<RE::TESFormDeleteEvent>*)
    -> RE::BSEventNotifyControl {
    if (a_event) {
        std::lock_guard<std::shared_mutex> lock(mtx);
        avStorage.erase(std::to_string(a_event->formID));
    }
    return RE::BSEventNotifyControl::kContinue;
}

bool AVManager::RegisterActorValue(std::string avName, AVInterface* avInterface) {
    if (registeredInterfaces[avName]) {
        return false;
    }
    registeredInterfaces[avName] = avInterface;
    return true;
}

float AVManager::GetBaseActorValue(std::string a_actorValue, RE::Actor* a_actor) {
    if (!a_actor) {
        return 0.0f;
    }

    std::string formID = std::to_string(a_actor->formID);
    if (avStorage[formID][a_actorValue] == nullptr) avStorage[formID][a_actorValue] = {0.0f, 0.f, 0.0f};
    auto avInterface = registeredInterfaces.at(a_actorValue);
    auto value = avInterface->GetBaseActorValue(a_actor);
    return value;
}

float AVManager::GetActorValueMax(std::string a_actorValue, RE::Actor* a_actor) {
    if (!a_actor) {
        return 0.0f;
    }

    std::string formID = std::to_string(a_actor->formID);
    if (avStorage[formID][a_actorValue] == nullptr) avStorage[formID][a_actorValue] = {0.0f, 0.f, 0.0f};
    auto avInterface = registeredInterfaces.at(a_actorValue);
    auto value = avInterface->GetActorValueMax(a_actor);
    return value;
}

void AVManager::DamageActorValue(std::string a_actorValue, RE::Actor* a_actor, float a_damage) {
    if (!a_actor || a_damage == 0.0f) {
        return;
    }

    std::string formID = std::to_string(a_actor->formID);

    if (avStorage[formID][a_actorValue] == nullptr) {
        avStorage[formID][a_actorValue] = {0.0f, 0.0f, 0.0f};
    }

    auto avInterface = registeredInterfaces.at(a_actorValue);

    float damage = avStorage[formID][a_actorValue][2];
    float newDamage = damage + a_damage;

    const float maxValue = avInterface->GetActorValueMax(a_actor);

    newDamage = std::clamp(newDamage, 0.0f, maxValue);

    avStorage[formID][a_actorValue][2] = newDamage;
}

float AVManager::GetActorValue(std::string a_actorValue, RE::Actor* a_actor) {
    if (!a_actor) {
        return 0.0f;
    }

    std::string formID = std::to_string(a_actor->formID);
    if (avStorage[formID][a_actorValue] == nullptr) avStorage[formID][a_actorValue] = {0.0f, 0.f, 0.0f};
    auto avInterface = registeredInterfaces.at(a_actorValue);
    float value = avInterface->GetBaseActorValue(a_actor);
    value += (float)avStorage[formID][a_actorValue][0];
    value += (float)avStorage[formID][a_actorValue][1];
    value -= (float)avStorage[formID][a_actorValue][2];
    return value;
}

float AVManager::GetActorValuePercentage(std::string a_actorValue, RE::Actor* a_actor) {
    if (!a_actor) {
        return 0.0f;
    }

    const float max = GetActorValueMax(a_actorValue, a_actor);

    if (max <= 0.0f) {
        return 0.0f;
    }

    return GetActorValue(a_actorValue, a_actor) / max;
}

void AVManager::RestoreActorValue(std::string a_actorValue, RE::Actor* a_actor, float a_restore) {
    if (!a_actor || a_restore <= 0.0f) {
        return;
    }

    std::string formID = std::to_string(a_actor->formID);

    if (avStorage[formID][a_actorValue] == nullptr) {
        avStorage[formID][a_actorValue] = {0.0f, 0.0f, 0.0f};
    }

    float currentValue = GetActorValue(a_actorValue, a_actor);
    float maxValue = GetActorValueMax(a_actorValue, a_actor);

    if (currentValue >= maxValue) {
        return;
    }

    float restoreAmount = (a_restore < (maxValue - currentValue)) ? a_restore : (maxValue - currentValue);

    // Restoration means reducing the accumulated damage.
    DamageActorValue(a_actorValue, a_actor, -restoreAmount);
}

void AVManager::RestoreActorValueToMax(std::string a_actorValue, RE::Actor* a_actor) {
    if (!a_actor) {
        return;
    }

    float currentValue = GetActorValue(a_actorValue, a_actor);
    float maxValue = GetActorValueMax(a_actorValue, a_actor);

    float restoreAmount = maxValue - currentValue;

    if (restoreAmount <= 0.0f) {
        return;
    }

    DamageActorValue(a_actorValue, a_actor, -restoreAmount);
}
