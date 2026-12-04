#include "Events.h"

#include "AVManager.h"
#include "HitEventHandler.h"
#include "PoiseAV.h"

void Events::Register() {
    cellLoadEventHandler::Register();
    fastTravelEventHandler::Register();
    waitEventHandler::Register();
}

bool cellLoadEventHandler::Register() {
    static cellLoadEventHandler singleton;
    auto ScriptEventSource = RE::ScriptEventSourceHolder::GetSingleton();

    if (!ScriptEventSource) {
        logger::error("Script event source not found");
        return false;
    }

    ScriptEventSource->AddEventSink(&singleton);

    logger::info("Registered {}", typeid(singleton).name());

    return true;
}

RE::BSEventNotifyControl cellLoadEventHandler::ProcessEvent(const RE::TESCellFullyLoadedEvent*,
                                                            RE::BSTEventSource<RE::TESCellFullyLoadedEvent>*) {
    auto poiseAV = PoiseAV::GetSingleton();
    poiseAV->GarbageCollection();

    return RE::BSEventNotifyControl::kContinue;
}

bool fastTravelEventHandler::Register() {
    static fastTravelEventHandler singleton;
    auto ScriptEventSource = RE::ScriptEventSourceHolder::GetSingleton();

    if (!ScriptEventSource) {
        logger::error("Script event source not found");
        return false;
    }

    ScriptEventSource->AddEventSink(&singleton);

    logger::info("Registered {}", typeid(singleton).name());

    return true;
}

RE::BSEventNotifyControl fastTravelEventHandler::ProcessEvent(const RE::TESFastTravelEndEvent*,
                                                              RE::BSTEventSource<RE::TESFastTravelEndEvent>*) {
    auto avManager = AVManager::GetSingleton();
    avManager->Revert();
    return RE::BSEventNotifyControl::kContinue;
}

bool waitEventHandler::Register() {
    static waitEventHandler singleton;
    auto ScriptEventSource = RE::ScriptEventSourceHolder::GetSingleton();

    if (!ScriptEventSource) {
        logger::error("Script event source not found");
        return false;
    }

    ScriptEventSource->AddEventSink(&singleton);

    logger::info("Registered {}", typeid(singleton).name());

    return true;
}

RE::BSEventNotifyControl waitEventHandler::ProcessEvent(const RE::TESWaitStopEvent*,
                                                        RE::BSTEventSource<RE::TESWaitStopEvent>*) {
    auto avManager = AVManager::GetSingleton();
    avManager->Revert();
    return RE::BSEventNotifyControl::kContinue;
}

void staggerAnimationEventHandler::Register(RE::Actor* actor) {
    if (!actor) {
        return;
    }

    static staggerAnimationEventHandler singleton;
    actor->AddAnimationGraphEventSink(&singleton);
}

RE::BSEventNotifyControl staggerAnimationEventHandler::ProcessEvent(const RE::BSAnimationGraphEvent* event,
                                                                    RE::BSTEventSource<RE::BSAnimationGraphEvent>*) {
    if (!event || !event->holder) {
        return RE::BSEventNotifyControl::kContinue;
    }

    // CommonLibSSE-NG exposes the holder as const; the actor itself is not actually const.
    auto* actor = const_cast<RE::Actor*>(event->holder->As<RE::Actor>());

    if (!actor) {
        return RE::BSEventNotifyControl::kContinue;
    }

    const auto tag = event->tag;

    if (tag == "staggerStop") {
        actor->SetGraphVariableInt("StaggerDirectionFHB", 0);
    }

    return RE::BSEventNotifyControl::kContinue;
}
//（注：内容由AI生成）