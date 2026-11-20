#include "AVManager.h"
#include "AttackDirectionTracker.h"
#include "Events.h"
#include "HitEventHandler.h"
#include "Hooks.h"
#include "Integrations.h"
#include "Menu.h"
#include "PoiseAV.h"
#include "PoiseAVHUD.h"
#include "SKSE/SKSE.h"
#include "Serialization.h"
#include "Settings.h"

void MessageHandler(SKSE::MessagingInterface::Message* message) {
    if (!message) {
        return;
    }

    switch (message->type) {
        case SKSE::MessagingInterface::kDataLoaded: {
            auto poiseAV = PoiseAV::GetSingleton();
            poiseAV->RetrieveFullBodyStaggerFaction();

            auto settings = Settings::GetSingleton();
            settings->LoadSettings();

            AttackDirectionTracker::GetSingleton()->Initialize();

            HitEventHandler::GetSingleton()->InitializeEquipmentCache();
            break;
        }

        case SKSE::MessagingInterface::kPostLoad: {
            auto* poiseAVHUD = PoiseAVHUD::GetSingleton();

            poiseAVHUD->trueHUDInterface = reinterpret_cast<TRUEHUD_API::IVTrueHUD3*>(
                TRUEHUD_API::RequestPluginAPI(TRUEHUD_API::InterfaceVersion::V3));

            if (poiseAVHUD->trueHUDInterface) {
                logger::info("Obtained TrueHUD API");
            } else {
                logger::warn("Failed to obtain TrueHUD API");
            }

            break;
        }

        case SKSE::MessagingInterface::kPostLoadGame:
        case SKSE::MessagingInterface::kNewGame: {
            AttackDirectionTracker::GetSingleton()->OnGameLoaded();
            break;
        }

        case SKSE::MessagingInterface::kPreLoadGame:
            break;

        default:
            break;
    }
}

void OnSKSEInit() {
    auto* poiseAV = PoiseAV::GetSingleton();
    auto* avManager = AVManager::GetSingleton();
    Integrations::Initialize();

    avManager->RegisterActorValue(PoiseAV::g_avName, poiseAV);

    auto* messaging = SKSE::GetMessagingInterface();
    messaging->RegisterListener("SKSE", MessageHandler);

    auto* serialization = SKSE::GetSerializationInterface();

    serialization->SetUniqueID(Serialization::kUniqueID);
    serialization->SetSaveCallback(Serialization::SaveCallback);
    serialization->SetLoadCallback(Serialization::LoadCallback);
    serialization->SetRevertCallback(Serialization::RevertCallback);

    SKSE::AllocTrampoline(256);
    Hooks::Install();
    Events::Register();
}

SKSEPluginLoad(const SKSE::LoadInterface* skse) {
    SKSE::Init(skse);
    Menu::Install();
    OnSKSEInit();

    logger::info("Chocolate Poise Reforged loaded");

    return true;
}