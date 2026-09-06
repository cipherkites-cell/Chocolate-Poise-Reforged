#include "Integrations.h"

#include <Windows.h>

namespace Integrations {
    void Initialize() {
        bladeAndBluntInstalled = GetModuleHandleA("BladeAndBlunt.dll") != nullptr;

        if (bladeAndBluntInstalled) {
            logger::info("[Integration] Blade & Blunt detected.");
        } else {
            logger::info("[Integration] Blade & Blunt not detected.");
        }

        auto staminaModule = GetModuleHandleA("ForHonorStamina.dll");

        if (staminaModule) {
            forHonorStaminaInstalled = true;

            logger::info("[Stamina Integration] ForHonorStamina.dll detected.");

            getStaminaMultiplier =
                reinterpret_cast<GetStaminaMultiplierFn>(GetProcAddress(staminaModule, "GetStaminaMultiplier"));

            if (getStaminaMultiplier) {
                logger::info("[Stamina Integration] GetStaminaMultiplier export found.");
            } else {
                logger::error("[Stamina Integration] GetStaminaMultiplier export not found.");

                forHonorStaminaInstalled = false;
                getStaminaMultiplier = nullptr;
            }
        } else {
            logger::info("[Stamina Integration] ForHonorStamina.dll not detected.");
        }
    }
}