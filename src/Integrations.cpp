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
    }
}